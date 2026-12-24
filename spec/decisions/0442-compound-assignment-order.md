# ADR 0442 — `x op= e` reads `x` before `e`

- Status: **Accepted** by the owner, 2026-12-24, who was asked which order `n += f(mut n)` should have and chose
  "Read n before f". Implemented the same day on a local branch; the checks run are in ROADMAP §10.
- Scope: `HirStmt.Assign` in `src/nir/nir_builder.cee`; intermediate-representation.md §3; type-system.md §9. No
  change to the grammar, the runtime or the libraries.

## 1. Context

language-spec.md §3 says that evaluation is strictly left to right, and intermediate-representation.md that `x op= e`
is `x = Binary(op, x, e)`. The compiler computed `e` first and read `x` after it. The two orders differ when `e`
changes `x`:

```text
fn f(n: borrow mut u32) -> u32 { n = 2; return 1; }

n = n + f(mut n);   // n was 77: 78
n += f(mut n);      // n was 77: 3
```

It was the same for a field, a vector's element, and an `if` or `match` that assigns `x`. C# and Java read `x` first.
Rust, for its integer types, computes `e` first. Found on 2026-12-24 while a wrong order for `if`, `match` and blocks as
later operands was fixed (pull request 69); that fix left this one for the owner, since programs may rely on it.

## 2. Decision

1. **`x op= e` means `x = x op e`, with the place `x` found once.** The order is: the place, its indexes checked; the
   read of `x`; `e`; for a vector's element, the index checked again when `e` calls code (type-system.md §23.1); the
   operation, with its overflow check; the write.
2. **Every operator and every place**: the arithmetic operators, shifts, `&=`, `|=`, `^=`; a local, a field, an element,
   a reference's referent.
3. **The borrow rules follow.** Reading `x` first is a use of `x` before `e`, so a mutable loan of `x` that `e` still
   uses is N0242, as it is in `x = x op e`. `n += f(mut n)` is accepted: its loan begins after the read.

## 3. What changes for programs

- `n += f(mut n)` and its like give another value, without a message. No such line is in `src/` or `lib/`, and no
  program of the corpus gave another result.
- Refused now, and accepted before: `let m = borrow mut n; n += take(m);`. Write `let more = take(m); n += more;`,
  which has the old order too.
- `n += await g()`: the value of `n` from before the wait is used. Nothing else can change a local during it.

A warning for the first was considered and not taken: the line now means what it says, and the warning would stand on
right code for ever.

## 4. How

When `e` contains a call, a builtin's call, or a block as a value that does more than choose (`containsCall`, the rule
of every earlier operand), `x` is copied into a temporary before `e` is lowered. Otherwise nothing in `e` can change
`x`, it is read where it was, and the generated C is as before. In an `async fn` the temporary takes the place of `x`
in the frame when `x` is not needed after the wait; no frame of the corpus grew.

## 5. Tests

- `run-pass/compound-assignment-order.cee`: a local, a reference, a field, an element whose index `e` changes, a
  method on the value itself, a shift, an `e` that leaves, and `await`. The expected values are by hand.
- `check-fail/compound-assignment-order.cee`: a held loan, in both spellings, and a loan made in `e`.
- Snapshots edited after review, each only by the earlier copy: `emit-c/adr0195-flat-switches.c`, `async-frame.c`,
  `zero-initializer-braces.c`; `frames/async-dyn`, `async-effects-of`, `async-frames`.
