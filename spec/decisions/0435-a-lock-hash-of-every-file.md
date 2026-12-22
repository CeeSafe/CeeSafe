# ADR 0435 — A lock hash of every file of a package

- Status: **Accepted** by the owner, 2026-12-22 ("I accept ADR 0435 as recommended."), and implemented the same day, §7:
  every question of §6 answered as recommended. Proposed the same day.
- Scope: `ceesafe.lock` and the index's entries (tooling.md §4.3, §4.6 to §4.8), `packageHash` and its callers
  (`src/packages/`), threat-model.md §4.3. No change to the language.

## 1. Context

1. **The hash leaves files out.** tooling.md §4.3's hash is of the manifest, the `.cee` sources and the files the
   manifest's `c` names (`packageHash`, `src/packages/workspace.cee`). It is not of a header they include, a `.c` file
   another includes, a library in the checkout, or a file `embed` reads (§4.4 says so of the last). threat-model.md
   §4.3 lists this as a known hole; ADR 0434 found it.
2. **Shown** on 2026-12-22, macOS arm64, with a locked git dependency whose `c/a.c` includes `value.h` and `part.c`,
   changing each file in the package cache and running `ceesafec build --offline`:

   | Changed in the cache | Build | The program prints (1 before) |
   |---|---|---|
   | `value.h`, included | exit 0, no message | 41 |
   | `part.c`, included | exit 0, no message | 8 |
   | `a.c`, named by `c` | N0325 | not built |

3. **What it is worth.** The commit names every file, and git checks that when it fetches. The hash is for what
   comes after: a cache another process or a bad disk changed, a cache restored in CI, a repository that answers with
   other contents. It holds for `.cee` files and not for the C, which no checker reads.
4. **Older compilers.** The readers of the lock and of the index take the fields they know and ignore others
   (`readLock`; `src/packages/registry.cee`), and an index entry's `hash` must start with `sha256:`. So a new field can
   be added, and a new form of `hash` cannot: released compilers would report N0325 or N0328 for a good package.

## 2. Proposal

### 2.1 A second field, `files`

A git or registry package's lock entry has, beside `hash`:

```toml
hash = "sha256:…"            # as today
files = "sha256:…"           # of every file of the package
```

`hash` keeps its meaning and is still written and checked, so a lock stays good for older compilers.

### 2.2 What it covers

SHA-256 over, for each file in ordinal order of its path: the path relative to the package's directory with `/`
separators, a zero byte, the file's length in decimal, a zero byte, and its bytes. The files are:

- every regular file under the package's directory (`dir`, else the checkout's root), at any depth;
- every regular file under an `include-dirs` or `lib-dirs` directory, and each file of `c`, that is outside that
  directory and inside the checkout, for `[package]` and every `[target.OS]`, whatever the system.

A `.git` entry is left out. A symbolic link is its path and its target's text and is not followed, so a changed link is
seen; a target outside the files above is not covered. The length keeps one file's bytes from being read as the
next file's name.

A directory outside the checkout (an absolute path, a `$NAME`) is the machine's, as a system library is.

### 2.3 When it is checked

Where `hash` is checked now, after it. A difference is N0325, which names the package and says that a file other than
its sources changed. A file added is a difference too: a new header can be found before another.

### 2.4 Locks and entries without it

- A lock entry without `files` is accepted, and checked by `hash` alone. `ceesafec fetch` adds the field. Nothing warns.
- `ceesafec publish` prints `files`, and `index-check` requires it of entries added after the index adopts it. Published
  entries are only appended, so the old ones keep `hash` alone; `fetch` computes `files` for the lock from the commit.
- `ceesafec audit` shows no change: its committed file has no hashes.

### 2.5 What stays open

A path dependency still has no hash. The hash does not say that the code is good, only that it is what was locked. A
file changed between the check and the C compiler's reading of it is not noticed.

## 3. Cost

