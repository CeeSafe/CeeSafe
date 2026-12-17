# Async tasks

A program that waits for many things at once (timers, sockets, files, other tasks) can run them as **tasks** on one
thread instead of one thread each. An `async fn` is a function whose call is a task; `await` runs a task and gives its
result; while it waits, other tasks of the same thread run. CeeSafe's tasks are **structured**: every task a program
starts has returned before `Async.run` returns, so a task may borrow its caller's locals, just as a function call may.

## Async functions and `await`

```ceesafe
async fn add(a: i32, b: i32) -> i32 => a + b;

async fn checked(x: i32) -> Result<i32, StringView> {
    let y = await add(x, x);
    if (y > 100) {
        return Err("too big");
    }
    return Ok(y);
}

async fn total(values: Slice<i32>) -> i32 {
    var sum = 0;
    for (v in values) {
        sum = await add(sum, v);
    }
    return sum;
}

fn main() {
    let values = [1, 2, 3];
    Console.writeLine(Async.run(total(values[..])));
    match (Async.run(checked(20))) {
        Ok(v) => { Console.writeLine(v); }
        Err(e) => { Console.writeLine(e); }
    }
    match (Async.run(checked(60))) {
        Ok(v) => { Console.writeLine(v); }
        Err(e) => { Console.writeLine(e); }
    }
}
```

```text
6
40
too big
```

`Async.run(task)` runs a task on this thread until it returns, from ordinary (sync) code. Inside an async fn, `await`
does the same, and `?` works on an awaited `Result` as on any other. A call of an async fn does nothing by itself: it
must be awaited, run or spawned. There is no `Task` or `Future` value to store or return, so a task never outlives the
code that started it:

<!-- ceesafe: fail N0342 -->
```ceesafe
async fn add(a: i32, b: i32) -> i32 => a + b;

fn main() {
    let pending = add(1, 2);
}
```

```text
main.cee:4:19: error[N0342]: a call of the async fn 'add' is a task: await it, or pass it to 'Async.run' (type-system.md §40.1)
  |
4 |     let pending = add(1, 2);
  |                   ^^^^^^^^^
```

`await` is allowed only in an async fn or an async closure (N0341). An async fn may await itself, directly, through
other async fns, or through `dyn` (middleware wrapping middleware): each await on such a cycle takes its callee's frame
from the task's own frame stack, reused from task to task, so recursion is written as in sync code. Running out of
memory for it stops the program, as a deep sync recursion does; `Async.boxed(alloc, f(…))` gives a call a frame from an
allocator instead, with the failure as a value. In freestanding code, which has no frame stack, such recursion is N0343
and `Async.boxed` is the way.

### Async functions as values

An async fn is a value of an `async fn(…) -> R` type, which a field, a vector or a parameter can hold, as a route
table or a scheduler does. An `async (…) => …` literal that captures nothing is one too. An async closure that owns
what it captures is an `async move` literal boxed as a `Box<dyn async fn(…) -> R>`, like a sync owning closure
([Functions and closures](closures.md)). A call through either is a task like any other, awaited, run or spawned:

```ceesafe
async fn double(n: u32) -> u32 {
    let _ = await Timer.sleep(1);
    return n * 2;
}

struct Route {
    path: String;
    handle: async fn(u32) -> u32;
}

fn tagger(tag: String) -> Box<dyn async fn(u32) -> usize> {
    return Box.create(async move (n) => {
        let _ = await Timer.sleep(1);
        return tag.length + n as usize;
    })!;
}

async fn serve(routes: borrow Vector<Route>, tag: borrow Box<dyn async fn(u32) -> usize>) -> usize {
    var total: usize = 0;
    for (route in routes) {
        total += await route.handle(10) as usize;
    }
    return total + await tag(1);
}

fn main() {
    var routes = Vector<Route>.create();
    routes.push(Route { path: String.from("/double")!, handle: double })!;
    routes.push(Route { path: String.from("/next")!, handle: async (n) => n + 1 })!;
    let tag = tagger(String.from("v1")!);
    Console.writeLine(Async.run(serve(routes, tag)));
}
```

