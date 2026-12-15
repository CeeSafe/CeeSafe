#!/bin/sh
# The tree's ceesafec on macOS arm64 (.buildkite/pipeline.yml; any Mac with the command line tools can run it):
#
#   1. the latest released ceesafec, checked against its SHA256SUMS, builds the tree's, which builds itself;
#   2. the seed: the C it emits for itself, built by cc alone, emits the same C again (release.yml's seed-check);
#   3. the whole corpus, natively, and the package tests.
#
#   sh tools/ci_macos.sh [a ceesafec to start from, instead of the release]
#
# Logs go to out/ci/. No credential is read: the release is public.
set -eu
cd "$(dirname "$0")/.."
[ "$(uname -s) $(uname -m)" = "Darwin arm64" ] || { echo "ci_macos.sh: not macOS on arm64" >&2; exit 2; }
rm -rf out/ci
mkdir -p out/ci
sw_vers
cc --version | head -1

first=${1:-}
if [ -z "$first" ]; then
    echo "--- The latest released ceesafec"
    from=https://github.com/CeeSafe/CeeSafe/releases/latest/download
    for file in ceesafec-osx-arm64.tar.gz SHA256SUMS; do
        curl -fsSL --retry 5 --retry-all-errors -o "out/ci/$file" "$from/$file"
    done
    (cd out/ci && grep ' ceesafec-osx-arm64.tar.gz$' SHA256SUMS | shasum -a 256 -c - && tar -xzf ceesafec-osx-arm64.tar.gz)
    first=out/ci/ceesafec
fi
"$first" --version

echo "--- ceesafec from the tree, then from itself"
"$first" build -o out/ci/first
out/ci/first build -o out/ceesafec
out/ceesafec --version

echo "--- The seed builds with cc alone and emits itself"
out/ceesafec build --emit c -o out/ci/seed
cc -std=c11 -O2 -ffp-contract=off -fno-math-errno -I out/ci/seed out/ci/seed/*.c -o out/ci/seeded -lm -lpthread
out/ci/seeded build --emit c -o out/ci/again
diff -r -x ceesafe_link.txt out/ci/seed out/ci/again
echo "the same C"

failed=0
echo "+++ The corpus"
python3 tools/run_corpus.py --compiler out/ceesafec --corpus tests/reference/tests/corpus > out/ci/corpus.log 2>&1 || failed=1
grep '^FAIL' out/ci/corpus.log || true
tail -20 out/ci/corpus.log

echo "+++ The package tests"
python3 tools/package_tests.py --compiler "$PWD/out/ceesafec" > out/ci/packages.log 2>&1 || failed=1
tail -20 out/ci/packages.log

exit "$failed"
