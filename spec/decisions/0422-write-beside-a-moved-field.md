# ADR 0422 — Writing a field beside one that was moved out

- Status: **Accepted** by the owner, 2026-12-19 ("Yes, I accept ADRs 0420-0424"). Proposed the same day; **implemented**
  in PR #30 and released in ceesafec 0.95.113. Found by CeeUI (its CEESAFE-FINDINGS R5): `Stack.draw` takes its layer
  closures out of its view, `let under = view.under;`, and then could not set `view.look.elementId`.
- Scope: type-system.md §14.4, the move checker's write check (`src/nir/move_check.cee`, `checkWrite`), two corpus
  tests and one reviewed expectation. No change to destruction (§14.5).

## 1. Context

§14.4 said: "Assigning a field `p.f` requires the rest of `p` to be initialised (no piecewise construction of an
uninitialised struct)". The checker applied it to every part of `p` that was not initialised, whatever the reason:
one that was never assigned, or one that was moved out. So after a partial move

```ceesafe
let n = v.name;        // v.name is moved out
v.look.id = 3;         // N0250: cannot assign to 'v.look.id': the rest of 'v' was moved
```

was refused, although reading `v.look.id` there is allowed (ADR 0114 §2.1) and the write replaces a value that is
still there. A program has to copy `look` into a local, change it there, and give up writing through `v`. The rule's
purpose is the first half: a struct is made whole, by a struct literal, and never a field at a time. Moved-out parts
were caught by accident.

Destruction already works part by part: "A partially moved struct destroys only the fields it still has", with a drop
flag where a move happens on some paths only (§14.5). Nothing about the write needs the moved part.

## 2. Decision

1. **A field `p.f` may be written when each other part of `p` is initialised or moved out.** `let n = v.name;
   v.look.id = 3;` checks; so do `v.title = …` and, as before, `v.name = …`, which gives the moved part back. Once
   every part is assigned, `p` can be read whole again.
2. **These are still refused:**
   1. A part that may never have been assigned: piecewise construction, N0212. The message now says so: "cannot
      assign to 'p.name': 'p' may not have been assigned a value; a struct is made whole, with a struct literal" (it
      used to say that `p` was read).
   2. A struct with a `drop` block around `f`, as before (it is never partially moved, N0252, so a missing part means
      the whole value went).
   3. **A write into a box that was moved.** When `p.f` goes through a `Box` whose allocation was moved
      (`eat(b); b.s = …`), the box's contents went with it and there is nowhere to write: N0250, "the rest of 'b' was
      moved". A field moved out of a box that stays, `let a = b.a; b.a = …; b.c = …;`, is case 1.
3. **Nothing else changes.** A whole read of `p` while a part is moved out is still N0250. What is destroyed, and when,
   is §14.5's.

## 3. Options not taken

- **Allow the write only after a partial move, never after a whole one** (`let w = v; v.title = …;`). For a struct
  held by value, the storage is still the local's, and destruction is part by part either way. Only a box's
  allocation goes with a whole move, and §2.2.3 covers that.
- **Keep the rule and document the workaround** (copy the field into a local). Every program that takes a closure
  or a buffer out of a struct and then updates the struct pays for it, as CeeUI's views do.

## 4. Consequences

- `tests/reference/tests/corpus/run-pass/adr0422-write-beside-a-moved-field.cee` writes beside a moved field, gives
  it back, reads the struct whole, writes into a wholly moved struct, and does the same inside a box. It is checked
  with `--check-leaks`: each `String` is destroyed once. Expected output 3, 2, 7, 1, 6, counted by hand.
- `tests/reference/tests/corpus/check-fail/adr0422-write-beside-a-moved-field.cee`: a whole read after a partial
  move (N0250), piecewise construction (N0212), a struct with a drop block (N0250), a write into a moved box
  (N0250), and a struct never assigned on one path and assigned then moved on the other (N0212). For that last case
  the move checker keeps a bit of its own, "may never have been assigned", joined over paths: "may be uninitialised
  and not moved" does not survive a join (found in review of PR #30).
- **A reviewed change of expectation:** `check-fail/generic-moves.cee` line 19, `q.first = q.second;` while
  `q.first` is borrowed, expected N0250 and N0240. It now gets N0240 alone: moving `q.second` into `q.first` is this
  ADR's case 1. `check-fail/box-moves.cee`'s write after a whole move of a box keeps its N0250 (case 2.3).
- Programs that checked still check. Some programs that were N0250 now check.