```text
34
```

The awaiting frame has room for the largest function or closure body converted to that type anywhere in the program,
as for a call through `dyn`. A closure may run again, so it cannot move what it captured out; one that changes it is
a `Box<dyn async mut fn(…) -> R>`, and a call needs exclusive access to the box while its task runs.

## Running tasks at once: scopes

`Async.scope` starts **children** that run while the scope waits, and returns once every child has. A child is an
async closure, and it may borrow the awaiting function's locals, because the scope cannot return before it does:

```ceesafe
enum Failure {
    OutOfMemory,
    Bad,
}

async fn pause(ms: u64) -> Result<void, Failure> {
    match (await Timer.sleep(ms)) {
        Ok() => { return Ok(); }
        Err(_) => { return Err(Failure.Bad); }
    }
}

async fn say(text: StringView) -> Result<void, Failure> {
    match (await AsyncConsole.writeLine(text)) {
        Ok() => { return Ok(); }
        Err(_) => { return Err(Failure.Bad); }
    }
}

async fn gather() -> Result<u32, Failure> {
    var slow: u32 = 0;
    var fast: u32 = 0;
    await Async.scope(Failure.OutOfMemory, (s) => {
        s.spawn(async () => {
            await pause(200)?;
            await say("slow done")?;
            slow = 100;
            return Ok();
        });
        s.spawn(async () => {
            await pause(10)?;
            await say("fast done")?;
            fast = 20;
            return Ok();
        });
    })?;
    return Ok(slow + fast); // both children have returned
}

fn main() {
    match (Async.run(gather())) {
        Ok(v) => { Console.writeLine(v); }
        Err(_) => { Console.writeLine("failed"); }
    }
}
```

```text
fast done
slow done
120
```

The two children wait at the same time, so the whole takes about 200 ms, not 210. They write with `AsyncConsole`:
`Console.writeLine` blocks its thread, which async code may not do (N0295, below). The rules that keep this safe are the
borrow checker's:

- two children cannot both capture a local that either changes (N0241), and the scope's body cannot use a local a
  child has captured until the scope returns;
- a child cannot borrow a local of the scope's body, which ends before the child may (N0344); a loop that spawns a
  child per item copies what each child reads, or moves it in with `async move () => …`;
- every child returns `Result<void, E>` with one `E`: the first `Err` cancels the other children and is the scope's
  result, after all of them have returned. `oom`, the scope's first argument, is the error if a child's frame cannot
  be allocated.

`Async.scopeIn(alloc, oom, body)` takes the children's frames from an allocator of your choice; `Async.scope` uses the
system heap.

## Starting tasks as you go: task sets

A scope's children are started in its body, from the variables in reach. A server starts a task per connection as
connections come, from a loop that may be in another function. That is a **task set**:

```ceesafe
enum WorkError {
    Failed(u32),
    NoMemory,
}

async fn work(n: u32) -> Result<void, WorkError> {
    match (await Timer.sleep(1)) {
        Ok() => {}
        Err(_) => { return Err(WorkError.Failed(n)); }
    }
    return if (n == 3) Err(WorkError.Failed(n)) else Ok();
}

/// Starts five tasks through the set it is given; at most two run at once.
async fn startAll(set: borrow TaskSet<WorkError>) -> Result<void, WorkError> {
    for (n in 0..5u32) {
        await set.spawn(async move () => await work(n))?;
    }
    return Ok();
}

async fn run() -> Result<void, WorkError> {
    return await Async.tasks(2, WorkError.NoMemory, async (set) => await startAll(set));
}

fn main() {
    match (Async.run(run())) {
        Ok() => { Console.writeLine("all done"); }
        Err(WorkError.Failed(n)) => {
            Console.write("task ");
            Console.write(n);
            Console.writeLine(" failed; the others ran to the end");
        }
        Err(WorkError.NoMemory) => { Console.writeLine("no memory"); }
    }
}
```

```text
task 3 failed; the others ran to the end
```

