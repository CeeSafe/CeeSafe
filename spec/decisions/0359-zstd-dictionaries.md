# ADR 0359 — Zstandard with a dictionary: `ZstdDictionary` and `ZstdWorkspace`

- Status: **Accepted** by the owner, 2026-12-15 ("Extend CeeSafe's zstd", chosen over C zstd and over zstd as it is).
- Raised by CosmoStack (`~/dev/CeeSafeApps/cosmostack`), which wants long text columns compressed in memory, a value
  at a time. ADR 0196 §6 question 5 left zstd dictionaries to "a later ADR when a program asks".
- Scope: `lib/std/compress_zstd_dictionary.cee` (new), `lib/std/compress_zstd.cee` (the decoder's bound for an offset
  into a dictionary, its state given by the caller), the API page, the guide. No change to the language, the checker,
  the runtime, or what `Zstd`, `ZstdEncoder` and `ZstdDecoder` do.

## 1. Context

Many small inputs that are alike (a table's JSON or XML values) compress badly one at a time, since each begins with
nothing to refer to. Measured on 1,000 signed invoices of 16 KB as JSON, 200 others for training:

| | size | pack | read |
|---|---:|---:|---:|
| lib/std's zstd, no dictionary | 3.3x | 65 µs | 29 µs |
| libzstd 1.5.7 with its trained dictionary, level 3 | 19.8x | 15 µs | 5 µs |
| `ZstdEncoder` fed the dictionary, flushed, then the value (lib/std as it was) | 19.2x | 340 µs | 141 µs |

The last line shows the format is enough; the time goes into coding the dictionary again for each value.

## 2. Decision

```ceesafe
public struct ZstdDictionary {
    public fn create(content: Slice<u8>, level: u32) -> Result<ZstdDictionary, DecodeError>;
    public fn forDecoding(content: Slice<u8>) -> Result<ZstdDictionary, DecodeError>;
    public fn train(samples: Slice<u8>, sizes: Slice<usize>, capacity: usize) -> Result<Vector<u8>, AllocError>;
    public fn bytes(borrow this) -> Slice<u8>;
}
public struct ZstdWorkspace {
    public fn create() -> ZstdWorkspace;
    public fn compress(borrow mut this, input: Slice<u8>, dictionary: borrow ZstdDictionary, out: borrow mut Vector<u8>) -> Result<void, AllocError>;
    public fn decompress(borrow mut this, input: Slice<u8>, dictionary: borrow ZstdDictionary, limit: usize, out: borrow mut Vector<u8>) -> Result<void, DecodeError>;
}
```

1. **Plain content only** (RFC 8878 §5's raw content dictionary): the bytes a frame's matches may reach before its
   start. A dictionary in zstd's own format (magic `EC30A437`, with entropy tables) is `Unsupported`; the tables saved
   about 3% on the data above.
2. **A dictionary is immutable** and keeps the match finder's tables already filled, so threads may share one.
   `forDecoding` leaves the tables out.
3. **A workspace keeps every buffer** from call to call, one for each thread. Each call copies the dictionary's bytes
   (and, to compress, its tables) into it, and allocates nothing once it has grown.
4. **Nothing in a frame names its dictionary:** it is an ordinary single-segment frame that states its size. A
   program keeps the dictionary, or a hash of it, beside its frames.
5. **The bound** (RFC 8878 §5): an offset past what the frame has written is taken while the frame has written no more
   than its window, and reaches no further than the dictionary's first byte. Anything else is `Malformed`, as before.
6. **Training** follows zstd's fastCover: count every 8-byte string, fill the dictionary with the segments that hold
   the most counted strings. The segments' length is chosen of four (256, 1,024, 4,096, 16,384) by packing samples that
   were kept aside: near copies of one document want long segments, short records short ones. It is deterministic.

## 3. Rejected

- **libzstd in C**, in CosmoStack: 2.1 MB of third-party C for what lib/std has but for this.
- **`ZstdEncoder.setDictionary`:** the encoder allocates and clears its tables for each stream, which is the cost to
  avoid; a stream with a dictionary can come when a program asks.
- **Larger tables than the level's** for the size: no smaller output on the data above.

## 4. As built

- The same data: **20.3x, 36 µs to pack, 14 µs to read** at level 3, the dictionary 110 KiB, trained in 0.2 s (an M1,
  load average 10). Better than libzstd with its own training, whose segments are shorter.
- `run-pass/zstd-dictionary.cee`: round trips at each strategy's level, refusals, offsets at a dictionary's first
  byte and one past it, training on near copies, on nothing in common and on nothing.
- Against libzstd 1.5.7 (`zstd -D`), 2026-12-15, by hand: 40 inputs (invoices, empty, one byte, the dictionary
  itself, 20 invoices and 200,000 random bytes, 480 KB of invoices, zeros) at levels 1, 3, 5, 6 and 9, all 200 frames
  read back by libzstd, and libzstd's 40 read back by lib/std. 540,000 frames with changed bytes or cut short: each
  refused, or decoded within the limit. Not yet in `tools/codec_check.py` or `tests/fuzz/zstd`.
