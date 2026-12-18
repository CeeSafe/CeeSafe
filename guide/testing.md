# Testing

A test is a function marked `@test`, and `ceesafec test` runs a package's tests, each as its own process.

## Writing tests

```ceesafe
/// The bytes 0..n, or the allocation failure.
fn numbers(n: u64) -> Result<Vector<u8>, AllocError> {
    var v = Vector<u8>.create();
    for (k in 0..n) {
        v.push(truncate<u8>(k))?;
    }
    return Ok(v);
}

@test
fn counts() -> Result<void, TestFailure> {
    let made = numbers(3);
    CheckResult<Vector<u8>, AllocError>.isOk(borrow made, "three bytes fit")?;
    match (made) {
        Ok(v) => {
            Check.equalU64(3, v.length as u64)?;
            let expected = [0u8, 1, 2];
            Check.equalBytes(expected[..], v.view())?;
        }
        Err(_) => { return Check.fail("unreachable after isOk"); }
    }
    return Ok();
}

@test
async fn waits() -> Result<void, AsyncError> {
    await Timer.sleep(1)?;
    return Ok();
}
```

- **Shape.** A test takes no parameters and returns `void` or `Result<void, E>`. An `Err` is its failure, and so is a
  panic. It may be `async`. An `async fn` test is async code, so it cannot call what may block a thread, such as
  reading a file with `File` (N0295): read files in a plain `@test fn`, or through `Async.blocking`.
- **Checks.** `Check`'s functions (`isTrue`, `equalU64`, `equalText`, `equalBytes`, `fail`, …) return
  `Result<void, TestFailure>`, so a failed check returns from the test with `?`, destroying what it holds as any return
  does.
- **Where.** Tests go beside the code, or in the package's `tests/` directory (`tests = [...]` in the manifest). They
  see the package's items that are not public, except those marked `private`, which stay in their own file. The
  items of the `tests/` files are theirs alone: a helper there may have the name of one of the package's items
  (`fn contains(…)` beside the library's own `contains`) and means the helper in the test files, while the library
  keeps its own.
- **`build` leaves them out**, so calling a test from other code is an error (N0348).

## Running them

```text
ceesafec test                          every test
ceesafec test --filter parse --jobs 4  those whose name contains "parse", four at a time
ceesafec test --interp                 in the interpreter: a virtual clock, a fixed run order
ceesafec test --sweep alloc            each passing test again, once per allocation, that allocation failing
ceesafec test --sweep cancel           each passing async test again, cancelled at each of its suspensions
ceesafec test --show-output            the output of tests that pass too
ceesafec test --format json            one JSON document, for CI
```

Each test runs as its own process, so a panic or a crash ends only that test. Tests run in the order of their names.
Each is reported as passed, failed, panicked, crashed (a signal), exited (it called `Process.exit` itself), timed out
(`--timeout`, 60 seconds by default) or leaked, natively and with `--interp`. A leak fails a test: CeeSafe has no
garbage collector, so memory still allocated at the end is a bug. A failing test's output is shown under its name (a passing test's too with `--show-output`), and
a test failing with its own enum names the variant. A `--filter` that matches no test is an error, and `--sweep` runs
natively only. `ceesafec test --help` lists the options.

Under `--sweep alloc` a run may return an error; it may not panic, crash or leak. One kind of panic is set apart: a
`!` or `?` that unwraps the failed allocation in a file that has `@test` functions is counted as "unwrapped by the
test itself", not as a sweep failure, since tests and their helpers may unwrap. That goes by file: a `!` in the code
under test counts the same when its file holds tests too. A second kind is set apart as well: "async frame stack: out
of memory", the defined end of a recursion through `await` that finds no memory for its frames (as a stack overflow
ends a sync program), counted as "stopped by a stacked await out of memory". `--sweep-strict` makes every such panic a
failure; use it for code that must return the error.
