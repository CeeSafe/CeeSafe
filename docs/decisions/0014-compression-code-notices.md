# Decision 0014 — The compression code ships its originals' notices

- Status: **Accepted** by the owner, 2026-12-23 ("Add the notices", chosen over rewriting the code or leaving it). In
  force once merged.
- Relates to: `COPYING.THIRD-PARTY`, `COPYING.RUNTIME`, Decision 0013, ADR 0196 and ADR 0359 (the codecs).

## Context

`lib/std/compress_*.cee` was compared by eye, routine by routine for the main ones, with zlib 1.3.1, miniz 3.0.2,
snappy 1.2.1 and Zstandard 1.5.6. Parts follow the C step by step, often with its variable names: zlib's
`inflate_table` and `deflate_slow`, miniz's code lengths, snappy's `CompressFragment`, and Zstandard's
`FSE_writeNCount`, match finders and parameters (its levels 1 to 9 are the same 216 numbers). None of the four notices
was in the repository's library or its releases.

## Decision

1. `COPYING.THIRD-PARTY` has the four notices and says which file follows which project. The five source files name the
   copyright holders and point to it.
2. The release archives, the seed and the installers carry it. An installer accepts an older release without it.
3. The BSD and MIT terms of snappy, Zstandard and miniz ask for their notices beside a binary too, so a program that
   contains this code ships them. They are compatible with the GPL and with the runtime exception.

No code changed. This is a reading of the licences, not legal advice.
