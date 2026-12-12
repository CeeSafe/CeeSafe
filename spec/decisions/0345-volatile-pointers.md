# ADR 0345 — Pointers to volatile in imported C structs

- Status: **Accepted** by the owner, 2026-12-12 ("Yes, I accept ADR 0345"). Raised by CeeVM's CosmoOS kernel unit
  (`kernel-services/input/display.cee`), over CosmoOS's `kernel/include/kernel/fbcon.h:37`,
  `struct fbcon_geometry { volatile void *base; … }`.
- Scope: the field types of imported C structs (type-system.md §31.1, §31.3), the C backend's import assertions
  (`src/backend/c_skeleton.cee`), `ceesafec cbind` and its oracle (tooling.md §11.2; `src/tooling/cbind.cee`,
  `tools/cbind.py`), the corpus and the cbind fixture. Follows ADR 0034 (C `char` members).

## 1. Context

- An imported struct's field must be declared with exactly its member's C type, and the generated C checks it with
  `_Generic` (§31.3). A member `volatile void *base` (a pointer to volatile memory; the pointer itself is not
  volatile) had no CeeSafe spelling. `base: *mut void` passed the checker, then the C failed, `static assertion
  failed: ceesafec import: struct fbcon_geometry.base is not void *`, with no CeeSafe diagnostic.
- CeeVM's workaround: leave the member out, read the pointer through the struct's address (`*(**mut u8)`), and check
  with `@cvalue(offsetof(…))` that its offset is 0. It works only because `base` is the first member.
- `ceesafec cbind` left out "anything volatile" (tooling.md §11.2): such a struct was declared opaque.
- Found while checking (2026-12-12, ceesafec 0.95.84): a **volatile member** (`volatile uint32_t status`, `void
  *volatile p`) already passed the check, since `_Generic` takes the member's value, whose top-level qualifiers are
  dropped. That is sound: a field place is C's member access (`(*p).f`, §31.3), which C performs as volatile, as the
  header declares it. Only a qualifier below the top, at the pointee, failed.
- CeeSafe's model for device memory is explicit volatile accesses (`p.readVolatile()`, `p.writeVolatile(v)`,
  `Volatile<T>`, `MmioPtr<T>`; type-system.md §29), not a qualifier on a pointer type.

## 2. Options

| | A. `*mut T` / `*T` also matches `T volatile *` / `T const volatile *` | B. `*mut Volatile<T>` | C. a field attribute `@cvolatile` |
|---|---|---|---|
| Declaration | `base: *mut void` | `base: *mut Volatile<u8>` | `@cvolatile base: *mut void` |
| `volatile void *` | yes | no spelling (no `Volatile<void>`) | yes |
| Accesses through it | `readVolatile`/`writeVolatile`, as for any device pointer | `Volatile<T>.read()`/`write()` | as A |
| New surface | none: more accepted C types in the check | a pointer-to-cell type at the C boundary | an attribute |

## 3. Decision: A

1. **A pointer field of an imported struct also matches a pointer to volatile, one level, at the pointee**: `*mut T`
   (C `T *`) matches `T volatile *`, and `*T` (C `T const *`) matches `T const volatile *`. The import assertion is
   `_Generic(member, T *: 1, T volatile *: 1, default: 0)`. The size assertion is unchanged.
2. **Accesses need no conversion.** A pointer field is already read and written through `uintptr_t` (§31.3, for
   `const` members), and is never borrowed (§31.2, N0294), so the qualifier causes no warning and no access through a
   pointer of the wrong type.
3. **Accesses through the pointer stay the program's**: device memory is read and written with `readVolatile` and
   `writeVolatile` (§29.1), as through any other device pointer. A plain `read` through it is not made volatile.
4. **A volatile member** (`volatile uint32_t`, `T *volatile`) is declared with its plain type, as it already could
   be: every access is C's member access, which is volatile.
5. **`ceesafec cbind`** declares such members (rules 1 and 4) instead of making the struct opaque. A volatile two
   levels below the member (`volatile int **`), an array of volatile (`volatile uint8_t regs[4]`, checked through the
   member's address, which keeps the qualifier), and volatile in a function's parameter or result, or in data, are
   still left out.

A, because it is the C type's exact value and layout, adds nothing to learn, and keeps volatility where CeeSafe already
puts it: on the access. B cannot spell `volatile void *`; C adds an attribute whose only effect is a looser check.

## 4. Consequences

- type-system.md §31.1 and §31.3 state rules 1 to 4; tooling.md §11.2 states rule 5.
- CeeVM's display.cee can declare `base: *mut void` and drop its `@cvalue` offset check.
- Tests:
  - corpus `ffi/c-volatile-pointers.cee`: a C struct with `volatile void *`, `volatile uint32_t *` and
    `const volatile uint8_t *` members, a `volatile uint32_t` member and a `uint32_t *volatile` one, read and
    assigned from CeeSafe, with `readVolatile` and `writeVolatile` through the pointers, the C side seeing the
    writes; it fails its static assertion with 0.95.84. Built with `cl` in windows.yml.
  - `tests/cbind/fixture.h`'s `fx_vol` (until now opaque, by a reviewed edit of tools/cbind_check.py's expectation)
    is declared with such members; `fx_vol_deep` (`volatile int **`) and `fx_vol_array` (`volatile uint8_t[4]`)
    stay opaque, each with its reason; the command writes what tools/cbind.py writes, and the program over the
    binding builds and runs.
  - `emit-c/static-here.c`: its three pointer-field assertions (`kobject_type.name`, `list_node.next` and `.prev`)
    gain the volatile association, by a reviewed edit of those lines.