- `Async.tasks(limit, oom, body)` runs `body` with the set, then waits for every task it started. The set's error type
  is `oom`'s, and must be `Copy` and `Send`.
- `await set.spawn(async move () => …)` waits while `limit` tasks run; `set.trySpawn(…)` is `false` instead.
- One task's error does not stop the others: the set reports the first. The body's error cancels them all.
- A task may outlive the function that started it, so it owns what it captures: no borrows or views (N0349).
  Share through `Arc` or a `Channel`, or pass values in.

### A task that may trap: isolated tasks

A trap (an index out of bounds, an overflow, an unwrapped `Err`) ends the process. A server that serves each
connection in a task of a set can have one connection's trap end that task alone instead (ADR 0175):

- `await set.spawnIsolated(crashed, async move () => …)` starts a task whose trap ends it and every task under it,
  and nothing else. The set counts it as returned `Err(crashed)`, and `set.crashes()` says how many trapped. Its
  result is a number that names the task. `set.trySpawnIsolated(crashed, …)` does not wait for room: it is `null`
  while `limit` tasks run, as `trySpawn` is `false`. `set.cancel(number)` cancels that one task, and the tasks
  under it, where they wait, as a server does when a client gives up on one request (ADR 0319).
- What the task held is left as it was, never freed: its memory, which `Isolation.report()` counts, and its
  sockets. Keep a socket's `stream.closer()` before you give the stream away, and call `shutdown()` on it when the
  task traps, so the peer is not left waiting. `Isolation.watch(set, channel)` tells you of each crash. If the
  stream never left the task, `unsafe closer.closeCrashed(crash)` then closes its descriptor too, which a server that
  meets many crashes needs: each one otherwise keeps a descriptor open for good (ADR 0289).
- The count includes the task's frame and what it allocated. Buffers you allocated and moved into it are counted
  only if you say so after starting it: `Isolation.given(task, bytes)` (ADR 0290).
- What it captures must also be `Send` (N0334). A `Mutex` it held at the trap is poisoned: the next `lock()` traps
  too, and `recover()` takes it anyway. A change to state with no lock, such as two atomics that must agree, goes
  inside `Critical.enter()`, where a trap still ends the process.
- `ceesafec test` reports a test whose isolated task trapped by the test's own outcome.

### A task that computes too long: a bound

A task runs until it waits, so one that computes for a long time (a loop that never ends, a parse that is quadratic
on a hostile input) holds every task of its thread. A program built with `--cflag -DCEE_POLLS=1` can bound how long
one resume of a task may run without waiting (ADR 0186):

<!-- ceesafe: check -->
```ceesafe
enum ServeError {
    NoMemory,
    Crashed,
}

async fn serve(id: u64) -> Result<void, ServeError> {
    var x: u64 = id;
    while (x != 0) { // computes for ever
        x = (x ^ (x >> 1)) | 1;
    }
    return Ok();
}

async fn server() -> Result<void, ServeError> {
    return await Async.tasks(64, ServeError.NoMemory, async (set) => {
        var id: u64 = 1;
        while (id <= 3) {
            let mine = id;
            // A connection that sends files may compute for 2 s between waits; the rest, the program's 250 ms.
            await set.spawnIsolatedBound(2000, ServeError.Crashed, async move () => await serve(mine))?;
            id += 1;
        }
        return Ok();
    });
}

fn main() {
    if (!Async.runBound(250, RunBound.Count)) {
        Console.writeLine("built without -DCEE_POLLS=1: no bound");
    }
    let _ = Async.run(server());
    Console.writeLine(Async.overruns());
}
```

- `Async.runBound(ms, mode)` is the program's bound. An isolated task past it traps with `PanicKind.Overran` at its
  next loop or recursive call, and ends alone, as any trap of an isolated task does. `spawnIsolatedBound(ms, …)` gives
  a task, and every task under it, a bound of its own.
- A task in no isolated unit cannot end alone: `RunBound.Count` counts it (`Async.overruns()`) and lets it go on;
  `RunBound.Panic` ends the process.
