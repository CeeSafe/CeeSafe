# ADR 0386 — Type aliases, revisited after ADR 0215: still none

- Status: **Rejected** by the owner, 2026-12-17 (as recommended); asked for by the Laravel for Rust port
  (CeeSafe/laravel, CEESAFE_GAPS.md: "No type aliases", for a function type written as a field, a parameter and an
  optional). ADR 0215 (accepted 2026-11-24) decided "no type aliases" and listed, in its §4, what would change that.
  This ADR measures the port against that list and recommends **keeping the decision**.
- Scope, if accepted as recommended: none in the specification. The guide's types page gains the example of §2.2.

## 1. Context

1. **The gap.** `withDatabase(section)` keeps a configuration callback whose type is

   ```ceesafe
   @effects(alloc) fn(borrow mut DatabaseConfig, borrow mut Env) -> Result<void, AllocError>
   ```

   written as a field, a parameter and an optional of it: three times. `type DatabaseSection = …;` is N0101 with
   0.95.102 (2026-12-17): "CeeSafe has no type aliases; write the type where it is used, or declare a struct that
   holds it".
2. **ADR 0215 §4, "What would change this":**
   - "A port that carries hundreds of uses of one long type that is not a `Result` and cannot be a struct." The
     Laravel port has three uses of this one, and no other long type that repeats (its other repeats are `Result`s
     with a fixed error, ADR 0215 §1's first row).
   - "Function types becoming common in signatures (callback-heavy libraries)." Laravel is callback-heavy in its API,
     but in CeeSafe its callbacks become interface implementations (handlers, commands, migrations) or, after
     ADR 0375, boxed closures whose types appear where they are stored: a router's vector, a scheduler's.
3. ADR 0215 §1 counted the longest repeated function type at three uses in 674,164 lines. The port adds one more of
   the same size.

## 2. Decision (recommended)

### 2.1 No type aliases

ADR 0215 §2's reasons hold as written: a type in a signature is its own definition, every tool that prints a type
would have to choose between two spellings, and the measured need is small. Neither condition of its §4 is met.

### 2.2 For a function type that repeats: a struct with one field

```ceesafe
public struct DatabaseSection {
    configure: @effects(alloc) fn(borrow mut DatabaseConfig, borrow mut Env) -> Result<void, AllocError>;
}
// a field `section: DatabaseSection?`, a parameter `section: DatabaseSection`,
// called `section.configure(mut config, mut env)`
```

The type is written once, the name means one thing in every message, and the struct has a place for a method that
applies it. This is ADR 0215 §2's fourth reason, applied to a function type; the guide's types page shows it.

## 3. Alternatives considered

- **Aliases for function types only** (ADR 0215 §3's third option). The one case the port names; it still costs
  reason 2 (two spellings of one type in every tool), for three uses.
- **Generic aliases.** ADR 0215 §3; nothing new argues for them.
- **Reopen ADR 0215 on taste.** The owner may; this ADR records that the port's evidence does not.

## 4. Consequences

- None for the language, the compiler or the backends.
- The gap list's row can say "By design (ADR 0215, re-measured in ADR 0386)", with the struct of §2.2.

## 5. Testing

None: no change. The guide's example is checked by the guide's own example tests.

## 6. Questions for the owner (answered 2026-12-17: as recommended)

1. Keep "no type aliases" (ADR 0215), since the port meets neither condition of its §4? Recommended: **yes**.
2. Add §2.2's one-field struct for a function type to the guide's types page? Recommended: **yes**.

The owner kept ADR 0215 and accepted §2.2's example for the guide's types page.