Measured on macOS arm64, 2026-12-22. The compiler's own SHA-256 (`src/support/sha256.cee`, `-O2`): 200 MB in 1.28 s of
processor time, about 156 MB/s. Of the 176 distinct packages in one developer's cache, the median holds 30 kB; the
largest with C files, directories or `embed` holds 2.1 MB, about 14 ms; the largest of all holds 21.5 MB, about 140 ms
for each command. That excludes reading the files, which was not measured apart. §6's question 2 is about the last.

## 4. Alternatives

- **Change what `hash` covers.** One field, but every lock and every published entry stops matching, and released
  compilers reject the new ones (§1.4).
- **Follow the `#include`s.** Less to read, but the answer depends on macros, on the C compiler and on its flags; what
  is missed is missed silently, which is the fault being repaired.
- **Ask git** (`git status`, or the commit's tree). Needs git and its index for every command, trusts the checkout's own
  `.git`, which lies in the same cache, and gives SHA-1 names.
- **Make the cache read-only.** Guards against accidents alone, and detects nothing.
- **Leave it recorded** in the threat model, as now.

## 5. Tests

`tools/package_tests.py`: the table of §1.2 with N0325 in every row; a file added, removed, renamed; a link changed; an
`include-dirs` outside `dir`; a lock without `files`, before and after `fetch`; a lock with it read by the release
stage 0; CRLF text files on Windows. The expected hash comes from a few lines of Python, not from ceesafec.

## 6. Questions for the owner

1. **A second field beside `hash`**, which keeps every existing lock valid? *Recommended:* yes, named `files`.
2. **Every file, or only for packages with `c`, `include-dirs`, `lib-dirs` or `embed`?** *Recommended:* every file of
   every git and registry package: one rule, and the cost is small but for very large repositories.
3. **A lock without `files`:** accepted silently, or with a warning to run `ceesafec fetch`? *Recommended:* silently.
   `ceesafec audit` could name such packages later.
4. **Require `files` of new index entries** once a release writes it? *Recommended:* yes, as a change to the index's own
   checks, made after that release.

## 7. As implemented (2026-12-22)

`filesHash` (`src/packages/files_hash.cee`), checked by `checkFiles` (`src/packages/resolve.cee`) after `hash`. What §2
did not say, or says otherwise:

1. **`[embed] roots` count too.** A package may embed from a directory of its checkout outside its own (§4.1); §2.2 left
   those out, though §1.1 lists embedded files among what is missed. The files under them are covered.
2. **`publish` hashes the commit, not the working tree.** The tree also holds what git ignores (`out/`) or does not know,
   and every user's checkout would differ from its hash. Both hashes are now made from a checkout of the commit in a
   temporary directory, made as `fetch` makes one. For `hash` this changes nothing but on Windows, where a working tree
   with CRLF lines gave a hash no checkout has.
3. **Links on Windows.** Whether git makes them there depends on the machine's rights. Checkouts are now made with
   `core.symlinks=false` on Windows, so a link is a file with its target's text on every machine, and hashes as the link
   does elsewhere. A C file that includes a header through a link in the checkout does not build on Windows; that was so
   already without those rights. A checkout made before, with real links, is N0325 until it is deleted.
4. **What no commit holds** (a pipe, a device) and what cannot be read is N0325, not passed over. So is a file another
   program leaves in a checkout, such as Finder's `.DS_Store`.
5. **N0325 names the checkout to delete**, which is then fetched again. It does not propose `ceesafec fetch`, which would
   lock the changed files.
6. **`index-check`** compares `files` where an entry has it. Requiring it of new entries is left for the index (§2.4), after
   a release writes it.
7. **Found on the way:** removing what an interrupted fetch left of a checkout followed its symbolic links, and deleted the
   files of a directory outside the cache that one led to. Links are now removed themselves (`removeTree`).

Tests: `tools/package_tests.py`, `every_file_hashed` (§5's list; the expected hash is Python's) and `leftover_checkout`.