- It is caught between the bound and a quarter of it later, never before. Computing in C, or blocking in a system
  call, is not caught: a supervisor's watchdog is still the remedy for that.
- A build without the macro has no polls and runs as fast as before; `Async.runBound` is then `false`. A hot loop
  whose time the program bounds by other means can be marked `@noPoll`.

A bound ends a task; a **slice** shares the thread instead (ADR 0189). `Async.runSlice(10)` lets one resume of an
isolated task run 10 ms, then pauses it at its next poll: the executor runs the tasks that were waiting, and the paused
task goes on later from where it stopped. A request that computes for a second no longer holds its neighbours for that
second, only for a slice at a time:

- With both, `Async.runSlice(10)` and `Async.runBound(2000, RunBound.Count)`, a task computes for up to two seconds,
  ten milliseconds at a time, and is ended past that: Erlang's behaviour with a runaway's end.
- Only isolated tasks are paused; their captures are `Send` and hold no loan, so another task cannot see them half way
  through a change. A task is not paused inside a `Critical`, holding a `Mutex`, under a C callback, or in a function
  that calls C itself; it is paused at the next poll outside them.
- `Async.pauses()` counts the pauses. `Async.runSlice` is `false` without polls and on 32-bit targets; the
  interpreter takes it and pauses nothing.

## Racing and joining two tasks

`Async.race(a, b)` runs two async closures and keeps the first to finish; `Async.all(a, b)` runs both and fails with
the first error. Neither allocates: their children's frames are in the caller's.
The children of a race return a value, which `Raced<T>` holds for the winner: children with nothing to return give a
`bool` (a `Result<void, E>` there is N0226).

```ceesafe
async fn after(ms: u64, v: u32) -> Result<u32, AsyncError> {
    await Timer.sleep(ms)?;
    return Ok(v);
}

async fn fastest() -> Result<u32, AsyncError> {
    let r: Result<Raced<u32>, AsyncError> = await Async.race(
        async () => await after(300, 1),
        async () => await after(5, 2),
    );
    let raced = r?;
    return Ok(raced.winner * 10 + raced.value); // the second child (winner 1) returned 2
}

fn main() {
    match (Async.run(fastest())) {
        Ok(v) => { Console.writeLine(v); }
        Err(_) => { Console.writeLine("failed"); }
    }
}
```

```text
12
```

The loser is cancelled and awaited before `race` returns; if it also returned `Ok`, `raced.other` holds its value.

## Cancellation

A task is cancelled when a sibling fails, when it loses a race, or when the task that owns its scope is cancelled.
Cancelling only sets a flag: the task's next waiting operation (a sleep, a read, a channel receive) returns
`Err(AsyncError.Cancelled)` at once, and the task returns through its own `?`s, destroying its locals as any function
does. Code between two `await`s is never interrupted. A long computation can look with `Async.isCancelled()` or
`Async.checkpoint(error)`.

```ceesafe
async fn work() -> Result<u32, AsyncError> {
    var saw: u32 = 0;
    let outcome = await Async.scope(AsyncError.Cancelled, (s) => {
        s.spawn(async () => {
            await Timer.sleep(5)?;
            return Err(AsyncError.TimedOut); // fails first, so its sibling is cancelled
        });
        s.spawn(async () => {
            match (await Timer.sleep(1000)) {
                Ok() => { saw = 1; }
                Err(AsyncError.Cancelled) => { saw = 2; }
                Err(_) => { saw = 3; }
            }
            return Ok();
        });
    });
    match (outcome) {
        Err(AsyncError.TimedOut) => { return Ok(saw); }
        _ => { return Ok(0); }
    }
}

fn main() {
    match (Async.run(work())) {
        Ok(v) => { Console.writeLine(v); }
        Err(_) => { Console.writeLine("failed"); }
    }
}
```

```text
2
```

`Async.shield(ms, body)` runs cleanup that must finish: inside it the flag is ignored, for at most `ms` milliseconds.

## Deadlines

