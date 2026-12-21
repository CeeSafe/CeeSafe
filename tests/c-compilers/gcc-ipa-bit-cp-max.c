/* GCC 15 at -O2 miscompiles this valid C11 (found 2026-12-21 from CeeDocker's wait for a database lock; issue 39).
 *
 * `outer` is called with 0 and with 30000, and passes the larger of its argument and 0 to `middle`, which passes it to
 * `inner`. This run takes the call with 30000, so it must print 30000. GCC 15.2 and a GCC 16 snapshot (20260322),
 * x86-64, print 0 at -O2, -O3 and -Os: -fipa-bit-cp takes every bit of `middle`'s parameter for zero, though the value
 * ranges in the same dump (-fdump-ipa-cp-details) are right. -O1 and -fno-ipa-bit-cp print 30000, and so do GCC 13.4
 * and 14.3. It is GCC's PR 128092 (https://gcc.gnu.org/bugzilla/show_bug.cgi?id=128092), fixed in 17 by r17-7401 and
 * not yet in 15 or 16 (2026-12-21). rt.h turns the pass off (spec/c-backend.md 1.1): when this prints 30000 under
 * plain -O2 on every GCC from 15 on that ceesafec supports, the workaround can go.
 *
 *   gcc -std=c11 -O2 gcc-ipa-bit-cp-max.c && ./a.out
 */
#include <stdint.h>
#include <stdio.h>
static volatile int64_t seen;
static __attribute__((noinline)) void inner(int64_t x) { seen = x; }
static __attribute__((noinline)) void middle(int64_t x) { seen = 1; inner(x); }
static __attribute__((noinline)) void outer(int64_t x) { seen = 2; middle(x > 0 ? x : 0); }
int main(int argc, char **argv) {
    (void)argv;
    if (argc > 1) {
        outer(0);
    } else {
        outer(30000);
    }
    printf("%lld\n", (long long)seen);
    return seen != 30000;
}
