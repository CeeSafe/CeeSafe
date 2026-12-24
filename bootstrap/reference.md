# Stage 0 and the fixed points

Updated only by an explicit change of stage 0 (below), never silently.

## Release stage 0 (Decision 0009)

CeeSafe builds itself. A checkout's first `ceesafec`, and every release's, comes from a released `ceesafec`:
`tools/bootstrap_release.sh STAGE0`, with the chain recorded there for the stage 0's version.

| Item | Value |
|---|---|
| Compiler | `ceesafec 0.95.117`, `https://github.com/CeeSafe/CeeSafe/releases/download/v0.95.117/ceesafec-linux-x64.tar.gz` (and `ceesafec-osx-arm64.tar.gz` on a Mac) |
| sha256 | `7943d0f3d6ac72cb76778e475cf361053301cc391b969fe1f5c8f40951c5debb` (linux-x64), `1c96463dd153329422dea6689aba234d7a52f491c31bba34a061d92c2aaba953` (osx-arm64) (v0.95.117's `SHA256SUMS`) |
| Chain | none: 0.95.117 builds the tree directly (`tools/bootstrap_release.sh`) |
| Workflows | `release.yml` and `tests.yml`, `checks.yml`, `windows.yml`, `freebsd.yml`, `linux32.yml` and `gcc15.yml`: every one builds the tree from this release's linux-x64 archive (before 2026-11-23, `freebsd.yml` used 0.51.1 and `linux32.yml` 0.82.0) |
| Checked | 2026-12-21 at the commit that makes it stage 0 (`edf7add6`): `tools/bootstrap_release.sh` with no chain and `tools/fixed_point.py`, from the released archives, on macOS arm64 and on Ubuntu 24.04 x64 (gcc 13.3), fixed point reached on both with the same `main.c` (sha-256 `2449e4df21de38ca…`); `checks.yml`, `linux32.yml`, `freebsd.yml`, `windows.yml` and `gcc15.yml` built the tree from the linux-x64 archive and passed (runs 50863039399, 50863061995, 50863054459, 50863046881, 50863070334). `release.yml` runs only on a tag, so it has not run with it yet |

A platform with no release builds a first `ceesafec` from a release's C seed (`ceesafec-<version>-seed.tar.gz`,
`bootstrap/seed/README.md`) with a C compiler alone.

### Changing stage 0

1. Pick a released `ceesafec`, normally the newest.
2. Find the chain from it to the tree: the newest commit it builds, a bridge (that commit with the next commit's
   `src/library`) where a commit uses library code it adds, and so on; often the release builds the tree at once and
   the chain is empty. Record it in `tools/bootstrap_release.sh` under the release's `--version`.
3. Record the version, URL and hashes above; keep the old row in the history below.
4. Run the bootstrap and the fixed point on macOS and Linux, and note the result in ROADMAP §10.

## History

| Date | Stage 0 | Reason |
|---|---|---|
| 2026-10-30 | the reference compiler 0.3.1 to 0.6.0 | the port: CeeSafe was built by the compiler it was ported from until it built itself (P6) |
| 2026-11-01 | ceesafec 0.2.0 (Decision 0009) | the reference compiler's releases are no longer public |
| 2026-11-01 | ceesafec 0.3.2 | the first release built from a CeeSafe release; it builds the tree with no chain (`tools/bootstrap_release.sh` keeps 0.2.0's) |
| 2026-11-20 | ceesafec 0.78.1 | the owner: "we need to replace it with a latest version": 0.3.2's chain ended in 0.8.0, which held the compiler's own sources to 0.8.0's language (no `let _`, no two-phase borrows) |
| 2026-11-23 | ceesafec 0.94.5 | the owner: "We need to unify the ceesafec version … to the latest released one instead of 0.51.0 and 0.78.1": one stage 0 for every workflow, the latest release; `freebsd.yml`'s 0.51.1 had refused a line 0.78.1 accepts |
| 2026-11-25 | ceesafec 0.95.10 | the owner: "Move stage 0 to 0.95.9 or later": the newest release, which builds the tree with no chain; the compiler's own sources may now use what 0.95.10 accepts, ADR 0218's float methods and the runtime's `ceesafe_math_*` among them (ADR 0248 §2.3 and §6.2) |
| 2026-12-21 | ceesafec 0.95.117 | the owner: "use the latest release version 0.95.117": the newest release, which builds the tree with no chain; the compiler's own sources may now use what 0.95.117 accepts, and its runtime turns off the gcc 15 passes that miscompile the generated C (issue 39), so gcc 15 may build the stage from it |

## Fixed points

Each verified fixed point (ROADMAP P6) archives its manifest in `bootstrap/fixed-point/`: the commit, the stage-0
binary's hash, the C compiler, every output's sha256 and the subprocess audit. Rerun with
`python3 tools/fixed_point.py --stage0 <stage 0> --commit <commit> --work <dir> --manifest <file>`; the C hashes must
equal the archived ones.

- 2026-10-30, `1b1aae4`, the reference compiler 0.6.0 as stage 0: macOS arm64 (Apple clang 21) and Linux x86-64
  (GCC 12), same C (`main.c` `40374dbf…`).
- 2026-10-30, `8941c10`: fixed point on CeeSafe's names with a bootstrapped ceesafec as stage 0, on macOS arm64
  (Apple clang 21) and Linux x86-64 (GCC 12): gen 1 = gen 2 = gen 3 = stage 0, C the same on both hosts
  (`main.c` `4b73077c…`); manifests `bootstrap/fixed-point/2026-10-30-p6r-*.md`.
- Later ones: `bootstrap/fixed-point/2026-10-3*-*.md` (P7, P8, the specification), each with a ceesafec as stage 0.