`Async.timeout(ms, timedOut, body)` runs `body` with a deadline. If the body has not returned after `ms`
milliseconds, it is cancelled and awaited, and the result is `Err(timedOut)`, an error of the body's own type.
`Async.deadline(at, timedOut, body)` is the same with a time on `Timer.now()`'s clock. Neither allocates.

```ceesafe
enum FetchError {
    TimedOut,
    Async(AsyncError),
}

async fn after(ms: u64, v: u32) -> Result<u32, FetchError> {
    match (await Timer.sleep(ms)) {
        Ok() => { return Ok(v); }
        Err(e) => { return Err(FetchError.Async(e)); }
    }
}

async fn fetch() -> Result<u32, FetchError> {
    let quick = await Async.timeout(500, FetchError.TimedOut, async () => await after(5, 1))?;
    match (await Async.timeout(5, FetchError.TimedOut, async () => await after(500, 2))) {
        Ok(v) => { return Ok(quick * 10 + v); }
        Err(FetchError.TimedOut) => { return Ok(quick * 10 + 9); } // the slow one ran out of time
        Err(e) => { return Err(e); }
    }
}

fn main() {
    match (Async.run(fetch())) {
        Ok(v) => { Console.writeLine(v); }
        Err(_) => { Console.writeLine("failed"); }
    }
}
```

```text
19
```

A body that returned `Ok` before it saw the cancellation keeps its value. If the caller itself is cancelled, the
result is the body's own error, never `timedOut`: a timeout reports only its own deadline.

## Waiting for the outside world

The library's waiting operations are async functions, in the hosted profile:

| What | Operations |
|---|---|
| Time | `Timer.sleep(ms)`; `Timer.now()` (not async), a monotonic clock for waits and measurements; `Clock.now()`, the date as a `UnixTime` (seconds and nanoseconds since 1970), which may jump |
| Random bytes | `Random.fill(bytes)` (not async, and cheap enough per message): bytes from the system's cryptographic source, for keys, masks and tokens. `Random.below(n)`: an integer from 0 to `n - 1`, each as likely (no modulo bias) |
| Console | `AsyncConsole.write(text)`, `writeLine(text)`, `writeError(text)`, `writeErrorLine(text)` |
| Files | Whole files: `AsyncFiles.readText(path)`, `readBytes`, `writeText(path, text)`, `writeBytes`, `appendText`, `appendBytes`; paths: `exists`, `pathKind`, `status`, `list`, `remove`, `createDirectory`, `removeDirectory`, `rename`; an open file: `open`, `create`, `read`, `write` (each on a worker thread while the task waits; [ADR 0365](../spec/decisions/0365-async-whole-files.md)) |
| Sockets | `AsyncTcpListener.bind` or `bindWith(address, options)` (not async), `accept`; `AsyncTcpStream.connect` or `connectTo(address)`, `read`, `write`, `writeVectored(parts)` and `writeAllVectored(parts)` (an `IoParts`, up to eight byte parts sent in one call); `writeList(list, skip)` and `writeAllList(list)` (an `IoList`, any number of parts, [ADR 0314](../spec/decisions/0314-vectored-lists.md)); `sendFile(file, offset, length)` and `sendFileAll(file, offset, length)`, a file's bytes sent by the kernel where it can (`sendfile`, `TransmitFile`), the file's position untouched; `AsyncUdpSocket.bind(address, options)`, `sendTo`, `recvFrom`, and `sendMsg`/`recvMsg` with the local address, ECN bits, truncation and segments; `AsyncDns.resolve(host, port)`, a name's addresses, cancellable; the options (`setNoDelay`, `setKeepAlive`, buffers, `setLinger`) and `peerAddress`/`localAddress`, not async |
| Tasks to tasks | `Channel<T>`: `sendAsync`, `recvAsync`, `close` (`send` and `recv` block, for threads); `trySend` and `tryRecv`, which never wait (a full or empty channel answers at once), and `isClosed()`; `AsyncMutex<T>`: `lock`, whose guard may be held across `await` |
| Blocking calls | `Async.blocking(() => …)`: any sync code on a worker thread while the task waits; `Async.blocking(move () => connection.close())` owns what it captures (each `Send`) and may consume it, since the body runs once ([ADR 0379](../spec/decisions/0379-moving-into-async-blocking-and-optional-take.md)) |
| Your own descriptors | `AsyncFd.readable(fd)`, `writable(fd)`: after a read or write on your non-blocking descriptor would block (EAGAIN), the task waits with the executor's other descriptors, then tries again; `AsyncFd.closing(fd)` before you close it. POSIX only (`Unsupported` on Windows) ([ADR 0183](../spec/decisions/0183-async-fd.md)) |
| Signals | `AsyncSignal`: one task waits, any thread or interrupt handler raises |
| Requests to stop | `ProcessSignals.subscribe()` (not async), then `waitAsync()`: Ctrl+C (`SIGINT`) or `SIGTERM` (see below) |

