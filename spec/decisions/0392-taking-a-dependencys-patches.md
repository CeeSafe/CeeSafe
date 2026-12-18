# ADR 0392 — Taking a dependency's `[patch]`: `patches = true`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md).
- Scope: the manifest (a dependency's `patches` field), the resolver (`src/packages/manifest.cee`,
  `src/packages/resolve.cee`), tooling.md §4.1 and §4.2, the diagnostics table, the guide's packages page,
  `tools/package_tests.py`. No change to the language. Amends ADR 0174 (patching a dependency) without reversing it.

## 1. Context

1. The gap: "A `[patch]` applies only in the package being built, not in a package that depends on the one that has
   it." The skeleton (`skeleton/ceesafe.toml`) depends on `laravel`, which depends on `postgres` (CeeSafe/
   PostgresClient), whose manifest names `sha256` and `encoding` by paths beside its own checkout
   (`../../CeeSafeLibs/...`). A git dependency cannot follow such a path (N0322, ADR 0152), so `laravel`'s manifest
   has a `[patch]` that takes both from CeeSafeLibs by git. The skeleton repeats that `[patch]`, word for word, with
   a comment explaining why; and so will **every application** that depends on `laravel`, by path or by git, each
   needing to know which commit of CeeSafeLibs `laravel` chose, and to change it when `laravel` does.
2. This is ADR 0174's rule working as written: "Only the root's. The manifest of the package being built is the only
   one whose `[patch]` is read: a library cannot change its users' sources." (tooling.md §4.2: "A dependency's own
   `[patch]` is not applied.") ADR 0174 §3 chose it so that "a library's patch would [not] reach its users' builds
   unasked. The root owns the build; it alone chooses." That reason stands. What it did not foresee is a library
   whose build **needs** a patch, so that every user must copy it.
3. Verified with ceesafec 0.95.102 (2026-12-17), with four packages in a scratch directory: `b` names `x = { path =
   "../nowhere/x" }`; `a` depends on `b` and has `[patch] x = { path = "../x" }`; `app` depends on `a` by path.
   `ceesafec fetch` in `a` resolves and `check` is clean; in `app` it is N0322, "'x': no ceesafe.toml in
   '../nowhere/x'", at `b`'s manifest, until `app` repeats `a`'s `[patch]`.
4. The root cause in this case is PostgresClient's manifest, which should name its dependencies by git, and its
   maintainers can fix that. But the same need comes back whenever a library depends on a package with a broken or
   outdated dependency and its author patches it, which is what `[patch]` is for.

## 2. Decision

A dependency may be marked **`patches = true`**: the root then takes that dependency's patches as its own.

```toml
# skeleton/ceesafe.toml
[dependencies]
laravel = { path = "..", patches = true }      # or { git = "…", rev = "…", patches = true }
```

- **What is taken.** A manifest's *patches in effect* are its own `[patch]` entries, then, for each of its
  dependencies marked `patches = true`, that dependency's patches in effect, recursively. A name the manifest itself
  patches keeps its own entry; two taken entries for one name that give the same source are one; two that give
  different sources are N0321 at the second dependency's `patches`, naming both manifests, and the root resolves it by
  patching the name itself. The build applies the **root's** patches in effect exactly as ADR 0174 applies the root's
  `[patch]` today: everywhere in the graph, before anything else is done with the dependency.
- **Only by the root's choice.** Nothing is taken unless the root marks the dependency (directly, or through a chain
  of `patches = true` from the root). A library still cannot change its users' sources unasked; the user asks with one
  word, beside the dependency it trusts. A dependency's `[patch]` that no chain reaches is parsed and not applied, as
  today.
- **Where a taken patch's `path` points.** It is relative to the manifest that holds it, as a dependency's `path` is.
  If that manifest is in a git checkout, the path must stay inside the checkout and names a package of that commit
  (tooling.md §4.2's rule for a git package's path dependencies, N0322 otherwise). Its package is "code the user works
  on" (may embed from outside its directory, tooling.md §4.1) only if the root's own patch, or a manifest the root
  reaches through path dependencies alone, holds it, as for any path dependency.
- **Order.** The resolver reads the root's manifest, then the manifests of the dependencies its chain of
  `patches = true` names (each one patched by the root's own `[patch]` first, so the root can still choose the source
  of a dependency it takes patches from), computes the patches in effect, and resolves the rest as today. A dependency
  marked `patches = true` that is itself patched to another source gives the patched source's `[patch]`.
- **Where it is allowed.** `patches` is a boolean on a `[dependencies]` entry of any manifest (in a dependency's
  manifest it only matters when a chain from the root reaches it). On a `[test-dependencies]` entry, and with a value
  that is not a boolean, it is N0321. On a `[patch]` entry it is N0321 too: a patch replaces a source, it does not
  bring more patches.
- **Unused patches.** A taken patch that names no package of the build is not an error: the library may patch a
  package that only its own tests or another platform's build reach. The root's own unused patch stays N0321
  (ADR 0174).
- **The lock** records each patched package's source, as it does now. A dependency's `[patch]` that changes (a new
  commit of `laravel` with another CeeSafeLibs commit) changes the resolution, and `check` and `build` report N0324
  until `ceesafec fetch`, as for any change that affects the lock.

