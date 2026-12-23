# Decision 0013 — The runtime exception covers `lib/std`

- Status: **Accepted** by the owner, 2026-12-23 ("I'm happy to do both licenses.", asked whether to name `lib/std` in
  the runtime exception and to offer `json` of CeeSafeLibs under MIT too, for an editor under the MIT licence). In force
  once merged.
- Relates to: `COPYING.RUNTIME`, Decision 0008 (CeeSafe owns its library), Decision 0012 (which last changed the
  notice).

## Context

`COPYING.RUNTIME` named the C runtime, `lib/core` and generated C, and said that everything else is GPL-2.0-only
without the exception. `lib/std` is compiled into the programs that use it, as `lib/core` is, but was not named:

- 14 of its 38 files have the SPDX line `GPL-2.0-only WITH Classpath-exception-2.0`, a grant the notice did not make;
- the other 24, `collections.cee` and `fs.cee` among them, have no licence line;
- `README.md` says that the library code put into every program carries the exception.

Read strictly, a program that uses a `HashMap` was a combined work under the GPL.

## Decision

1. `COPYING.RUNTIME` names `lib/std` beside `lib/core`: every file in the two directories, with or without an SPDX line.
2. `lib/kernel` is not changed here: the notice does not name it, though its files have the exception's SPDX line. That
   is a separate question.
3. The notice no longer gives `tests/reference/lib/core/` as `lib/core`'s place: Decision 0008 moved it to `lib/core`.

## Who holds the copyright

Every commit to `lib/std` is under the owner's name or Claude's. `host.cee` and `sync.cee` began as the
files of the language CeeSafe forked from (Decision 0008), with the exception's SPDX line already in them. The owner
holds the copyright in that earlier project too (the owner, 2026-12-23), so the grant covers those two files as well.