Each returns `Result<T, AsyncError>`, whose cases are `Cancelled`, `TimedOut`, `Io(IoError)` and `Closed` (the other
side of this channel, or this endpoint, was closed, so the operation can never succeed). A socket's address is
a `SocketAddress`, `V4` or `V6`, made from text by `SocketAddresses.parse("[::1]:8080")` or
`SocketAddresses.parseIp("::1", 8080)`, and written back with `a.write(mut w)`. A listener on `SocketAddresses.v6Any(port)`
also accepts IPv4 clients, whose `peerAddress()` is `V4`. Network failures have their own `IoError` kinds,
`ConnectionReset`, `TimedOut`, `HostUnreachable` and the rest, the same on every platform. A blocking call made
directly in async code would stop every task of the thread, so it is a compile error (N0295): read files with
`AsyncFiles`, write to the console with `AsyncConsole`, and put anything else that blocks, a `Mutex` lock, in
`Async.blocking`. A call through `dyn` may do whatever its interface's method allows, everything without a list, so
an interface whose methods async code calls through `dyn` declares their effects once, in the interface:
`@effects() fn name(borrow this) -> StringView;`. Its implementations need no list of their own; each is held to the
interface's, and `ceesafec fix` writes the list when the program's implementations fit it (ADR 0381).

The calls that do not wait (`bind`, `port`, `shutdownWrite`) return `Result<T, IoError>`, as their blocking forms do.
In a function that returns `AsyncError`, `?` works on both kinds: it wraps an `IoError` in `AsyncError.Io`. `main`
itself is never async (N0219): it runs the program's first task with `Async.run`.

```ceesafe
async fn serve() -> Result<u16, AsyncError> {
    let listener = AsyncTcpListener.bind("127.0.0.1", 0)?; // an IoError becomes AsyncError.Io
    let port = listener.port()?;
    await AsyncConsole.writeLine("listening")?;
    return Ok(port);
}

fn main() {
    match (Async.run(serve())) {
        Ok(port) => { Console.writeLine(port > 0); }
        Err(_) => { Console.writeLine("failed"); }
    }
}
```

```text
listening
true
```

### A channel that was closed

A send that fails gives the value back: `await ch.sendAsync(v)` returns `Result<void, SendError<T>>`, and
`SendError<T>` is `Closed(v)` or `Cancelled(v)`. Match on it to keep the value. Where the value does not matter, write
`?`: in a function that returns `AsyncError` it drops the value and returns `AsyncError.Closed` or
`AsyncError.Cancelled`.

```ceesafe
async fn produce(ch: borrow Channel<String>) -> Result<void, AsyncError> {
    await ch.sendAsync(String.from("one")!)?;
    ch.close();
    await ch.sendAsync(String.from("two")!)?; // closed: "two" is dropped, the error is AsyncError.Closed
    return Ok();
}

async fn work() -> Result<void, AsyncError> {
    let ch = Channel<String>.create(4)!;
    match (await produce(borrow ch)) {
        Err(AsyncError.Closed) => { await AsyncConsole.writeLine("the channel is closed")?; }
        _ => {}
    }
    match (await ch.sendAsync(String.from("three")!)) {
        Err(SendError.Closed(text)) => { await AsyncConsole.writeLine(text.view())?; } // the value came back
        _ => {}
    }
    return Ok();
}

fn main() {
    Async.run(work())!;
}
```