## 3. Alternatives

- **Apply every dependency's `[patch]` automatically** (patches inherited by default, the root's winning, conflicts
  an error). It needs no new word, but reverses ADR 0174's principle: any library, at any depth, could redirect a
  package of its users' builds without their manifest saying so, and the build's sources would depend on which
  libraries happen to carry a `[patch]`. It also makes resolution iterate (a patch can bring in a manifest with more
  patches, or remove one), where the opt-in reads a known list of manifests first.
- **Only path dependencies' patches** (a workspace's members share patches). It fixes the skeleton, which names
  `laravel` by path, but not an application that names `laravel` by git, which is every real user.
- **A `[patch]` entry that imports another manifest's patches** (`[patch] from = ["laravel"]`). The same effect, but
  a `[patch]` table whose keys are package names would gain a key that is not one, and the choice would be away from
  the dependency it concerns.
- **Nothing; fix PostgresClient.** It should be fixed (CEESAFE_GAPS.md lists it), but the need is general: Cargo's
  users meet it as "`[patch]` in a dependency is ignored" and work round it the same way, by copying.

## 4. Consequences

- The skeleton's manifest loses its `[patch]` and its comment, and writes `laravel = { path = "..", patches = true }`.
  An application that names `laravel` by git does the same, and follows `laravel`'s choice of CeeSafeLibs commit when
  it moves to a new `laravel`.
- ADR 0174 stands: the root alone decides; this adds a way for it to decide "as that dependency does". tooling.md
  §4.2's "A dependency's own `[patch]` is not applied" becomes "…is applied only when the root takes it with
  `patches = true` (ADR 0392)".
- A manifest with `patches = true` is refused by an older ceesafec as an unknown field (N0321), which the
  `ceesafec = ">=…"` requirement makes clear.
- Implementation size: **small to medium**: the field in the manifest reader, a pre-pass in the resolver that reads
  the chain's manifests and merges patches (about 150 lines), messages, tooling.md, the guide, and package tests.

## 5. Testing

`tools/package_tests.py`, a new case beside ADR 0174's "dependency-patch":

- The scratch layout of §1.3: `app` without `patches` is N0322; with `a = { path = "../a", patches = true }` it
  resolves, `x` comes from `a`'s patch (in the lock), and `check`, `run --interp` and `build` print `x`'s value.
- The same with `a` reached by git (a local bare repository), its patch's path inside its checkout; and a patch path
  that leaves the checkout, N0322.
- The root patching the same name: the root's source wins. Two taken patches agreeing: one package. Disagreeing:
  N0321 naming both. A chain of two (`app` takes from `a`, which takes from `c`). A taken patch naming nothing in the
  build: no error. `patches = true` on a test dependency, on a patch entry, and `patches = "yes"`: N0321.
- A changed `[patch]` in `a` after `fetch`: N0324 until `fetch` again.

## 6. Questions for the owner

1. Let the root take a dependency's patches with **`patches = true`** on the dependency (§2), keeping ADR 0174's
   rule that nothing reaches a build unasked? Recommended: **yes**.
2. Make it **transitive** through chains of `patches = true` (§2, "What is taken")? Recommended: **yes**: `laravel`
   may itself take a patch from a database driver, and its users should not need to know.
3. Taken patches that name no package of the build are **not** errors, unlike the root's own (§2)? Recommended:
   **yes**.
4. Separately from this ADR, open an issue on CeeSafe/PostgresClient to name `sha256` and `encoding` by git?
   Recommended: **yes**; with it, `laravel` needs no `[patch]` at all today.

**Answers (the owner, 2026-12-17):** 1. yes, as recommended; 2. yes, as recommended; 3. yes, as recommended; 4. yes, as recommended.

## 7. Implementation (2026-12-17)

- `patches` is read by the manifest (`src/packages/manifest.cee`, with booleans in inline tables in
  `src/packages/toml.cee`); the resolver (`src/packages/resolve.cee`) marks each package reached by a chain of
  `patches = true` from the root, computes the patches the root takes from their manifests, and resolves again with
  them until a round takes what it was given (at most eight rounds; one for a root that takes none, as before). Only
  the last round's messages are reported and only it writes the lock, so a package that is missing until a taken
  patch applies is no error.
- **Where an error is reported.** Two taken patches that disagree are N0321 at the root's dependency through which
  the second is taken (its line in the root's manifest), naming both manifests: the root is where the choice is made,
  and an error in a dependency's checkout is not one the user can edit. A taken patch's path errors (N0322) are
  reported there too. tooling.md §4.2 says so.
- Specified in tooling.md §4.1 (the example) and §4.2 ("Taken patches"), the diagnostics table's N0321, and the
  guide's packages page ("Working on a dependency").
- Tests: `tools/package_tests.py` case 50, taken-patches, as §5 lists them (without, with, the lock's one `x`, `check`,
  `run --interp`, `build`; a changed patch N0324 then `fetch`; the root's own patch wins; agreeing and disagreeing
  patches; a chain of two; an unused taken patch; `patches` on a test dependency, a patch entry, and not a boolean;
  by git, inside the checkout and out of it). Run 2026-12-17 with out/ceesafec built from this tree:
  `python3 tools/package_tests.py`, 45 checks, 0 problems.
