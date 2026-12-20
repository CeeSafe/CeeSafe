# ADR 0425 — A local's C name holds only what a C identifier may

- Status: **Accepted** by the owner, 2026-12-20 ("Yes, I accept ADRs 0425–0430 as recommended"): every question for the
  owner answered as recommended. Proposed the same day. **Implemented** in PR #33 and released in ceesafec 0.95.114.
  Found by CeeUI while writing its symbol tests: a test that drew `VStack { … }.leading();` without `@builder` passed
  `ceesafec check` and then failed in the C compiler ("expected ')'").
- Scope: c-backend.md (local names), `src/backend/c_names.cee` (`appendLocalName`), one corpus test. No change to the
  language.

## 1. Context

ADR 0357 §2.3 names a trailing builder block's parameter after the target of the builder body around it. Outside a
builder body there is no such target, and the parameter takes a name no source can write, so that no statement of
the block can name it either: `trailingTargetName` (`src/check/builder.cee:200`) interns `builder target`, with a
space. The block's statements are still drawn into it.

The C backend writes a named local as `v_<name>_<id>` (`appendLocalName`, `src/backend/c_names.cee:673`), copying the
name's bytes. A source name is always a C identifier's bytes, so this was safe until the checker began to make names
of its own. The space then reaches C:

```c
static void ceeCB_ceeF_plain_1(const void *cee_env, CEE_UNUSED ceeT_Frame * v_builder target_1) {
```

The program is a valid one. It needs neither `@builder` nor N0410, because the group's value is drawn by an explicit
`.draw(mut f)`, and the block's own statements are drawn into its parameter as §2.3 says:

```ceesafe
fn plain(f: borrow mut Frame) {
    group {
        mark(1);
        mark(10);
    }
        .draw(mut f);
}
```

`ceesafec check` accepts it, the interpreter runs it, and `ceesafec build` produces C that no C compiler takes. CeeUI
found it as above (ceesafec 0.95.113): `VStack { Text("Home page"); }.leading();` in a function that is not a builder
body.

## 2. Decision

1. **A local's C name keeps a byte of its name only if a C identifier may hold it** (`a`–`z`, `A`–`Z`, `0`–`9`,
   `_`). Any other byte is written `_`. `builder target` becomes `v_builder_target_1`.
2. **Two locals can still not share a C name.** The `_<id>` suffix is the local's index in its function and is
   unique there, so `v_a_b_3` and `v_a b_4` differ by it. No mangling or table is needed.
3. **Names a source can write do not change.** They hold only identifier bytes, so every generated C file whose
   locals come from source is byte for byte what it was. The emit-c snapshots stay as they are.

## 3. Options not taken

- **Give the hidden parameter a name a source could write** (`builder_target`). That brings the problem back: a
  program could then name it, and could collide with it. §2.3 gives it an unwritable name on purpose.
- **Escape the bytes** (`_20` for a space). This keeps the names apart without the suffix. The suffix already does
  that, and escaping would make the C harder to read in a debugger.
- **Refuse the program** (make N0410, or a new error, cover a trailing block outside a builder body). The program is
  valid and the interpreter runs it. The fault is the backend's.

## 4. Consequences

- `tests/reference/tests/corpus/run-pass/adr0425-a-local-name-c-can-take.cee`: the program above, which prints
  `11`. With ceesafec 0.95.113 its C does not compile; with the change it passes (2026-12-20,
  `python3 tools/run_corpus.py --compiler out/ceesafec --corpus tests/reference/tests/corpus --family run-pass
  --filter adr0425`).
- The whole corpus passes with the change: 1446 files, no failure; the five freestanding files are partial as before
  (2026-12-20, `python3 tools/run_corpus.py --compiler out/ceesafec --corpus tests/reference/tests/corpus --jobs 8`).
- CeeUI's case builds and runs (`VStack { Text("Home page"); }.leading();` in a plain function, built with the changed
  compiler, exit 0).
- Any later name the checker makes for itself is safe in C without further work.