```text
the channel is closed
three
```

`?` finds this conversion on the error's own type: `SendError<T>.reason()` is marked `@into`, and a type of yours may
have one such method too, `@into fn name(this) -> F` (see [Errors](errors.md#-pass-the-error-on)). `trySend` and the
blocking `send` return the value alone (`Result<void, T>`), with no reason, so `?` does not convert them: a full
channel is an answer to read, not a failure, and `ch.isClosed()` tells the two apart.

A program that matched every case of `AsyncError` without a `_` arm needs one more arm since `Closed` was added:
`AsyncError.Closed => …`.

A static file goes to a socket with `await stream.sendFileAll(borrow file, offset, length)`: the kernel copies it from
the page cache (`sendfile`, or `TransmitFile` on Windows), and where it cannot, lib/std reads 64 KiB at a time on a
worker thread and writes them, with the same result. The offset is explicit and the file's position stays where it was,
so one open file can be sent on many connections at once. If the file is shorter than `offset + length`, the result
is `Io(InvalidInput)`. `sendFile` is one step and returns how many bytes went.

## Values a task carries: task-locals

Some values belong to what a task is doing rather than to any one function: the request a server is answering, the
user who sent it, the transaction it runs in. A `TaskLocal<T>` lets code read such a value without every function
between passing it on ([ADR 0366](../spec/decisions/0366-task-local-values.md)). The key is a static; `scope` binds a
value for a body, and `get` (or `with`, for a value that is not `Copy`) reads it anywhere below:

```ceesafe
static REQUEST: TaskLocal<u64> = TaskLocal<u64>.create();

async fn log(text: StringView) -> Result<void, AsyncError> {
    let id = REQUEST.get() ?? 0; // null where no request is bound
    let line = String.format($"request {id}: {text}")!;
    return await AsyncConsole.writeLine(line.view());
}

async fn handle(id: u64) -> Result<void, AsyncError> => await REQUEST.scope(id, async () => await log("started"));

async fn serve() -> Result<void, AsyncError> {
    await Async.scope(AsyncError.Cancelled, (s) => {
        s.spawn(async () => await handle(1));
        s.spawn(async () => await handle(2)); // each task sees its own request
    })?;
    return Ok();
}

fn main() {
    match (Async.run(serve())) {
        Ok() => {}
        Err(_) => { Console.writeLine("failed"); }
    }
}
```

- `with` lends the value to a closure, `REQUEST.with((r) => …)`, and is its result, or null when nothing is bound. The
  closure cannot keep the borrow: returning it or storing it is a compile error.
- The children a body starts (in a scope, a race, a timeout) and its `Async.blocking` closures see its values; a task
  set's children see what the task that began the set saw; a thread sees none.
- The value is dropped when `scope` returns, also when its body was cancelled, and the outer value, if any, is back.
- The value's type must be `Share`, since children on other workers read it: an `Arc<Mutex<…>>`, not a `Cell`.
- A block body that ends in `return Ok();` names its result type: `REQUEST.scope<Result<void, AsyncError>>(id, async
  () => { …; return Ok(); })`.

## Stopping at Ctrl+C

By default Ctrl+C (`SIGINT`) and `SIGTERM` end a process at once: nothing is dropped, and a connection in the
middle of its answer is cut. `ProcessSignals.subscribe()` changes that for as long as its value lives: a request
to stop is kept for the program, and `await signals.waitAsync()` returns it as `ProcessSignal.Interrupt` or
`ProcessSignal.Terminate`. `SIGHUP` comes too, as `ProcessSignal.Hangup`: a daemon takes it as a request to read its
configuration again, and keeps serving. `SIGUSR1` and `SIGUSR2` come as `ProcessSignal.User1` and `User2`, whose
meaning the program chooses (reopening its log files, say, or a lame-duck mode). A server races its accepting loop against that wait. When the request comes, the race
cancels the loop, whose `accept` returns `Cancelled`, and waits for the connections in flight, which finish
behind their shields.

<!-- ceesafe: check -->
```ceesafe
enum ServeError {
    NoMemory,
    @from Io(IoError),
    @from Async(AsyncError),
}

async fn answer(stream: borrow AsyncTcpStream) -> Result<void, ServeError> {
    await stream.write("hello\n".bytes())?;
    stream.shutdownWrite()?;
    return Ok();
}

/// One connection: the shield lets its answer finish, for at most five seconds, while the server stops.
async fn connection(stream: AsyncTcpStream) -> Result<void, ServeError> {
    return await Async.shield(5000, async () => await answer(borrow stream));
}

async fn acceptLoop(listener: borrow AsyncTcpListener, set: borrow TaskSet<ServeError>) -> Result<void, ServeError> {
    loop {
        let stream = await listener.accept()?; // Cancelled when the server is told to stop
        await set.spawn(async move () => await connection(stream))?;
    }
}

async fn serve(listener: borrow AsyncTcpListener) -> Result<bool, ServeError> {
    await Async.tasks(64, ServeError.NoMemory, async (set) => await acceptLoop(listener, set))?;
    return Ok(false);
}

async fn stopAsked(signals: borrow ProcessSignals) -> Result<bool, ServeError> {
    let asked = await signals.waitAsync()?;
    return Ok(asked is ProcessSignal.Interrupt);
}

async fn serveUntilStopped(listener: borrow AsyncTcpListener, signals: borrow ProcessSignals) -> Result<void, ServeError> {
    await Async.race(async () => await serve(listener), async () => await stopAsked(signals))?;
    return Ok();
}

fn main() {
    let listener = AsyncTcpListener.bind("127.0.0.1", 8080)!;
    let signals = ProcessSignals.subscribe()!;
    match (Async.run(serveUntilStopped(borrow listener, borrow signals))) {
        Ok() => { Console.writeLine("stopped"); }
        Err(_) => { Process.exit(1); }
    }
}
```

- There is one subscription for the process at a time (`Err(IoError.AlreadyExists)` for a second); tasks and
  threads share it by reference. `signals.poll()` asks without waiting, and `signals.wait()` blocks a thread
  ([Threads](threads.md)).
- Dropping the subscription brings the default back. A program that wants a second Ctrl+C to end it at once drops
  it when it begins to stop; while the value lives, further requests only queue.
- No code of yours runs inside a signal handler: the runtime's handler only records the signal, and the program
  sees it at its next `poll` or wait.
- An async listener needs no way to be closed early: cancelling the task that awaits `accept` is that way.

## How it runs

Each async fn has a **frame** holding its locals and what it is waiting for. Its size is known at compile time
(`ceesafec build --explain-frames` prints it), and it never moves, which is why a borrow of a local may be held
across an `await`. An awaited call's frame is inside its caller's, so `await` itself allocates nothing; children of a
scope get theirs from the scope's allocator.

The executor waits with kqueue on macOS and the BSDs, epoll on Linux (io_uring when asked for), and the console and
file APIs on Windows. `Async.run` uses one thread; `Async.runWorkers(n, task)` and `s.spawnSend(…)` spread a scope's
children over `n` threads ([Threads](threads.md#async-tasks-on-several-threads)). In the interpreter tasks run in a
fixed order with a virtual clock, so the examples above print the same every time, and quickly; there `Clock.now()`
is 2000-01-01T00:00:00Z plus that clock, and `Random.fill` gives the same bytes every run, which are not secret.

Async code also runs in CosmoOS user programs (with async sockets where the kernel has `SYS_poll`, ADR 0353) and in kernel code, over an executor the kernel
provides ([Kernel code](kernel.md#async-tasks-in-kernel-code)). The debugger lists a program's tasks and where each
waits ([Debugging](debugging.md)). The rules in full are the specification's §40
([type-system.md](../spec/type-system.md)) and ADRs 0031 to 0040.

## Next

[Unsafe code and C](unsafe-and-c.md).
