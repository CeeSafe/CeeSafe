# lib/core

- [struct PhysAddr](#struct-physaddr)
- [struct VirtAddr](#struct-virtaddr)
- [struct Layout](#struct-layout)
- [interface Allocator](#interface-allocator)
- [struct TypeId](#struct-typeid)
- [interface Any](#interface-any)
- [struct Downcast](#struct-downcast)
- [enum AsyncError](#enum-asyncerror)
- [struct Timer](#struct-timer)
- [struct AsyncControl](#struct-asynccontrol)
- [struct AsyncLeaf](#struct-asyncleaf)
- [struct Raced](#struct-raced)
- [struct TaskSet](#struct-taskset)
- [struct AsyncTasks](#struct-asynctasks)
- [struct AsyncTasksIn](#struct-asynctasksin)
- [struct AsyncSignal](#struct-asyncsignal)
- [enum LoadOrdering](#enum-loadordering)
- [enum StoreOrdering](#enum-storeordering)
- [enum Ordering](#enum-ordering)
- [struct AtomicU64](#struct-atomicu64)
- [struct AtomicU32](#struct-atomicu32)
- [struct AtomicU8](#struct-atomicu8)
- [struct AtomicUSize](#struct-atomicusize)
- [struct AtomicBool](#struct-atomicbool)
- [struct ByteOrder](#struct-byteorder)
- [struct VectorBytes](#struct-vectorbytes)
- [struct ByteStringView](#struct-bytestringview)
- [struct ByteString](#struct-bytestring)
- [struct Utf8Chunk](#struct-utf8chunk)
- [struct Utf8Chunks](#struct-utf8chunks)
- [enum Weekday](#enum-weekday)
- [struct Date](#struct-date)
- [struct TimeOfDay](#struct-timeofday)
- [struct DateTime](#struct-datetime)
- [struct OffsetDateTime](#struct-offsetdatetime)
- [enum DateFormatError](#enum-dateformaterror)
- [struct RawCell](#struct-rawcell)
- [struct Cell](#struct-cell)
- [struct RefCell](#struct-refcell)
- [struct RefCellTaking](#struct-refcelltaking)
- [struct CellRef](#struct-cellref)
- [struct CellRefMut](#struct-cellrefmut)
- [struct OnceCell](#struct-oncecell)
- [struct Chain](#struct-chain)
- [interface Number](#interface-number)
- [struct Indexed](#struct-indexed)
- [struct Paired](#struct-paired)
- [struct Mapped](#struct-mapped)
- [struct Filtered](#struct-filtered)
- [struct Taken](#struct-taken)
- [struct Skipped](#struct-skipped)
- [struct TakenWhile](#struct-takenwhile)
- [struct SkippedWhile](#struct-skippedwhile)
- [struct Enumerated](#struct-enumerated)
- [struct Zipped](#struct-zipped)
- [struct SliceItems](#struct-sliceitems)
- [struct SliceValues](#struct-slicevalues)
- [struct SliceIteration](#struct-sliceiteration)
- [struct SliceValueIteration](#struct-slicevalueiteration)
- [struct CStr](#struct-cstr)
- [interface TextSink](#interface-textsink)
- [interface Display](#interface-display)
- [struct FormatSpec](#struct-formatspec)
- [struct Show](#struct-show)
- [interface FormatTarget](#interface-formattarget)
- [struct FormatRun](#struct-formatrun)
- [struct WriterTarget](#struct-writertarget)
- [struct SinkRun](#struct-sinkrun)
- [struct Interpolation](#struct-interpolation)
- [struct TextOut](#struct-textout)
- [interface DerivedEqual](#interface-derivedequal)
- [struct DerivedEqualElements](#struct-derivedequalelements)
- [struct TextWriter](#struct-textwriter)
- [enum TextAlign](#enum-textalign)
- [struct Formatted](#struct-formatted)
- [interface AppendFormatted](#interface-appendformatted)
- [interface AppendDecimal](#interface-appenddecimal)
- [interface AppendText](#interface-appendtext)
- [interface Reader](#interface-reader)
- [interface Writer](#interface-writer)
- [struct SliceReader](#struct-slicereader)
- [struct Streams](#struct-streams)
- [enum PanicKind](#enum-panickind)
- [struct TaskCrash](#struct-taskcrash)
- [struct Critical](#struct-critical)
- [enum RunBound](#enum-runbound)
- [struct AsyncBound](#struct-asyncbound)
- [interface Iterator](#interface-iterator)
- [struct Location](#struct-location)
- [struct Volatile](#struct-volatile)
- [struct MmioPtr](#struct-mmioptr)
- [struct NumberParsing](#struct-numberparsing)
- [interface FloatClass](#interface-floatclass)
- [struct OsStringView](#struct-osstringview)
- [struct OsString](#struct-osstring)
- [struct ResultMethods](#struct-resultmethods)
- [struct ResultMapping](#struct-resultmapping)
- [struct ResultErrorMapping](#struct-resulterrormapping)
- [struct OptionalResults](#struct-optionalresults)
- [struct SliceHalves](#struct-slicehalves)
- [struct SliceHalvesMut](#struct-slicehalvesmut)
- [struct SliceSplitting](#struct-slicesplitting)
- [struct SliceAccess](#struct-sliceaccess)
- [struct SliceAlgorithms](#struct-slicealgorithms)
- [struct SliceCopying](#struct-slicecopying)
- [struct VectorDrain](#struct-vectordrain)
- [struct VectorDrainFailing](#struct-vectordrainfailing)
- [struct VectorDrainSecret](#struct-vectordrainsecret)
- [struct VectorEditing](#struct-vectorediting)
- [struct VectorCopying](#struct-vectorcopying)
- [struct VectorParts](#struct-vectorparts)
- [struct VectorRaw](#struct-vectorraw)
- [struct VectorForeign](#struct-vectorforeign)
- [struct TextHalves](#struct-texthalves)
- [struct ByteHalves](#struct-bytehalves)
- [struct TextSplit](#struct-textsplit)
- [struct ByteSplit](#struct-bytesplit)
- [struct TextSearch](#struct-textsearch)
- [struct ByteSearch](#struct-bytesearch)
- [struct StringCopying](#struct-stringcopying)
- [interface ShortenText](#interface-shortentext)
- [struct StringBytes](#struct-stringbytes)
- [interface TextView](#interface-textview)
- [interface TextBuffer](#interface-textbuffer)
- [struct TextPair](#struct-textpair)
- [struct TextPieces](#struct-textpieces)
- [struct TextChar](#struct-textchar)
- [struct TextChars](#struct-textchars)
- [struct Unicode](#struct-unicode)

## struct PhysAddr

```ceesafe
public struct PhysAddr
```

A physical address.

### PhysAddr.of

```ceesafe
@neverPanics
public fn of(bits: u64) -> PhysAddr
```

The address whose value is `bits`.

### PhysAddr.bits

```ceesafe
@neverPanics
public fn bits(this) -> u64
```

The address's value.

### PhysAddr.offset

```ceesafe
public fn offset(this, n: u64) -> PhysAddr
```

The address `n` bytes further on; panics if that overflows a `u64`.

## struct VirtAddr

```ceesafe
public struct VirtAddr
```

A virtual address.

### VirtAddr.of

```ceesafe
@neverPanics
public fn of(bits: u64) -> VirtAddr
```

The address whose value is `bits`.

### VirtAddr.bits

```ceesafe
@neverPanics
public fn bits(this) -> u64
```

The address's value.

### VirtAddr.offset

```ceesafe
public fn offset(this, n: u64) -> VirtAddr
```

The address `n` bytes further on; panics if that overflows a `u64`.

## struct Layout

```ceesafe
public struct Layout
```

The size in bytes and the alignment (a power of two) of a block of memory.

## interface Allocator

```ceesafe
public interface Allocator {
    fn allocate(borrow this, layout: Layout) -> Result<*mut u8, AllocError>;
    unsafe fn deallocate(borrow this, p: *mut u8, layout: Layout);
}
```

An allocator a `Box<T, A>` can use: a struct without fields that implements this (type-system.md §30.2).

## struct TypeId

```ceesafe
@derive(Equal)
public struct TypeId
```

A type's identity, for as long as the program runs: `typeId<T>()`. Two ids are equal iff they are one type's. It is
derived from the type's name, so a program built twice has the same ids, and it is no address. It can be compared,
hashed (`HashMap<TypeId, V>`; lib/std's `HashKey`) and copied; a program cannot make one any other way.

### TypeId.bits

```ceesafe
@neverPanics
public fn bits(this) -> u64
```

The id as a number: the same for a type in every build of the program, and different for each of its types.
For logs and hashing; `==` is the comparison.

## interface Any

```ceesafe
public interface Any {
    @neverPanics
    @effects()
    fn typeId(borrow this) -> TypeId;
}
```

A value of a type that holds no loans, whose type is asked at run time (§43.3). Every such type implements it, by
lib/core's `impl<T> Any for T`, which the compiler makes for each type asked for it; an `impl Any` in a program is
N0411.
`Box<dyn Any>`, `borrow dyn Any` and `Box<dyn Any + Send + Share>` hold a value of any such type, and `Downcast`
gets it back, checked.

## struct Downcast

```ceesafe
public struct Downcast
```

The checked conversions of a `dyn Any` back to its type (§43.3): each compares the value's type id with `T`'s, and
gives the value as a `T` only when they are equal.

### Downcast.is

```ceesafe
@neverPanics
public fn is<T: Any>(value: borrow dyn Any) -> bool
```

Whether `value` is a `T`.

### Downcast.to

```ceesafe
@neverPanics
public fn to<T: Any>(value: borrow dyn Any) -> borrow T?
```

`value` as a `T`, lent for as long as `value` is; null when it is of another type.
Safety: a `dyn Any`'s type id is its value's type's (lib/core's impl, which no program replaces), and no two types
share an id, so when it is `T`'s the value at its address is a `T`, lent for as long as `value`.

### Downcast.toMut

```ceesafe
@neverPanics
public fn toMut<T: Any>(value: borrow mut dyn Any) -> borrow mut T?
```

`value` as a `borrow mut T`; null when it is of another type.
Safety: as `to`; the loan is `value`'s, which is exclusive.

### Downcast.box

```ceesafe
@neverPanics
public fn box<T: Any>(value: Box<dyn Any>) -> Result<Box<T>, Box<dyn Any>>
```

The box as a `Box<T>`, or `Err` with the box itself, unchanged, when its value is of another type.
Safety: as `to`. The box was made as a `Box<T>` (§37.2: a coercion to `Box<dyn Any>` moves the box, and its
allocator is `SystemHeap`'s), so its address is one `Box.fromRaw` may take back as a `Box<T>`, once.

### Downcast.boxSend

```ceesafe
@neverPanics
public fn boxSend<T: Any + Send>(value: Box<dyn Any + Send>) -> Result<Box<T>, Box<dyn Any + Send>>
```

`box` for a `Box<dyn Any + Send>`, which an `Err` gives back as it was.
Safety: as `box`.

### Downcast.boxShared

```ceesafe
@neverPanics
public fn boxShared<T: Any + Send + Share>(
    value: Box<dyn Any + Send + Share>,
) -> Result<Box<T>, Box<dyn Any + Send + Share>>
```

`box` for a `Box<dyn Any + Send + Share>`, which an `Err` gives back as it was.
Safety: as `box`.

## enum AsyncError

```ceesafe
public enum AsyncError {
    Cancelled,
    TimedOut,
    @from Io(IoError),
    Closed,
}
```

Why an async operation failed (type-system.md §40.4, §40.7). `Io` is `@from` (ADR 0111): in a function that
returns `Result<_, AsyncError>`, `?` on a `Result<_, IoError>` (a socket's `bind`, `port`, `shutdownWrite`)
returns `Err(AsyncError.Io(e))`. `Closed` (ADR 0128): the other side of this channel, or this endpoint, was closed,
so the operation can never succeed; it is what `?` makes of a send to a closed channel (`SendError.reason`).

## struct Timer

```ceesafe
public struct Timer
```

Time for tasks: the monotonic clock in milliseconds.

### Timer.now

```ceesafe
@neverPanics
public fn now() -> u64
```

Milliseconds on the monotonic clock, from an arbitrary start; the time the device was suspended counts
(ADR 0417), so an idle limit or a timeout across a phone's sleep is the time that passed.
Safety: ceesafe_async_now only reads the clock.

### Timer.sleep

```ceesafe
@neverPanics
public async fn sleep(ms: u64) -> Result<void, AsyncError>
```

Waits at least `ms` milliseconds without blocking the thread: other tasks run meanwhile. It is never early on
the monotonic clock (`Clock.monotonicNanos`), and may be up to a millisecond late besides the wake's own delay.
Safety: ceesafe_async_deadline only reads the clock; ceesafe_async_wait_until only records the deadline.
A cancelled task's sleep returns `Err(AsyncError.Cancelled)` at once (type-system.md §40.7).

## struct AsyncControl

```ceesafe
public struct AsyncControl<E>
```

What `Async.isCancelled()` and `Async.checkpoint(cancelled)` call (type-system.md §40.4).

### AsyncControl.isCancelled

```ceesafe
@neverPanics
public fn isCancelled() -> bool
```

Whether the current task is cancelled and not shielded.
Safety: ceesafe_async_status only reads the executor's state.

### AsyncControl.enterShield

```ceesafe
@neverPanics
public fn enterShield(ms: u64)
```

`Async.shield`'s start (type-system.md §40.7).
Safety: it only counts the current task's shields.

### AsyncControl.leaveShield

```ceesafe
@neverPanics
public fn leaveShield()
```

`Async.shield`'s end.
Safety: it only counts the current task's shields, after enterShield.

### AsyncControl.checkpoint

```ceesafe
@neverPanics
public fn checkpoint(cancelled: E) -> Result<void, E>
```

`Err(cancelled)` if the current task is cancelled and not shielded, else `Ok`.

## struct AsyncLeaf

```ceesafe
public struct AsyncLeaf
```

The library's own steps for its waiting operations: not for programs (type-system.md §40.4).

### AsyncLeaf.status

```ceesafe
@neverPanics
public fn status() -> Result<void, AsyncError>
```

Err(Cancelled) if the current task is cancelled, Err(TimedOut) if its shield's time is up (type-system.md §40.7).
Safety: ceesafe_async_status only reads the executor's state.

## struct Raced

```ceesafe
public struct Raced<T> {
    public winner: u32;
    public value: T;
    public other: T?;
}
```

`Async.race`'s result (type-system.md §40.4): the child that returned `Ok` first (0 or 1), its value, and the
other's value if it also returned `Ok` before it saw its cancellation.

## struct TaskSet

```ceesafe
@noncopy // the one handle of its record
public struct TaskSet<E: Copy>
```

The set `Async.tasks`' body is given (ADR 0053 §3.1). The body, and the functions it passes the set to, start
children with `await set.spawn(async move () => …)`, which waits while the set's limit of children run, and
`set.trySpawn(async move () => …)`, which is false instead. `await set.spawnIsolated(crashed, async move () => …)`
and `set.trySpawnIsolated(crashed, …)` start a child that ends alone if it traps (ADR 0175);
`set.spawnIsolatedBound(ms, crashed, …)` and `set.trySpawnIsolatedBound(ms, crashed, …)` one whose tasks may run
`ms` milliseconds without waiting (ADR 0186). A child owns what it captures: no loans, so it cannot
capture the set (N0349). The calls are the checker's (src/check/async.cee): these are the steps it joins.

### TaskSet.crashes

```ceesafe
@neverPanics
public fn crashes(borrow this) -> u64
```

How many of the set's isolated children have trapped (ADR 0175).
Safety: as room.

### TaskSet.missedCrashes

```ceesafe
@neverPanics
public fn missedCrashes(borrow this) -> u64
```

How many of those were not put in the watcher's channel, which was full or closed (`Isolation.watch`).
Safety: as room.

### TaskSet.cancel

```ceesafe
@neverPanics
public fn cancel(borrow this, task: u64) -> bool
```

Cancels the set's isolated child `task` (what `spawnIsolated` or `trySpawnIsolated` returned) and the tasks it
started, as the set's own cancellation would cancel them, but alone (ADR 0319): each sees `Cancelled` at its
current or next wait, after any `Async.shield` it is in. True if the child was running; false if it had ended
or trapped, if `task` is 0 (a child that could not be isolated), or if it is not this set's. The child's result
is its own, given to the set as any child's is; it cancels no sibling. Called by the set's owner, whose thread
the isolated children run on.
Safety: as room; the runtime only marks and wakes tasks of this set.

## struct AsyncTasks

```ceesafe
public struct AsyncTasks<E: Copy + Send>
```

`await Async.tasks(limit, oom, async (set) => …)` (ADR 0053): `Async.tasksIn` with the system heap.

### AsyncTasks.run

```ceesafe
@effectsOf(body)
@neverPanics
public async fn run(
    limit: u32,
    oom: E,
    body: borrow mut fn(borrow TaskSet<E>) -> Result<void, E>,
) -> Result<void, E>
```

## struct AsyncTasksIn

```ceesafe
public struct AsyncTasksIn<E: Copy + Send, A>
```

`await Async.tasksIn(alloc, limit, oom, async (set) => …)` (ADR 0053): the body runs in the awaiting task, as the
set's owner, with the set; then every child it started is waited for. The children's tasks and frames come from
`alloc`'s allocator type. The result is the body's error, else the first child's, else `oom` if a child's frame
could not be allocated, else Ok. The body's error cancels the children; a child's error cancels no sibling.

### AsyncTasksIn.run

```ceesafe
@effectsOf(body)
@neverPanics
public async fn run(
    alloc: A,
    limit: u32,
    oom: E,
    body: borrow mut fn(borrow TaskSet<E>) -> Result<void, E>,
) -> Result<void, E>
```

Safety: the record is this frame's, which outlives every child: the set waits for them before it returns.

## struct AsyncSignal

```ceesafe
@noncopy // one signal, shared: a copy would never be raised
public struct AsyncSignal
```

A one-shot wake-up from anywhere, to a task (ADR 0039): `await signal.wait()` parks the task until `signal.raise()`.
`raise` has no effects, so an interrupt handler (`@context(irq)`) or another thread may call it, the way a driver
tells the task waiting for its device. A raise before the wait is kept: the wait then returns at once. One task
waits on a signal at a time.

### AsyncSignal.create

```ceesafe
@neverPanics
public fn create() -> AsyncSignal
```

A signal not raised.

### AsyncSignal.constant

```ceesafe
@constant
@neverPanics
public fn constant() -> AsyncSignal
```

The same as create, in a static's initialiser (type-system.md §39.4): `static READY: AsyncSignal =
AsyncSignal.constant();`, which an interrupt handler can raise.

### AsyncSignal.raise

```ceesafe
@effects()
@neverPanics
public fn raise(borrow this)
```

Raises the signal: the task waiting on it, if any, runs again.
Safety: the runtime changes the record atomically, and only wakes the task it names.

### AsyncSignal.wait

```ceesafe
@neverPanics
public async fn wait(borrow this) -> Result<void, AsyncError>
```

Waits until the signal is raised, then lowers it. A cancelled task returns `Err(AsyncError.Cancelled)` and no
longer waits (type-system.md §40.7).
Safety: the record names this task only while it waits here; ceesafe_async_signal_forget takes it out.

## enum LoadOrdering

```ceesafe
public enum LoadOrdering {
    Relaxed,
    Acquire,
    SequentiallyConsistent,
}
```

The ordering of an atomic load (ADR 0021): C11's memory_order_relaxed, _acquire and _seq_cst.

## enum StoreOrdering

```ceesafe
public enum StoreOrdering {
    Relaxed,
    Release,
    SequentiallyConsistent,
}
```

The ordering of an atomic store: C11's memory_order_relaxed, _release and _seq_cst.

## enum Ordering

```ceesafe
public enum Ordering {
    Relaxed,
    Acquire,
    Release,
    AcquireRelease,
    SequentiallyConsistent,
}
```

The ordering of an atomic read-modify-write (swap, compare-exchange, add, subtract): C11's memory_order_relaxed,
_acquire, _release, _acq_rel and _seq_cst. A compare-exchange that fails orders as a load: AcquireRelease as
Acquire, Release as Relaxed, the others as themselves.

## struct AtomicU64

```ceesafe
@threadSafe
@noncopy
public struct AtomicU64
```

A u64 that threads may read and change at once: every operation is atomic and sequentially consistent.

### AtomicU64.create

```ceesafe
@neverPanics
public fn create(value: u64) -> AtomicU64
```

A new atomic holding `value`.

### AtomicU64.constant

```ceesafe
@constant
@neverPanics
public fn constant(value: u64) -> AtomicU64
```

The same as create, in a static's initialiser (type-system.md §39.4): `static N: AtomicU64 = AtomicU64.constant(0);`.

### AtomicU64.load

```ceesafe
@neverPanics
public fn load(borrow this) -> u64
```

Safety: the runtime accesses `value` only atomically, and safe code reaches it only through these methods.

### AtomicU64.store

```ceesafe
@neverPanics
public fn store(borrow this, value: u64)
```

Safety: as load.

### AtomicU64.swap

```ceesafe
@neverPanics
public fn swap(borrow this, value: u64) -> u64
```

Safety: as load.

### AtomicU64.compareExchange

```ceesafe
@neverPanics
public fn compareExchange(borrow this, expected: u64, desired: u64) -> Result<u64, u64>
```

Ok(the old value) if it was `expected` and is now `desired`; else Err(the value it has).
Safety: as load.

### AtomicU64.fetchAdd

```ceesafe
@neverPanics
public fn fetchAdd(borrow this, value: u64) -> u64
```

Adds, wrapping; returns the old value.
Safety: as load.

### AtomicU64.fetchSub

```ceesafe
@neverPanics
public fn fetchSub(borrow this, value: u64) -> u64
```

Subtracts, wrapping; returns the old value.
Safety: as load.

### AtomicU64.fetchOr

```ceesafe
@neverPanics
public fn fetchOr(borrow this, value: u64) -> u64
```

Sets the bits of `value`; the value before (ADR 0041).
Safety: as load.

### AtomicU64.fetchAnd

```ceesafe
@neverPanics
public fn fetchAnd(borrow this, value: u64) -> u64
```

Keeps only the bits of `value`; the value before (ADR 0041).
Safety: as load.

### AtomicU64.loadWith

```ceesafe
@neverPanics
public fn loadWith(borrow this, order: LoadOrdering) -> u64
```

load, with an ordering (ADR 0021).
Safety: as load.

### AtomicU64.storeWith

```ceesafe
@neverPanics
public fn storeWith(borrow this, value: u64, order: StoreOrdering)
```

store, with an ordering.
Safety: as load.

### AtomicU64.swapWith

```ceesafe
@neverPanics
public fn swapWith(borrow this, value: u64, order: Ordering) -> u64
```

swap, with an ordering.
Safety: as load.

### AtomicU64.compareExchangeWith

```ceesafe
@neverPanics
public fn compareExchangeWith(borrow this, expected: u64, desired: u64, order: Ordering) -> Result<u64, u64>
```

compareExchange, with an ordering; a failure orders as Ordering says.
Safety: as load.

### AtomicU64.fetchAddWith

```ceesafe
@neverPanics
public fn fetchAddWith(borrow this, value: u64, order: Ordering) -> u64
```

fetchAdd, with an ordering.
Safety: as load.

### AtomicU64.fetchSubWith

```ceesafe
@neverPanics
public fn fetchSubWith(borrow this, value: u64, order: Ordering) -> u64
```

fetchSub, with an ordering.
Safety: as load.

### AtomicU64.fetchOrWith

```ceesafe
@neverPanics
public fn fetchOrWith(borrow this, value: u64, order: Ordering) -> u64
```

fetchOr, with an ordering.
Safety: as load.

### AtomicU64.fetchAndWith

```ceesafe
@neverPanics
public fn fetchAndWith(borrow this, value: u64, order: Ordering) -> u64
```

fetchAnd, with an ordering.
Safety: as load.

## struct AtomicU32

```ceesafe
@threadSafe
@noncopy
public struct AtomicU32
```

A u32 that threads may read and change at once, as AtomicU64.

### AtomicU32.create

```ceesafe
@neverPanics
public fn create(value: u32) -> AtomicU32
```

A new atomic holding `value`.

### AtomicU32.constant

```ceesafe
@constant
@neverPanics
public fn constant(value: u32) -> AtomicU32
```

The same as create, in a static's initialiser (type-system.md §39.4): `static N: AtomicU32 = AtomicU32.constant(0);`.

### AtomicU32.load

```ceesafe
@neverPanics
public fn load(borrow this) -> u32
```

Safety: as AtomicU64.load.

### AtomicU32.store

```ceesafe
@neverPanics
public fn store(borrow this, value: u32)
```

Safety: as AtomicU64.load.

### AtomicU32.swap

```ceesafe
@neverPanics
public fn swap(borrow this, value: u32) -> u32
```

Safety: as AtomicU64.load.

### AtomicU32.compareExchange

```ceesafe
@neverPanics
public fn compareExchange(borrow this, expected: u32, desired: u32) -> Result<u32, u32>
```

Safety: as AtomicU64.load.

### AtomicU32.fetchAdd

```ceesafe
@neverPanics
public fn fetchAdd(borrow this, value: u32) -> u32
```

Safety: as AtomicU64.load.

### AtomicU32.fetchSub

```ceesafe
@neverPanics
public fn fetchSub(borrow this, value: u32) -> u32
```

Safety: as AtomicU64.load.

### AtomicU32.fetchOr

```ceesafe
@neverPanics
public fn fetchOr(borrow this, value: u32) -> u32
```

Sets the bits of `value`; the value before (ADR 0041).
Safety: as load.

### AtomicU32.fetchAnd

```ceesafe
@neverPanics
public fn fetchAnd(borrow this, value: u32) -> u32
```

Keeps only the bits of `value`; the value before (ADR 0041).
Safety: as load.

### AtomicU32.loadWith

```ceesafe
@neverPanics
public fn loadWith(borrow this, order: LoadOrdering) -> u32
```

load, with an ordering (ADR 0021).
Safety: as load.

### AtomicU32.storeWith

```ceesafe
@neverPanics
public fn storeWith(borrow this, value: u32, order: StoreOrdering)
```

store, with an ordering.
Safety: as load.

### AtomicU32.swapWith

```ceesafe
@neverPanics
public fn swapWith(borrow this, value: u32, order: Ordering) -> u32
```

swap, with an ordering.
Safety: as load.

### AtomicU32.compareExchangeWith

```ceesafe
@neverPanics
public fn compareExchangeWith(borrow this, expected: u32, desired: u32, order: Ordering) -> Result<u32, u32>
```

compareExchange, with an ordering; a failure orders as Ordering says.
Safety: as load.

### AtomicU32.fetchAddWith

```ceesafe
@neverPanics
public fn fetchAddWith(borrow this, value: u32, order: Ordering) -> u32
```

fetchAdd, with an ordering.
Safety: as load.

### AtomicU32.fetchSubWith

```ceesafe
@neverPanics
public fn fetchSubWith(borrow this, value: u32, order: Ordering) -> u32
```

fetchSub, with an ordering.
Safety: as load.

### AtomicU32.fetchOrWith

```ceesafe
@neverPanics
public fn fetchOrWith(borrow this, value: u32, order: Ordering) -> u32
```

fetchOr, with an ordering.
Safety: as load.

### AtomicU32.fetchAndWith

```ceesafe
@neverPanics
public fn fetchAndWith(borrow this, value: u32, order: Ordering) -> u32
```

fetchAnd, with an ordering.
Safety: as load.

## struct AtomicU8

```ceesafe
@threadSafe
@noncopy
public struct AtomicU8
```

A u8 that threads may read and change at once, as AtomicU32: for a byte member that C reads and writes atomically
(ADR 0080 §3.5), such as a process's flag.

### AtomicU8.create

```ceesafe
@neverPanics
public fn create(value: u8) -> AtomicU8
```

A new atomic holding `value`.

### AtomicU8.constant

```ceesafe
@constant
@neverPanics
public fn constant(value: u8) -> AtomicU8
```

The same as create, in a static's initialiser (type-system.md §39.4).

### AtomicU8.load

```ceesafe
@neverPanics
public fn load(borrow this) -> u8
```

Safety: as AtomicU64.load.

### AtomicU8.store

```ceesafe
@neverPanics
public fn store(borrow this, value: u8)
```

Safety: as AtomicU64.load.

### AtomicU8.swap

```ceesafe
@neverPanics
public fn swap(borrow this, value: u8) -> u8
```

Safety: as AtomicU64.load.

### AtomicU8.compareExchange

```ceesafe
@neverPanics
public fn compareExchange(borrow this, expected: u8, desired: u8) -> Result<u8, u8>
```

Safety: as AtomicU64.load.

### AtomicU8.loadWith

```ceesafe
@neverPanics
public fn loadWith(borrow this, order: LoadOrdering) -> u8
```

load, with an ordering (ADR 0021).
Safety: as load.

### AtomicU8.storeWith

```ceesafe
@neverPanics
public fn storeWith(borrow this, value: u8, order: StoreOrdering)
```

store, with an ordering.
Safety: as load.

## struct AtomicUSize

```ceesafe
@threadSafe
@noncopy
public struct AtomicUSize
```

A usize that threads may read and change at once, as AtomicU64 (usize is 64 bits on every target, §29.3).

### AtomicUSize.create

```ceesafe
@neverPanics
public fn create(value: usize) -> AtomicUSize
```

A new atomic holding `value`.

### AtomicUSize.constant

```ceesafe
@constant
@neverPanics
public fn constant(value: usize) -> AtomicUSize
```

The same as create, in a static's initialiser (type-system.md §39.4).

### AtomicUSize.load

```ceesafe
@neverPanics
public fn load(borrow this) -> usize
```

The value, sequentially consistent.

### AtomicUSize.store

```ceesafe
@neverPanics
public fn store(borrow this, value: usize)
```

Stores `value`, sequentially consistent.

### AtomicUSize.swap

```ceesafe
@neverPanics
public fn swap(borrow this, value: usize) -> usize
```

Stores `value` and returns the old value, sequentially consistent.

### AtomicUSize.compareExchange

```ceesafe
@neverPanics
public fn compareExchange(borrow this, expected: usize, desired: usize) -> Result<usize, usize>
```

Ok(the old value) if it was `expected` and is now `desired`; else Err(the value it has).

### AtomicUSize.fetchAdd

```ceesafe
@neverPanics
public fn fetchAdd(borrow this, value: usize) -> usize
```

Adds, wrapping; returns the old value.

### AtomicUSize.fetchSub

```ceesafe
@neverPanics
public fn fetchSub(borrow this, value: usize) -> usize
```

Subtracts, wrapping; returns the old value.

### AtomicUSize.fetchOr

```ceesafe
@neverPanics
public fn fetchOr(borrow this, value: usize) -> usize
```

As fetchOr.

### AtomicUSize.fetchAnd

```ceesafe
@neverPanics
public fn fetchAnd(borrow this, value: usize) -> usize
```

As fetchAnd.

### AtomicUSize.loadWith

```ceesafe
@neverPanics
public fn loadWith(borrow this, order: LoadOrdering) -> usize
```

As load, with `order`.

### AtomicUSize.storeWith

```ceesafe
@neverPanics
public fn storeWith(borrow this, value: usize, order: StoreOrdering)
```

As store, with `order`.

### AtomicUSize.swapWith

```ceesafe
@neverPanics
public fn swapWith(borrow this, value: usize, order: Ordering) -> usize
```

As swap, with `order`.

### AtomicUSize.compareExchangeWith

```ceesafe
@neverPanics
public fn compareExchangeWith(
    borrow this,
    expected: usize,
    desired: usize,
    order: Ordering,
) -> Result<usize, usize>
```

As compareExchange, with `order` (a failure orders as a load, §38.3).

### AtomicUSize.fetchAddWith

```ceesafe
@neverPanics
public fn fetchAddWith(borrow this, value: usize, order: Ordering) -> usize
```

As fetchAdd, with `order`.

### AtomicUSize.fetchSubWith

```ceesafe
@neverPanics
public fn fetchSubWith(borrow this, value: usize, order: Ordering) -> usize
```

As fetchSub, with `order`.

### AtomicUSize.fetchOrWith

```ceesafe
@neverPanics
public fn fetchOrWith(borrow this, value: usize, order: Ordering) -> usize
```

As fetchOrWith.

### AtomicUSize.fetchAndWith

```ceesafe
@neverPanics
public fn fetchAndWith(borrow this, value: usize, order: Ordering) -> usize
```

As fetchAndWith.

## struct AtomicBool

```ceesafe
@threadSafe
@noncopy
public struct AtomicBool
```

A bool that threads may read and change at once.

### AtomicBool.create

```ceesafe
@neverPanics
public fn create(value: bool) -> AtomicBool
```

A new atomic holding `value`.

### AtomicBool.constant

```ceesafe
@constant
@neverPanics
public fn constant(value: bool) -> AtomicBool
```

The same as create, in a static's initialiser (type-system.md §39.4).

### AtomicBool.load

```ceesafe
@neverPanics
public fn load(borrow this) -> bool
```

The value, sequentially consistent.

### AtomicBool.store

```ceesafe
@neverPanics
public fn store(borrow this, value: bool)
```

Stores `value`, sequentially consistent.

### AtomicBool.swap

```ceesafe
@neverPanics
public fn swap(borrow this, value: bool) -> bool
```

Stores `value` and returns the old value, sequentially consistent.

### AtomicBool.compareExchange

```ceesafe
@neverPanics
public fn compareExchange(borrow this, expected: bool, desired: bool) -> Result<bool, bool>
```

Ok(the old value) if it was `expected` and is now `desired`; else Err(the value it has).

### AtomicBool.loadWith

```ceesafe
@neverPanics
public fn loadWith(borrow this, order: LoadOrdering) -> bool
```

As load, with `order`.

### AtomicBool.storeWith

```ceesafe
@neverPanics
public fn storeWith(borrow this, value: bool, order: StoreOrdering)
```

As store, with `order`.

### AtomicBool.swapWith

```ceesafe
@neverPanics
public fn swapWith(borrow this, value: bool, order: Ordering) -> bool
```

As swap, with `order`.

### AtomicBool.compareExchangeWith

```ceesafe
@neverPanics
public fn compareExchangeWith(borrow this, expected: bool, desired: bool, order: Ordering) -> Result<bool, bool>
```

As compareExchange, with `order` (a failure orders as a load, §38.3).

## struct ByteOrder

```ceesafe
public struct ByteOrder
```

Reading and writing integers in a byte order: static functions; the struct has no fields and is never made.

### ByteOrder.readU8BE

```ceesafe
@neverPanics
public fn readU8BE(s: Slice<u8>, at: usize) -> u8
    requires (at < s.length)
```

The `u8` in the 1 byte at `at`, big-endian.

### ByteOrder.readI8BE

```ceesafe
@neverPanics
public fn readI8BE(s: Slice<u8>, at: usize) -> i8
    requires (at < s.length)
```

The `i8` in the 1 byte at `at`, big-endian, in two's complement.

### ByteOrder.writeU8BE

```ceesafe
@neverPanics
public fn writeU8BE(s: SliceMut<u8>, at: usize, x: u8)
    requires (at < s.length)
```

Writes `x` to the 1 byte at `at`, big-endian.

### ByteOrder.writeI8BE

```ceesafe
@neverPanics
public fn writeI8BE(s: SliceMut<u8>, at: usize, x: i8)
    requires (at < s.length)
```

Writes `x` to the 1 byte at `at`, big-endian, in two's complement.

### ByteOrder.readU8LE

```ceesafe
@neverPanics
public fn readU8LE(s: Slice<u8>, at: usize) -> u8
    requires (at < s.length)
```

The `u8` in the 1 byte at `at`, little-endian.

### ByteOrder.readI8LE

```ceesafe
@neverPanics
public fn readI8LE(s: Slice<u8>, at: usize) -> i8
    requires (at < s.length)
```

The `i8` in the 1 byte at `at`, little-endian, in two's complement.

### ByteOrder.writeU8LE

```ceesafe
@neverPanics
public fn writeU8LE(s: SliceMut<u8>, at: usize, x: u8)
    requires (at < s.length)
```

Writes `x` to the 1 byte at `at`, little-endian.

### ByteOrder.writeI8LE

```ceesafe
@neverPanics
public fn writeI8LE(s: SliceMut<u8>, at: usize, x: i8)
    requires (at < s.length)
```

Writes `x` to the 1 byte at `at`, little-endian, in two's complement.

### ByteOrder.readU16BE

```ceesafe
@neverPanics
public fn readU16BE(s: Slice<u8>, at: usize) -> u16
    requires (s.length >= 2 && at <= s.length - 2)
```

The `u16` in the 2 bytes at `at`, big-endian.

### ByteOrder.readI16BE

```ceesafe
@neverPanics
public fn readI16BE(s: Slice<u8>, at: usize) -> i16
    requires (s.length >= 2 && at <= s.length - 2)
```

The `i16` in the 2 bytes at `at`, big-endian, in two's complement.

### ByteOrder.writeU16BE

```ceesafe
@neverPanics
public fn writeU16BE(s: SliceMut<u8>, at: usize, x: u16)
    requires (s.length >= 2 && at <= s.length - 2)
```

Writes `x` to the 2 bytes at `at`, big-endian.

### ByteOrder.writeI16BE

```ceesafe
@neverPanics
public fn writeI16BE(s: SliceMut<u8>, at: usize, x: i16)
    requires (s.length >= 2 && at <= s.length - 2)
```

Writes `x` to the 2 bytes at `at`, big-endian, in two's complement.

### ByteOrder.readU16LE

```ceesafe
@neverPanics
public fn readU16LE(s: Slice<u8>, at: usize) -> u16
    requires (s.length >= 2 && at <= s.length - 2)
```

The `u16` in the 2 bytes at `at`, little-endian.

### ByteOrder.readI16LE

```ceesafe
@neverPanics
public fn readI16LE(s: Slice<u8>, at: usize) -> i16
    requires (s.length >= 2 && at <= s.length - 2)
```

The `i16` in the 2 bytes at `at`, little-endian, in two's complement.

### ByteOrder.writeU16LE

```ceesafe
@neverPanics
public fn writeU16LE(s: SliceMut<u8>, at: usize, x: u16)
    requires (s.length >= 2 && at <= s.length - 2)
```

Writes `x` to the 2 bytes at `at`, little-endian.

### ByteOrder.writeI16LE

```ceesafe
@neverPanics
public fn writeI16LE(s: SliceMut<u8>, at: usize, x: i16)
    requires (s.length >= 2 && at <= s.length - 2)
```

Writes `x` to the 2 bytes at `at`, little-endian, in two's complement.

### ByteOrder.readU32BE

```ceesafe
@neverPanics
public fn readU32BE(s: Slice<u8>, at: usize) -> u32
    requires (s.length >= 4 && at <= s.length - 4)
```

The `u32` in the 4 bytes at `at`, big-endian.

### ByteOrder.readI32BE

```ceesafe
@neverPanics
public fn readI32BE(s: Slice<u8>, at: usize) -> i32
    requires (s.length >= 4 && at <= s.length - 4)
```

The `i32` in the 4 bytes at `at`, big-endian, in two's complement.

### ByteOrder.writeU32BE

```ceesafe
@neverPanics
public fn writeU32BE(s: SliceMut<u8>, at: usize, x: u32)
    requires (s.length >= 4 && at <= s.length - 4)
```

Writes `x` to the 4 bytes at `at`, big-endian.

### ByteOrder.writeI32BE

```ceesafe
@neverPanics
public fn writeI32BE(s: SliceMut<u8>, at: usize, x: i32)
    requires (s.length >= 4 && at <= s.length - 4)
```

Writes `x` to the 4 bytes at `at`, big-endian, in two's complement.

### ByteOrder.readU32LE

```ceesafe
@neverPanics
public fn readU32LE(s: Slice<u8>, at: usize) -> u32
    requires (s.length >= 4 && at <= s.length - 4)
```

The `u32` in the 4 bytes at `at`, little-endian.

### ByteOrder.readI32LE

```ceesafe
@neverPanics
public fn readI32LE(s: Slice<u8>, at: usize) -> i32
    requires (s.length >= 4 && at <= s.length - 4)
```

The `i32` in the 4 bytes at `at`, little-endian, in two's complement.

### ByteOrder.writeU32LE

```ceesafe
@neverPanics
public fn writeU32LE(s: SliceMut<u8>, at: usize, x: u32)
    requires (s.length >= 4 && at <= s.length - 4)
```

Writes `x` to the 4 bytes at `at`, little-endian.

### ByteOrder.writeI32LE

```ceesafe
@neverPanics
public fn writeI32LE(s: SliceMut<u8>, at: usize, x: i32)
    requires (s.length >= 4 && at <= s.length - 4)
```

Writes `x` to the 4 bytes at `at`, little-endian, in two's complement.

### ByteOrder.readU64BE

```ceesafe
@neverPanics
public fn readU64BE(s: Slice<u8>, at: usize) -> u64
    requires (s.length >= 8 && at <= s.length - 8)
```

The `u64` in the 8 bytes at `at`, big-endian.

### ByteOrder.readI64BE

```ceesafe
@neverPanics
public fn readI64BE(s: Slice<u8>, at: usize) -> i64
    requires (s.length >= 8 && at <= s.length - 8)
```

The `i64` in the 8 bytes at `at`, big-endian, in two's complement.

### ByteOrder.writeU64BE

```ceesafe
@neverPanics
public fn writeU64BE(s: SliceMut<u8>, at: usize, x: u64)
    requires (s.length >= 8 && at <= s.length - 8)
```

Writes `x` to the 8 bytes at `at`, big-endian.

### ByteOrder.writeI64BE

```ceesafe
@neverPanics
public fn writeI64BE(s: SliceMut<u8>, at: usize, x: i64)
    requires (s.length >= 8 && at <= s.length - 8)
```

Writes `x` to the 8 bytes at `at`, big-endian, in two's complement.

### ByteOrder.readU64LE

```ceesafe
@neverPanics
public fn readU64LE(s: Slice<u8>, at: usize) -> u64
    requires (s.length >= 8 && at <= s.length - 8)
```

The `u64` in the 8 bytes at `at`, little-endian.

### ByteOrder.readI64LE

```ceesafe
@neverPanics
public fn readI64LE(s: Slice<u8>, at: usize) -> i64
    requires (s.length >= 8 && at <= s.length - 8)
```

The `i64` in the 8 bytes at `at`, little-endian, in two's complement.

### ByteOrder.writeU64LE

```ceesafe
@neverPanics
public fn writeU64LE(s: SliceMut<u8>, at: usize, x: u64)
    requires (s.length >= 8 && at <= s.length - 8)
```

Writes `x` to the 8 bytes at `at`, little-endian.

### ByteOrder.writeI64LE

```ceesafe
@neverPanics
public fn writeI64LE(s: SliceMut<u8>, at: usize, x: i64)
    requires (s.length >= 8 && at <= s.length - 8)
```

Writes `x` to the 8 bytes at `at`, little-endian, in two's complement.

## struct VectorBytes

```ceesafe
public struct VectorBytes
```

Appending integers to a byte vector in a byte order: `v.pushBE(x)` and `v.pushLE(x)` (ADR 0071 §2.2). Each is one
`extend` of the bytes, so it grows the vector at most once and leaves it unchanged if that fails. A vector's
allocator is `SystemHeap`, `FailingAllocator` or `SecretHeap` (type-system.md §23.1); the `…Failing` and
`…Secret` functions are the latter two's.

### VectorBytes.pushU8BE

```ceesafe
@neverPanics
public fn pushU8BE(v: borrow mut Vector<u8>, x: u8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, big-endian.

### VectorBytes.pushI8BE

```ceesafe
@neverPanics
public fn pushI8BE(v: borrow mut Vector<u8>, x: i8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, big-endian, in two's complement.

### VectorBytes.pushU8LE

```ceesafe
@neverPanics
public fn pushU8LE(v: borrow mut Vector<u8>, x: u8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, little-endian.

### VectorBytes.pushI8LE

```ceesafe
@neverPanics
public fn pushI8LE(v: borrow mut Vector<u8>, x: i8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, little-endian, in two's complement.

### VectorBytes.pushU16BE

```ceesafe
@neverPanics
public fn pushU16BE(v: borrow mut Vector<u8>, x: u16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, big-endian.

### VectorBytes.pushI16BE

```ceesafe
@neverPanics
public fn pushI16BE(v: borrow mut Vector<u8>, x: i16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, big-endian, in two's complement.

### VectorBytes.pushU16LE

```ceesafe
@neverPanics
public fn pushU16LE(v: borrow mut Vector<u8>, x: u16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, little-endian.

### VectorBytes.pushI16LE

```ceesafe
@neverPanics
public fn pushI16LE(v: borrow mut Vector<u8>, x: i16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, little-endian, in two's complement.

### VectorBytes.pushU32BE

```ceesafe
@neverPanics
public fn pushU32BE(v: borrow mut Vector<u8>, x: u32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, big-endian.

### VectorBytes.pushI32BE

```ceesafe
@neverPanics
public fn pushI32BE(v: borrow mut Vector<u8>, x: i32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, big-endian, in two's complement.

### VectorBytes.pushU32LE

```ceesafe
@neverPanics
public fn pushU32LE(v: borrow mut Vector<u8>, x: u32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, little-endian.

### VectorBytes.pushI32LE

```ceesafe
@neverPanics
public fn pushI32LE(v: borrow mut Vector<u8>, x: i32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, little-endian, in two's complement.

### VectorBytes.pushU64BE

```ceesafe
@neverPanics
public fn pushU64BE(v: borrow mut Vector<u8>, x: u64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, big-endian.

### VectorBytes.pushI64BE

```ceesafe
@neverPanics
public fn pushI64BE(v: borrow mut Vector<u8>, x: i64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, big-endian, in two's complement.

### VectorBytes.pushU64LE

```ceesafe
@neverPanics
public fn pushU64LE(v: borrow mut Vector<u8>, x: u64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, little-endian.

### VectorBytes.pushI64LE

```ceesafe
@neverPanics
public fn pushI64LE(v: borrow mut Vector<u8>, x: i64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, little-endian, in two's complement.

### VectorBytes.pushU8BEFailing

```ceesafe
@neverPanics
public fn pushU8BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, big-endian.

### VectorBytes.pushU8BESecret

```ceesafe
@neverPanics
public fn pushU8BESecret(v: borrow mut Vector<u8, SecretHeap>, x: u8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, big-endian.

### VectorBytes.pushI8BEFailing

```ceesafe
@neverPanics
public fn pushI8BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, big-endian, in two's complement.

### VectorBytes.pushI8BESecret

```ceesafe
@neverPanics
public fn pushI8BESecret(v: borrow mut Vector<u8, SecretHeap>, x: i8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, big-endian, in two's complement.

### VectorBytes.pushU8LEFailing

```ceesafe
@neverPanics
public fn pushU8LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, little-endian.

### VectorBytes.pushU8LESecret

```ceesafe
@neverPanics
public fn pushU8LESecret(v: borrow mut Vector<u8, SecretHeap>, x: u8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, little-endian.

### VectorBytes.pushI8LEFailing

```ceesafe
@neverPanics
public fn pushI8LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, little-endian, in two's complement.

### VectorBytes.pushI8LESecret

```ceesafe
@neverPanics
public fn pushI8LESecret(v: borrow mut Vector<u8, SecretHeap>, x: i8) -> Result<void, AllocError>
```

Appends `x` as 1 byte, little-endian, in two's complement.

### VectorBytes.pushU16BEFailing

```ceesafe
@neverPanics
public fn pushU16BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, big-endian.

### VectorBytes.pushU16BESecret

```ceesafe
@neverPanics
public fn pushU16BESecret(v: borrow mut Vector<u8, SecretHeap>, x: u16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, big-endian.

### VectorBytes.pushI16BEFailing

```ceesafe
@neverPanics
public fn pushI16BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, big-endian, in two's complement.

### VectorBytes.pushI16BESecret

```ceesafe
@neverPanics
public fn pushI16BESecret(v: borrow mut Vector<u8, SecretHeap>, x: i16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, big-endian, in two's complement.

### VectorBytes.pushU16LEFailing

```ceesafe
@neverPanics
public fn pushU16LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, little-endian.

### VectorBytes.pushU16LESecret

```ceesafe
@neverPanics
public fn pushU16LESecret(v: borrow mut Vector<u8, SecretHeap>, x: u16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, little-endian.

### VectorBytes.pushI16LEFailing

```ceesafe
@neverPanics
public fn pushI16LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, little-endian, in two's complement.

### VectorBytes.pushI16LESecret

```ceesafe
@neverPanics
public fn pushI16LESecret(v: borrow mut Vector<u8, SecretHeap>, x: i16) -> Result<void, AllocError>
```

Appends `x` as 2 bytes, little-endian, in two's complement.

### VectorBytes.pushU32BEFailing

```ceesafe
@neverPanics
public fn pushU32BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, big-endian.

### VectorBytes.pushU32BESecret

```ceesafe
@neverPanics
public fn pushU32BESecret(v: borrow mut Vector<u8, SecretHeap>, x: u32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, big-endian.

### VectorBytes.pushI32BEFailing

```ceesafe
@neverPanics
public fn pushI32BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, big-endian, in two's complement.

### VectorBytes.pushI32BESecret

```ceesafe
@neverPanics
public fn pushI32BESecret(v: borrow mut Vector<u8, SecretHeap>, x: i32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, big-endian, in two's complement.

### VectorBytes.pushU32LEFailing

```ceesafe
@neverPanics
public fn pushU32LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, little-endian.

### VectorBytes.pushU32LESecret

```ceesafe
@neverPanics
public fn pushU32LESecret(v: borrow mut Vector<u8, SecretHeap>, x: u32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, little-endian.

### VectorBytes.pushI32LEFailing

```ceesafe
@neverPanics
public fn pushI32LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, little-endian, in two's complement.

### VectorBytes.pushI32LESecret

```ceesafe
@neverPanics
public fn pushI32LESecret(v: borrow mut Vector<u8, SecretHeap>, x: i32) -> Result<void, AllocError>
```

Appends `x` as 4 bytes, little-endian, in two's complement.

### VectorBytes.pushU64BEFailing

```ceesafe
@neverPanics
public fn pushU64BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, big-endian.

### VectorBytes.pushU64BESecret

```ceesafe
@neverPanics
public fn pushU64BESecret(v: borrow mut Vector<u8, SecretHeap>, x: u64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, big-endian.

### VectorBytes.pushI64BEFailing

```ceesafe
@neverPanics
public fn pushI64BEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, big-endian, in two's complement.

### VectorBytes.pushI64BESecret

```ceesafe
@neverPanics
public fn pushI64BESecret(v: borrow mut Vector<u8, SecretHeap>, x: i64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, big-endian, in two's complement.

### VectorBytes.pushU64LEFailing

```ceesafe
@neverPanics
public fn pushU64LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: u64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, little-endian.

### VectorBytes.pushU64LESecret

```ceesafe
@neverPanics
public fn pushU64LESecret(v: borrow mut Vector<u8, SecretHeap>, x: u64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, little-endian.

### VectorBytes.pushI64LEFailing

```ceesafe
@neverPanics
public fn pushI64LEFailing(v: borrow mut Vector<u8, FailingAllocator>, x: i64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, little-endian, in two's complement.

### VectorBytes.pushI64LESecret

```ceesafe
@neverPanics
public fn pushI64LESecret(v: borrow mut Vector<u8, SecretHeap>, x: i64) -> Result<void, AllocError>
```

Appends `x` as 8 bytes, little-endian, in two's complement.

### VectorBytes.appendHex

```ceesafe
@neverPanics
public fn appendHex(v: borrow mut Vector<u8>, value: u64, minWidth: u32, upper: bool) -> Result<void, AllocError>
```

Appends `value` in hexadecimal, at least `minWidth` digits, uppercase when `upper` (ADR 0087 §2.9).

### VectorBytes.appendOctal

```ceesafe
@neverPanics
public fn appendOctal(v: borrow mut Vector<u8>, value: u64) -> Result<void, AllocError>
```

Appends `value` in octal (ADR 0087 §2.9).

### VectorBytes.appendFixed

```ceesafe
@neverPanics
public fn appendFixed(v: borrow mut Vector<u8>, value: f64, digits: u32) -> Result<void, AllocError>
```

Appends `value` with `digits` digits after the point, rounded half to even (ADR 0087 §2.9).

### VectorBytes.appendPadded

```ceesafe
public fn appendPadded(
    v: borrow mut Vector<u8>,
    text: StringView,
    width: usize,
    align: TextAlign,
    fill: u32,
) -> Result<void, AllocError>
```

Appends `text` in a field `width` characters wide, filled with `fill` where `align` puts it (ADR 0087 §2.9).

## struct ByteStringView

```ceesafe
@derive(Equal)
public struct ByteStringView<region r>
```

A borrowed text of any bytes, valid for region `r` as a `StringView<r>` is: a view of a `ByteString`, of a
`StringView`'s bytes or of any `Slice<u8>`. Copy; `==` compares the bytes. A field of this type needs a region
parameter, as a view's does.

### ByteStringView.fromText

```ceesafe
@neverPanics
public fn fromText(text: StringView<r>) -> ByteStringView<r>
```

The bytes of `text`, as a byte string: no copy. A string literal, a `StringView` or a `String` (lent).

### ByteStringView.fromBytes

```ceesafe
@neverPanics
public fn fromBytes(bytes: Slice<r, u8>) -> ByteStringView<r>
```

`bytes`, as a byte string: no copy, and no check.

### ByteStringView.toUtf8Lossy

```ceesafe
@neverPanics
public fn toUtf8Lossy(borrow this) -> Result<String, AllocError>
```

A new string of the text, each maximal subpart of an ill-formed sequence replaced by U+FFFD (the Unicode
Standard's §3.9 "U+FFFD substitution of maximal subparts", which the WHATWG Encoding Standard's decoder and
Python's `bytes.decode('utf-8', 'replace')` follow). Valid UTF-8 is copied as it is.

### ByteStringView.appendLossyTo

```ceesafe
@neverPanics
public fn appendLossyTo(borrow this, out: borrow mut String) -> Result<void, AllocError>
```

Appends `toUtf8Lossy`'s text to `out`. On failure `out` holds the text appended before it.

### ByteStringView.chunks

```ceesafe
@neverPanics
public fn chunks(borrow this) -> Utf8Chunks<r>
```

The text in pieces, for a printer that escapes what is not UTF-8: each `Utf8Chunk` is a run of valid UTF-8
and then one maximal subpart of an ill-formed sequence (1 to 3 bytes), which only the last chunk may lack.
Empty bytes give no chunk.

### ByteStringView.toByteString

```ceesafe
@neverPanics
public fn toByteString(borrow this) -> Result<ByteString, AllocError>
```

A new byte string with a copy of the bytes.

### ByteStringView.writeTo

```ceesafe
@neverPanics
public fn writeTo(borrow this, w: borrow mut TextWriter)
```

Writes the bytes, as they are, to `w`.

### ByteStringView.bytes

```ceesafe
@neverPanics
fn bytes(this) -> Slice<r, u8>
```

The bytes.

### ByteStringView.slice

```ceesafe
fn slice(this, start: usize, end: usize) -> ByteStringView<r>
```

The bytes from `start` up to `end`; panics as `s[start..end]` does when they are not inside.

Implements `TextView`.

## struct ByteString

```ceesafe
@derive(Equal)
public struct ByteString
```

An owned text of any bytes, in a growable buffer: a `String` that may hold bytes that are not UTF-8. A move type,
as `Vector<u8>` is; `==` compares the bytes. Text enters it as text (`append`, numbers, characters) or as bytes
(`appendBytes`, `appendByte`), and nothing is checked or replaced.

### ByteString.create

```ceesafe
@neverPanics
public fn create() -> ByteString
```

An empty byte string; no allocation.

### ByteString.withCapacity

```ceesafe
@neverPanics
public fn withCapacity(capacity: usize) -> Result<ByteString, AllocError>
```

An empty byte string with room for `capacity` bytes.

### ByteString.fromBytes

```ceesafe
@neverPanics
public fn fromBytes(bytes: Vector<u8>) -> ByteString
```

The bytes of `bytes`, which it takes: no copy.

### ByteString.copyOf

```ceesafe
@neverPanics
public fn copyOf(bytes: Slice<u8>) -> Result<ByteString, AllocError>
```

A new byte string with a copy of `bytes`: one allocation, none for no bytes.

### ByteString.fromText

```ceesafe
@neverPanics
public fn fromText(text: StringView) -> Result<ByteString, AllocError>
```

A new byte string with a copy of `text`'s bytes (a literal, a `StringView`, or a `String`, lent).

### ByteString.fromString

```ceesafe
@neverPanics
public fn fromString(text: String) -> ByteString
```

The bytes of `text`, which it takes: no copy (`s.intoBytes()`, ADR 0236).

### ByteString.clone

```ceesafe
@neverPanics
public fn clone(borrow this) -> Result<ByteString, AllocError>
```

A new byte string with a copy of the bytes.

### ByteString.intoBytes

```ceesafe
@neverPanics
public fn intoBytes(this) -> Vector<u8>
```

The bytes, which the byte string gives up: no copy.

### ByteString.intoString

```ceesafe
@neverPanics
public fn intoString(this) -> Result<String, ByteString>
```

The text as a `String`, which the byte string gives up, when the bytes are UTF-8: no copy
(`String.fromUtf8`, ADR 0236). When they are not, the byte string back, unchanged.

### ByteString.view

```ceesafe
@neverPanics
public fn view(borrow this) -> ByteStringView
```

A view of the text, a loan of the byte string.

### ByteString.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

The length in bytes.

### ByteString.capacity

```ceesafe
@neverPanics
public fn capacity(borrow this) -> usize
```

How many bytes it can hold before it grows.

### ByteString.isEmpty

```ceesafe
@neverPanics
public fn isEmpty(borrow this) -> bool
```

Whether there are no bytes.

### ByteString.truncate

```ceesafe
@neverPanics
public fn truncate(borrow mut this, length: usize)
```

Keeps the first `length` bytes (all of them if there are no more).

### ByteString.toUtf8

```ceesafe
@neverPanics
public fn toUtf8(borrow this) -> StringView?
```

The text as a `StringView` when the bytes are UTF-8, a loan of the byte string; null when they are not.

### ByteString.toUtf8Lossy

```ceesafe
@neverPanics
public fn toUtf8Lossy(borrow this) -> Result<String, AllocError>
```

`view().toUtf8Lossy()`: a new string, U+FFFD for each maximal subpart of an ill-formed sequence.

### ByteString.appendBytes

```ceesafe
@neverPanics
public fn appendBytes(borrow mut this, bytes: Slice<u8>) -> Result<void, AllocError>
```

Appends `bytes`, whatever they are.

### ByteString.appendByte

```ceesafe
@neverPanics
public fn appendByte(borrow mut this, b: u8) -> Result<void, AllocError>
```

Appends the byte `b`.

### ByteString.appendNumber

```ceesafe
@neverPanics
public fn appendNumber(borrow mut this, value: i64) -> Result<void, AllocError>
```

Appends `value` in decimal, with a `-` before a negative value, as `String.appendNumber` writes an integer.

### ByteString.appendUnsigned

```ceesafe
@neverPanics
public fn appendUnsigned(borrow mut this, value: u64) -> Result<void, AllocError>
```

Appends `value` in decimal: `appendNumber` for a `u64` past `i64`'s range.

### ByteString.append

```ceesafe
@neverPanics
fn append<N: TextView>(borrow mut this, text: N) -> Result<bool, AllocError>
```

Appends the bytes of `text`: a literal, a `StringView`, a `ByteStringView` or bytes.

### ByteString.appendLossy

```ceesafe
@neverPanics
fn appendLossy<N: TextView>(borrow mut this, text: N) -> Result<void, AllocError>
```

Appends `text` with U+FFFD for each maximal subpart of an ill-formed sequence: the bytes become UTF-8.

### ByteString.bytes

```ceesafe
@neverPanics
fn bytes(borrow this) -> Slice<u8>
```

The bytes, a loan of the byte string.

### ByteString.clear

```ceesafe
@neverPanics
fn clear(borrow mut this)
```

Removes every byte; the capacity stays.

### ByteString.appendHex

```ceesafe
@neverPanics
fn appendHex(borrow mut this, value: u64, minWidth: u32, upper: bool) -> Result<void, AllocError>
```

### ByteString.appendOctal

```ceesafe
@neverPanics
fn appendOctal(borrow mut this, value: u64) -> Result<void, AllocError>
```

### ByteString.appendFixed

```ceesafe
@neverPanics
fn appendFixed(borrow mut this, value: f64, digits: u32) -> Result<void, AllocError>
```

### ByteString.appendPadded

```ceesafe
fn appendPadded(
    borrow mut this,
    text: StringView,
    width: usize,
    align: TextAlign,
    fill: u32,
) -> Result<void, AllocError>
```

### ByteString.appendChar

```ceesafe
@neverPanics
fn appendChar(borrow mut this, c: u32) -> Result<bool, AllocError>
```

### ByteString.appendUtf8

```ceesafe
@neverPanics
fn appendUtf8(borrow mut this, bytes: Slice<u8>) -> Result<bool, AllocError>
```

### ByteString.display

```ceesafe
@neverPanics
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `TextBuffer`.

Implements `AppendFormatted`.

Implements `AppendText`.

Implements `Display`.

## struct Utf8Chunk

```ceesafe
public struct Utf8Chunk<region r> {
    public valid: StringView<r>;
    public invalid: Slice<r, u8>;
}
```

A piece of a byte string (`s.chunks()`): a run of valid UTF-8, then the bytes of one maximal subpart of an
ill-formed sequence after it, empty only in the last chunk. A printer writes `valid` and escapes `invalid`.

## struct Utf8Chunks

```ceesafe
public struct Utf8Chunks<region r>
```

The chunks of a byte string, in order: `s.chunks()`. `next()` gives each, then null.

### Utf8Chunks.next

```ceesafe
@neverPanics(trusted)
fn next(borrow mut this) -> Utf8Chunk<r>?
```

The next chunk, or null after the last.
Never panics: `position` and `i` move only past bytes that are there, and the bytes from `start` to `i` are
whole UTF-8 sequences.

Implements `Iterator<Utf8Chunk<r>>`.

## enum Weekday

```ceesafe
public enum Weekday {
    Monday,
    Tuesday,
    Wednesday,
    Thursday,
    Friday,
    Saturday,
    Sunday,
}
```

A day of the week, in ISO 8601's order (Monday first).

### Weekday.isoNumber

```ceesafe
@neverPanics
public fn isoNumber(this) -> u32
```

Monday 1 to Sunday 7 (ISO 8601).

### Weekday.fromIsoNumber

```ceesafe
@neverPanics
public fn fromIsoNumber(n: u32) -> Weekday?
```

The weekday whose ISO number is `n` (Monday 1 to Sunday 7), or null.

### Weekday.daysFromSunday

```ceesafe
@neverPanics
public fn daysFromSunday(this) -> u32
```

Sunday 0 to Saturday 6: cron's numbers, and C's `tm_wday`.

### Weekday.fromDaysFromSunday

```ceesafe
@neverPanics
public fn fromDaysFromSunday(n: u32) -> Weekday?
```

The weekday whose number from Sunday is `n` (Sunday 0 to Saturday 6), or null.

### Weekday.plus

```ceesafe
public fn plus(this, days: i64) -> Weekday
```

The weekday `days` later, or earlier for a negative count.

### Weekday.name

```ceesafe
@neverPanics
public fn name(this) -> StringView<static>
```

`Monday`: English, as `%A` writes it.

### Weekday.shortName

```ceesafe
@neverPanics
public fn shortName(this) -> StringView<static>
```

`Mon`: English, as `%a` writes it.

### Weekday.display

```ceesafe
@neverPanics
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## struct Date

```ceesafe
@derive(Equal)
public struct Date
```

A day of the calendar: a year from -9999 to 9999, a month and a day that the month has. Made with `Date.of`,
`Date.fromDaysSinceEpoch` or `Date.parse`, so every value is a real day.

### Date.of

```ceesafe
@neverPanics
public fn of(year: i32, month: u32, day: u32) -> Date?
```

`year`-`month`-`day`, or null for a day the month does not have or a year outside -9999 to 9999.

### Date.fromDaysSinceEpoch

```ceesafe
public fn fromDaysSinceEpoch(days: i64) -> Date?
```

The day `days` after 1970-01-01 (before it, for a negative count), or null outside the range of years.

### Date.parse

```ceesafe
public fn parse(text: StringView) -> Date?
```

Exactly `YYYY-MM-DD`, four digits of year, or null.

### Date.isLeapYear

```ceesafe
@neverPanics
public fn isLeapYear(year: i32) -> bool
```

Is `year` a leap year of the Gregorian calendar?

### Date.daysInMonth

```ceesafe
@neverPanics
public fn daysInMonth(year: i32, month: u32) -> u32
```

The days of `month` in `year`: 28 to 31, or 0 for a month that is not 1 to 12.

### Date.year

```ceesafe
@neverPanics
public fn year(this) -> i32
```

The year, -9999 to 9999.

### Date.month

```ceesafe
@neverPanics
public fn month(this) -> u32
```

The month, 1 to 12.

### Date.day

```ceesafe
@neverPanics
public fn day(this) -> u32
```

The day of the month, 1 to 31.

### Date.daysSinceEpoch

```ceesafe
public fn daysSinceEpoch(this) -> i64
```

The days from 1970-01-01 to this day, negative before it (Howard Hinnant's days_from_civil).

### Date.weekday

```ceesafe
public fn weekday(this) -> Weekday
```

The day of the week.

### Date.dayOfYear

```ceesafe
public fn dayOfYear(this) -> u32
```

The day of the year, 1 to 366.

### Date.checkedPlusDays

```ceesafe
public fn checkedPlusDays(this, n: i64) -> Date?
```

The day `n` days later (earlier, negative), or null outside the range of years.

### Date.plusDays

```ceesafe
public fn plusDays(this, n: i64) -> Date
```

The day `n` days later (earlier, negative). Panics outside the range of years; `checkedPlusDays` does not.

### Date.checkedPlusMonths

```ceesafe
public fn checkedPlusMonths(this, n: i64) -> Date?
```

The same day `n` months later (earlier, negative), clamped to the new month's last day (2026-01-31 plus one
month is 2026-02-28), or null outside the range of years.

### Date.plusMonths

```ceesafe
public fn plusMonths(this, n: i64) -> Date
```

`checkedPlusMonths`, panicking outside the range of years.

### Date.checkedPlusYears

```ceesafe
public fn checkedPlusYears(this, n: i64) -> Date?
```

The same day `n` years later (earlier, negative); February 29th becomes the 28th in a year without one. Null
outside the range of years.

### Date.plusYears

```ceesafe
public fn plusYears(this, n: i64) -> Date
```

`checkedPlusYears`, panicking outside the range of years.

### Date.daysUntil

```ceesafe
public fn daysUntil(this, other: Date) -> i64
```

The days from this day to `other`: negative when `other` is earlier.

### Date.firstOfMonth

```ceesafe
@neverPanics
public fn firstOfMonth(this) -> Date
```

The first day of this day's month.

### Date.lastOfMonth

```ceesafe
@neverPanics
public fn lastOfMonth(this) -> Date
```

The last day of this day's month.

### Date.next

```ceesafe
public fn next(this, day: Weekday) -> Date
```

The first `day` strictly after this one. Panics past 9999-12-31.

### Date.previous

```ceesafe
public fn previous(this, day: Weekday) -> Date
```

The last `day` strictly before this one. Panics before -9999-01-01.

### Date.compare

```ceesafe
public fn compare(this, other: Date) -> i32
```

Negative, zero or positive as this day is before, the same as or after `other`.

### Date.formatted

```ceesafe
public fn formatted(this, pattern: StringView) -> Result<String, DateFormatError>
```

The day by a `strftime` pattern (ADR 0390 §2.7): `%F`, `%a %e %b %Y`. A time or an offset directive is
`BadDirective`.

### Date.appendFormatted

```ceesafe
public fn appendFormatted(this, out: borrow mut String, pattern: StringView) -> Result<void, DateFormatError>
```

`formatted`, appended to `out`.

### Date.display

```ceesafe
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## struct TimeOfDay

```ceesafe
@derive(Equal)
public struct TimeOfDay
```

A time of day: hours 0 to 23, minutes and seconds 0 to 59 (no leap second, as `UnixTime` counts none), and
nanoseconds.

### TimeOfDay.of

```ceesafe
@neverPanics
public fn of(hour: u32, minute: u32, second: u32) -> TimeOfDay?
```

`hour`:`minute`:`second`, or null if one is out of range.

### TimeOfDay.ofNanosecond

```ceesafe
@neverPanics
public fn ofNanosecond(hour: u32, minute: u32, second: u32, nanosecond: u32) -> TimeOfDay?
```

`of`, with nanoseconds 0 to 999,999,999.

### TimeOfDay.midnight

```ceesafe
@neverPanics
public fn midnight() -> TimeOfDay
```

00:00:00.

### TimeOfDay.fromSecondsOfDay

```ceesafe
@neverPanics
public fn fromSecondsOfDay(s: u32) -> TimeOfDay?
```

The time `s` seconds after midnight (0 to 86,399), or null.

### TimeOfDay.fromNanosecondsOfDay

```ceesafe
@neverPanics
public fn fromNanosecondsOfDay(n: u64) -> TimeOfDay?
```

The time `n` nanoseconds after midnight, or null past the day's last.

### TimeOfDay.parse

```ceesafe
public fn parse(text: StringView) -> TimeOfDay?
```

`HH:MM`, `HH:MM:SS` or `HH:MM:SS.f` with 1 to 9 digits of fraction, or null.

### TimeOfDay.hour

```ceesafe
@neverPanics
public fn hour(this) -> u32
```

The hour, 0 to 23.

### TimeOfDay.minute

```ceesafe
@neverPanics
public fn minute(this) -> u32
```

The minute, 0 to 59.

### TimeOfDay.second

```ceesafe
@neverPanics
public fn second(this) -> u32
```

The second, 0 to 59.

### TimeOfDay.nanosecond

```ceesafe
@neverPanics
public fn nanosecond(this) -> u32
```

The nanoseconds after the second, 0 to 999,999,999.

### TimeOfDay.secondsOfDay

```ceesafe
public fn secondsOfDay(this) -> u32
```

The whole seconds since midnight, 0 to 86,399.

### TimeOfDay.nanosecondsOfDay

```ceesafe
public fn nanosecondsOfDay(this) -> u64
```

The nanoseconds since midnight.

### TimeOfDay.compare

```ceesafe
public fn compare(this, other: TimeOfDay) -> i32
```

Negative, zero or positive as this time is before, the same as or after `other`.

### TimeOfDay.formatted

```ceesafe
public fn formatted(this, pattern: StringView) -> Result<String, DateFormatError>
```

The time by a `strftime` pattern (ADR 0390 §2.7): `%T`, `%-I:%M %p`. A date or an offset directive is
`BadDirective`.

### TimeOfDay.appendFormatted

```ceesafe
public fn appendFormatted(this, out: borrow mut String, pattern: StringView) -> Result<void, DateFormatError>
```

`formatted`, appended to `out`.

### TimeOfDay.display

```ceesafe
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## struct DateTime

```ceesafe
@derive(Equal)
public struct DateTime {
    public date: Date;
    public time: TimeOfDay;
}
```

A civil date and time with no offset: what a wall clock shows. Each field is valid by itself, and every pair is
a `DateTime`.

### DateTime.of

```ceesafe
@neverPanics
public fn of(date: Date, time: TimeOfDay) -> DateTime
```

`date` at `time`.

### DateTime.parse

```ceesafe
public fn parse(text: StringView) -> DateTime?
```

A `Date`, then `T`, `t` or one space, then `HH:MM:SS` with an optional fraction of 1 to 9 digits; or null.

### DateTime.secondsSinceEpochAsUtc

```ceesafe
public fn secondsSinceEpochAsUtc(this) -> i64
```

The seconds from 1970-01-01T00:00 to this time, as if both were UTC.

### DateTime.fromSecondsSinceEpochAsUtc

```ceesafe
public fn fromSecondsSinceEpochAsUtc(seconds: i64, nanosecond: u32) -> DateTime?
```

The civil time `seconds` (and `nanosecond`) after 1970-01-01T00:00, read as UTC; null outside the range of
years or for nanoseconds over 999,999,999.

### DateTime.checkedPlusSeconds

```ceesafe
public fn checkedPlusSeconds(this, n: i64) -> DateTime?
```

The civil time `n` seconds later (earlier, negative): a day is always 86,400 seconds here. Null outside the
range of years.

### DateTime.plusSeconds

```ceesafe
public fn plusSeconds(this, n: i64) -> DateTime
```

`checkedPlusSeconds`, panicking outside the range of years.

### DateTime.checkedPlusNanoseconds

```ceesafe
public fn checkedPlusNanoseconds(this, n: i64) -> DateTime?
```

The civil time `n` nanoseconds later (earlier, negative), or null outside the range of years.

### DateTime.plusNanoseconds

```ceesafe
public fn plusNanoseconds(this, n: i64) -> DateTime
```

`checkedPlusNanoseconds`, panicking outside the range of years.

### DateTime.checkedPlusDays

```ceesafe
public fn checkedPlusDays(this, n: i64) -> DateTime?
```

The same time `n` days later (earlier, negative), or null outside the range of years.

### DateTime.plusDays

```ceesafe
public fn plusDays(this, n: i64) -> DateTime
```

`checkedPlusDays`, panicking outside the range of years.

### DateTime.checkedPlusMonths

```ceesafe
public fn checkedPlusMonths(this, n: i64) -> DateTime?
```

The same time `n` months later (earlier, negative), its day clamped as `Date.plusMonths` does, or null.

### DateTime.plusMonths

```ceesafe
public fn plusMonths(this, n: i64) -> DateTime
```

`checkedPlusMonths`, panicking outside the range of years.

### DateTime.checkedPlusYears

```ceesafe
public fn checkedPlusYears(this, n: i64) -> DateTime?
```

The same time `n` years later (earlier, negative), as `Date.plusYears`, or null.

### DateTime.plusYears

```ceesafe
public fn plusYears(this, n: i64) -> DateTime
```

`checkedPlusYears`, panicking outside the range of years.

### DateTime.compare

```ceesafe
public fn compare(this, other: DateTime) -> i32
```

Negative, zero or positive as this time is before, the same as or after `other`.

### DateTime.formatted

```ceesafe
public fn formatted(this, pattern: StringView) -> Result<String, DateFormatError>
```

The date and time by a `strftime` pattern (ADR 0390 §2.7): `%F %T`. An offset directive (`%z`, `%:z`, `%s`)
is `BadDirective`.

### DateTime.appendFormatted

```ceesafe
public fn appendFormatted(this, out: borrow mut String, pattern: StringView) -> Result<void, DateFormatError>
```

`formatted`, appended to `out`.

### DateTime.display

```ceesafe
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## struct OffsetDateTime

```ceesafe
@derive(Equal)
public struct OffsetDateTime
```

A civil time and its offset from UTC, in seconds east (less than a day either way): one instant, as RFC 3339
writes it. `==` compares the fields; `compare` compares the instants.

### OffsetDateTime.of

```ceesafe
public fn of(local: DateTime, offsetSeconds: i32) -> OffsetDateTime?
```

`local` at `offsetSeconds` east of UTC; null for an offset of a day or more either way, or when the instant's
date in UTC leaves the range of years.

### OffsetDateTime.fromUnix

```ceesafe
public fn fromUnix(seconds: i64, nanosecond: u32, offsetSeconds: i32) -> OffsetDateTime?
```

The instant `seconds` (and `nanosecond`) after 1970-01-01T00:00:00Z, shown at `offsetSeconds` east of UTC; null
when the offset is a day or more, the nanoseconds over 999,999,999, or a date leaves the range of years.

### OffsetDateTime.parseRfc3339

```ceesafe
public fn parseRfc3339(text: StringView) -> OffsetDateTime?
```

RFC 3339 §5.6's `date-time`: `2026-10-05T09:05:47Z`, `2026-10-05t09:05:47.25+03:00`, or with one space for
the `T`; seconds required, 1 to 9 digits of fraction, `Z`, `z` or `±hh:mm` (`-00:00` is 0). A second of `60`
(a leap second) reads as `59`. Null for anything else.

### OffsetDateTime.local

```ceesafe
@neverPanics
public fn local(this) -> DateTime
```

The civil date and time at the offset.

### OffsetDateTime.date

```ceesafe
@neverPanics
public fn date(this) -> Date
```

The civil date at the offset.

### OffsetDateTime.time

```ceesafe
@neverPanics
public fn time(this) -> TimeOfDay
```

The civil time of day at the offset.

### OffsetDateTime.offsetSeconds

```ceesafe
@neverPanics
public fn offsetSeconds(this) -> i32
```

The offset, in seconds east of UTC.

### OffsetDateTime.unixSeconds

```ceesafe
public fn unixSeconds(this) -> i64
```

The instant's whole seconds since 1970-01-01T00:00:00Z.

### OffsetDateTime.nanosecond

```ceesafe
@neverPanics
public fn nanosecond(this) -> u32
```

The nanoseconds after the instant's second.

### OffsetDateTime.withOffset

```ceesafe
public fn withOffset(this, offsetSeconds: i32) -> OffsetDateTime?
```

The same instant at another offset, or null as `of` would be.

### OffsetDateTime.compare

```ceesafe
public fn compare(this, other: OffsetDateTime) -> i32
```

Negative, zero or positive as this instant is before, the same as or after `other`'s, whatever the offsets:
`12:00+03:00` and `09:00Z` compare 0.

### OffsetDateTime.formatted

```ceesafe
public fn formatted(this, pattern: StringView) -> Result<String, DateFormatError>
```

The instant by a `strftime` pattern (ADR 0390 §2.7): every directive, `%z`, `%:z` and `%s` among them.

### OffsetDateTime.appendFormatted

```ceesafe
public fn appendFormatted(this, out: borrow mut String, pattern: StringView) -> Result<void, DateFormatError>
```

`formatted`, appended to `out`.

### OffsetDateTime.display

```ceesafe
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## enum DateFormatError

```ceesafe
public enum DateFormatError {
    OutOfMemory,
    BadDirective(usize),
}
```

Why `formatted` wrote nothing: no memory, or the directive whose `%` is at that byte of the pattern is unknown, or
asks for what the value does not have (`%H` of a `Date`, `%z` of a `DateTime`), or the pattern ends in `%`.

## struct RawCell

```ceesafe
@interiorMutable
@noncopy
public struct RawCell<T>
```

The primitive (§41.1): a `T` that may be read and written through `pointer()` while shared loans of the cell, or of
a value holding it, are live. It has `T`'s size and alignment. `T` may not hold loans (N0351).

### RawCell.create

```ceesafe
@neverPanics
public fn create(value: T) -> RawCell<T>
```

A cell holding `value`.

### RawCell.constant

```ceesafe
@constant
@neverPanics
public fn constant(value: T) -> RawCell<T>
```

`create`, as a static initialiser when `value` is one (type-system.md §39.4).

### RawCell.pointer

```ceesafe
@neverPanics
public fn pointer(borrow this) -> *mut T
```

The contents' address: safe to take, `unsafe` to use. Unsafe code must not make two live `borrow mut T` from
it, nor write while a `borrow T` it made is live (unsafe.md §2).

### RawCell.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> borrow mut T
```

The contents, for as long as the cell is borrowed exclusively: no other loan of it can be live.

### RawCell.intoInner

```ceesafe
@neverPanics
public fn intoInner(this) -> T
```

The contents, the cell consumed.

## struct Cell

```ceesafe
public struct Cell<T: Copy>
```

A `Copy` value that may be read and replaced through a shared reference (§41.2): `get` copies it out, `set` stores
a new one. No method lends a reference to the contents, so no change can be seen through a stale one, and a call
between two methods (a re-entrant callback) is harmless. `==` and `!=` compare the contents when `T` has them.

### Cell.create

```ceesafe
@neverPanics
public fn create(value: T) -> Cell<T>
```

A cell holding `value`.

### Cell.get

```ceesafe
@neverPanics
public fn get(borrow this) -> T
```

A copy of the contents.
Safety: no reference to the contents is ever lent, so nothing writes them during the read; `T` is Copy.

### Cell.set

```ceesafe
@neverPanics
public fn set(borrow this, value: T)
```

Stores `value`; the old contents need no drop (`T` is Copy), so no user code runs.
Safety: as get; nothing reads the contents during the write.

### Cell.replace

```ceesafe
@neverPanics
public fn replace(borrow this, value: T) -> T
```

Stores `value` and returns the old contents.
Safety: as set.

### Cell.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> borrow mut T
```

The contents, for as long as the cell is borrowed exclusively.

### Cell.intoInner

```ceesafe
@neverPanics
public fn intoInner(this) -> T
```

The contents, the cell consumed.

## struct RefCell

```ceesafe
public struct RefCell<T>
```

A value lent through a shared reference with checked access (§41.3): any number of `read` guards, or one `write`
guard, at a time. A conflict panics ("cell already borrowed"); `tryRead` and `tryWrite` return null instead. The
state is one word: 0 free, n > 0 readers, -1 writing.

### RefCell.create

```ceesafe
@neverPanics
public fn create(value: T) -> RefCell<T>
```

A cell holding `value`, free.

### RefCell.read

```ceesafe
public fn read(borrow this) -> CellRef<T>
```

Shared access until the guard is dropped; panics while a `write` guard is live.

### RefCell.tryRead

```ceesafe
@neverPanics
public fn tryRead(borrow this) -> CellRef<T>?
```

As read, or null while a `write` guard is live.

### RefCell.write

```ceesafe
public fn write(borrow this) -> CellRefMut<T>
```

Exclusive access until the guard is dropped; panics while any guard is live.

### RefCell.tryWrite

```ceesafe
@neverPanics
public fn tryWrite(borrow this) -> CellRefMut<T>?
```

As write, or null while any guard is live.

### RefCell.replace

```ceesafe
public fn replace(borrow this, value: T) -> T
```

Stores `value` and returns the old contents, moved out before the return: their drop runs in the caller, with
no guard live. Panics while any guard is live.
Safety: no guard is live, so no reference to the contents is; the old value is read out before the write.

### RefCell.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> borrow mut T
```

The contents, for as long as the cell is borrowed exclusively: no guard can be live.

### RefCell.intoInner

```ceesafe
@neverPanics
public fn intoInner(this) -> T
```

The contents, the cell consumed.

## struct RefCellTaking

```ceesafe
public struct RefCellTaking<T>
```

`RefCell.take` on a `RefCell<T?>` (§41.3): the contents, leaving null.

### RefCellTaking.take

```ceesafe
public fn take(cell: borrow RefCell<T?>) -> T?
```

Panics while any guard is live, as replace.

## struct CellRef

```ceesafe
public struct CellRef<region r, T> {
    drop { … }
}
```

A `read` guard of a RefCell (§41.3): `data()` lends the contents shared; dropping it gives the access back.

### CellRef.data

```ceesafe
@neverPanics
public fn data(borrow this) -> borrow T
```

The contents, for as long as the guard is borrowed.

## struct CellRefMut

```ceesafe
public struct CellRefMut<region r, T> {
    drop { … }
}
```

A `write` guard of a RefCell (§41.3): `data()` lends the contents exclusively; dropping it gives the access back.

### CellRefMut.data

```ceesafe
@neverPanics
public fn data(borrow mut this) -> borrow mut T
```

The contents, for as long as the guard is borrowed exclusively.
Safety: the guard set the state to -1, so no other guard is live and none can be made while it is; the loan
ends before the guard's drop gives the access back (a RawCell's contents may change while the cell is
shared, type-system.md §41.1).

## struct OnceCell

```ceesafe
public struct OnceCell<T>
```

A value written at most once through a shared reference (§41.4, ADR 0096): empty at first, then full for as long
as the cell is shared, lending `borrow T`. `getOrInit` fills an empty cell from its initialiser; `set` fills it
with a value. A full cell changes only through an exclusive borrow (`take`, `getMut`), when no reference to the
contents can be live. The state is one byte: 0 empty, 1 the initialiser is running, 2 full.

### OnceCell.create

```ceesafe
@neverPanics
public fn create() -> OnceCell<T>
```

An empty cell.

### OnceCell.get

```ceesafe
@neverPanics
public fn get(borrow this) -> borrow T?
```

The value, or null while the cell is empty.

### OnceCell.getOrInit

```ceesafe
public fn getOrInit(borrow this, init: borrow mut fn() -> T) -> borrow(this) T
```

The value; an empty cell runs `init` and stores its result first. Panics if `init` asks this cell for its
value ("cell initialised recursively").
Safety: the state is 0, so no reference to the contents has been lent and `init` cannot get one (a nested
call panics); the old contents are null and need no drop.

### OnceCell.tryInit

```ceesafe
public fn tryInit<E>(borrow this, init: borrow mut fn() -> Result<T, E>) -> Result<void, E>
```

Fills an empty cell from an initialiser that can fail: on `Err` the cell stays empty and the error is
returned. A full cell is left as it is, and `init` does not run. `get` or `getOrInit` then lends the value.
Panics as getOrInit.
Safety: as getOrInit.

### OnceCell.set

```ceesafe
@neverPanics
public fn set(borrow this, value: T) -> Result<void, T>
```

Stores `value` in an empty cell. A cell that is full, or whose initialiser is running, gives the value back.
Safety: as getOrInit.

### OnceCell.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> (borrow mut T)?
```

The value, for as long as the cell is borrowed exclusively; null while the cell is empty.

### OnceCell.take

```ceesafe
@neverPanics
public fn take(borrow mut this) -> T?
```

The value, leaving the cell empty: no reference to it can be live while the cell is borrowed exclusively.
Safety: the contents are read out and null written in their place, so they have one owner.

### OnceCell.intoInner

```ceesafe
@neverPanics
public fn intoInner(this) -> T?
```

The value, the cell consumed.

## struct Chain

```ceesafe
public struct Chain<T, I: Iterator<T>>
```

An iterator's values, with the adapters that make another chain of them and the consumers that run it (ADR 0264).
A chain is lazy: nothing runs until a consumer or a `for` asks for values. Its closures are borrowed, so a chain
lives in the statement or block that makes it.

### Chain.of

```ceesafe
@neverPanics
public fn of(it: I) -> Chain<T, I>
```

A chain over any iterator: `Chain.of(text.split(","))`.

### Chain.map

```ceesafe
@neverPanics
public fn map<region r, U>(this, f: borrow(r) fn(T) -> U) -> Chain<U, Mapped<r, T, U, I>>
```

`f(x)` for each value.

### Chain.take

```ceesafe
@neverPanics
public fn take(this, n: usize) -> Chain<T, Taken<T, I>>
```

The first `n` values.

### Chain.skip

```ceesafe
@neverPanics
public fn skip(this, n: usize) -> Chain<T, Skipped<T, I>>
```

The values after the first `n`.

### Chain.enumerate

```ceesafe
@neverPanics
public fn enumerate(this) -> Chain<Indexed<T>, Enumerated<T, I>>
```

Each value with its position, from 0.

### Chain.zip

```ceesafe
@neverPanics
public fn zip<U, J: Iterator<U>>(this, other: J) -> Chain<Paired<T, U>, Zipped<T, U, I, J>>
```

Each value with the value of `other` in the same position, until either ends.

### Chain.collect

```ceesafe
@neverPanics
public fn collect(this) -> Result<Vector<T>, AllocError>
```

The values, in a new vector.

### Chain.count

```ceesafe
public fn count(this) -> usize
```

How many values there are.

### Chain.fold

```ceesafe
public fn fold<A: Send>(this, init: A, f: borrow mut fn(A, T) -> A) -> A
```

`f(…f(f(init, x0), x1)…, xn)`: the values folded into one, left to right.

### Chain.forEach

```ceesafe
public fn forEach(this, f: borrow mut fn(T) -> void)
```

Calls `f` on each value, in order.

### Chain.next

```ceesafe
@neverPanics
fn next(borrow mut this) -> T?
```

### Chain.filter

```ceesafe
@neverPanics
public fn filter<region r>(this, keep: borrow(r) fn(T) -> bool) -> Chain<T, Filtered<r, T, I>>
```

The values that pass `keep`.

### Chain.takeWhile

```ceesafe
@neverPanics
public fn takeWhile<region r>(this, keep: borrow(r) fn(T) -> bool) -> Chain<T, TakenWhile<r, T, I>>
```

The values until the first that fails `keep`.

### Chain.skipWhile

```ceesafe
@neverPanics
public fn skipWhile<region r>(this, skip: borrow(r) fn(T) -> bool) -> Chain<T, SkippedWhile<r, T, I>>
```

The values from the first that fails `skip` on.

### Chain.any

```ceesafe
public fn any(this, test: borrow mut fn(T) -> bool) -> bool
```

Whether a value passes `test`, stopping at the first that does.

### Chain.all

```ceesafe
public fn all(this, test: borrow mut fn(T) -> bool) -> bool
```

Whether every value passes `test`, stopping at the first that does not.

### Chain.find

```ceesafe
public fn find(this, test: borrow mut fn(T) -> bool) -> T?
```

The first value that passes `test`, or null.

### Chain.position

```ceesafe
public fn position(this, test: borrow mut fn(T) -> bool) -> usize?
```

The position of the first value that passes `test`, or null.

### Chain.sum

```ceesafe
@neverPanics
public fn sum(this) -> T
```

The values added, left to right, from zero: `zero()` for an empty chain. An integer sum that overflows panics,
as `+` does.

### Chain.min

```ceesafe
@neverPanics
public fn min(this) -> T?
```

The first of the smallest values, or null for an empty chain.

### Chain.max

```ceesafe
@neverPanics
public fn max(this) -> T?
```

The first of the largest values, or null for an empty chain.

Implements `Iterator<T>`.

## interface Number

```ceesafe
public interface Number<T> {
    fn zero() -> T;
    fn plus(this, other: T) -> T;
    fn less(this, other: T) -> bool;
}
```

What `sum`, `min` and `max` need of a chain's values (ADR 0269): lib/core's number types are numbers, and a
program may make a type of its own one.

## struct Indexed

```ceesafe
public struct Indexed<T> {
    public index: usize;
    public value: T;
}
```

A value and its position in a chain (`enumerate`).

## struct Paired

```ceesafe
public struct Paired<A, B> {
    public first: A;
    public second: B;
}
```

Two values in the same position of two chains (`zip`).

## struct Mapped

```ceesafe
public struct Mapped<region r, T, U, I: Iterator<T>>
```

`map`'s stage.

### Mapped.next

```ceesafe
fn next(borrow mut this) -> U?
```

Implements `Iterator<U>`.

## struct Filtered

```ceesafe
public struct Filtered<region r, T: Copy, I: Iterator<T>>
```

`filter`'s stage.

### Filtered.next

```ceesafe
fn next(borrow mut this) -> T?
```

Implements `Iterator<T>`.

## struct Taken

```ceesafe
public struct Taken<T, I: Iterator<T>>
```

`take`'s stage.

### Taken.next

```ceesafe
fn next(borrow mut this) -> T?
```

Implements `Iterator<T>`.

## struct Skipped

```ceesafe
public struct Skipped<T, I: Iterator<T>>
```

`skip`'s stage.

### Skipped.next

```ceesafe
fn next(borrow mut this) -> T?
```

Implements `Iterator<T>`.

## struct TakenWhile

```ceesafe
public struct TakenWhile<region r, T: Copy, I: Iterator<T>>
```

`takeWhile`'s stage.

### TakenWhile.next

```ceesafe
fn next(borrow mut this) -> T?
```

Implements `Iterator<T>`.

## struct SkippedWhile

```ceesafe
public struct SkippedWhile<region r, T: Copy, I: Iterator<T>>
```

`skipWhile`'s stage.

### SkippedWhile.next

```ceesafe
fn next(borrow mut this) -> T?
```

Implements `Iterator<T>`.

## struct Enumerated

```ceesafe
public struct Enumerated<T, I: Iterator<T>>
```

`enumerate`'s stage.

### Enumerated.next

```ceesafe
fn next(borrow mut this) -> Indexed<T>?
```

Implements `Iterator<Indexed<T>>`.

## struct Zipped

```ceesafe
public struct Zipped<A, B, I: Iterator<A>, J: Iterator<B>>
```

`zip`'s stage.

### Zipped.next

```ceesafe
fn next(borrow mut this) -> Paired<A, B>?
```

Implements `Iterator<Paired<A, B>>`.

## struct SliceItems

```ceesafe
public struct SliceItems<region r, T>
```

A slice's elements, lent one at a time (`s.iter()`).

### SliceItems.next

```ceesafe
fn next(borrow mut this) -> (borrow(r) T)?
```

Implements `Iterator<borrow(r) T>`.

## struct SliceValues

```ceesafe
public struct SliceValues<region r, T: Copy>
```

A slice's elements, copied one at a time (`s.values()`).

### SliceValues.next

```ceesafe
fn next(borrow mut this) -> T?
```

Implements `Iterator<T>`.

## struct SliceIteration

```ceesafe
public struct SliceIteration<region r, T>
```

`s.iter()` is `SliceIteration<T>.iter(s)`: the struct's region ties the chain to the slice; it has no fields and is
never made.

### SliceIteration.iter

```ceesafe
@neverPanics
public fn iter(s: Slice<r, T>) -> Chain<borrow(r) T, SliceItems<r, T>>
```

## struct SliceValueIteration

```ceesafe
public struct SliceValueIteration<region r, T: Copy>
```

`s.values()` is `SliceValueIteration<T>.values(s)`, for Copy elements.

### SliceValueIteration.values

```ceesafe
@neverPanics
public fn values(s: Slice<r, T>) -> Chain<T, SliceValues<r, T>>
```

## struct CStr

```ceesafe
public struct CStr<region r>
```

A view of UTF-8 text with a NUL byte after its end, valid for region `r` as a `StringView<r>` is: what a C
function taking a `const char *` needs. Copy; a field of this type needs a region parameter, as a view's does.

### CStr.fromBytesWithNul

```ceesafe
@neverPanics(trusted)
public fn fromBytesWithNul(b: Slice<r, u8>) -> CStr<r>?
```

Bytes ending in a NUL that is their only one, as valid UTF-8 text before it; else null.
Never panics: `b` is not empty where its last byte is left out.

### CStr.fromPtr

```ceesafe
public unsafe fn fromPtr(p: *CChar) -> CStr<r>?
```

The C string at `p` (ADR 0122): the bytes up to its first NUL, counted here, when they are UTF-8 text; else
null. A null `p` gives null too.
Safety: `p` is null, or points to bytes that end in a NUL and that are neither changed nor freed while the
result, or a view taken from it, is used.

### CStr.ptr

```ceesafe
@neverPanics
public fn ptr(borrow this) -> *CChar
```

The address of the first byte, for C: the text is followed by its NUL.

### CStr.view

```ceesafe
@neverPanics
public fn view(borrow this) -> StringView<r>
```

The text, without the NUL.

### CStr.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

The text's length in bytes, without the NUL.

### CStr.bytesWithNul

```ceesafe
@neverPanics
public fn bytesWithNul(borrow this) -> Slice<r, u8>
```

The text and its NUL: `length + 1` bytes.

## interface TextSink

```ceesafe
public interface TextSink {
    fn put(borrow mut this, text: StringView);
}
```

Where formatted text goes. A sink keeps the first failure and takes no more text after it.

## interface Display

```ceesafe
public interface Display {
    fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec);
    fn toString(borrow this) -> Result<String, AllocError> => String.format("{}", this);
}
```

A value that can be shown as text: `{}` in a `format` template. `spec` is what the hole asked for (width, fill,
alignment, precision, radix); a type may honour it or ignore it.

## struct FormatSpec

```ceesafe
public struct FormatSpec {
    public width: u32;
    public fill: u32;
    public align: u8;
    public precision: i32;
    public radix: u8;
    public upper: bool;
    public zeros: bool;
    public character: bool;
}
```

What a hole of a `format` template asked for: `{:*>8.2}` is fill `*`, alignment right, width 8, precision 2. The
checker makes one for each hole; `FormatSpec.plain()` is `{}`.

### FormatSpec.plain

```ceesafe
@neverPanics
public fn plain() -> FormatSpec
```

`{}`: nothing asked.

### FormatSpec.of

```ceesafe
@neverPanics
public fn of(
    width: u32,
    fill: u32,
    align: u8,
    precision: i32,
    radix: u8,
    upper: bool,
    zeros: bool,
    character: bool,
) -> FormatSpec
```

Every part given: the spec the checker makes for a hole that asks for something (ADR 0350 §2.5).

## struct Show

```ceesafe
public struct Show
```

Padding and the numbers' digits, for `Display`'s implementations: static functions; the struct is never made.

### Show.characters

```ceesafe
@neverPanics
public fn characters(bytes: Slice<u8>) -> u32
```

The number of Unicode scalar values in UTF-8 `bytes`: the bytes that do not continue a character. `u32`'s
maximum for more than that.

### Show.encode

```ceesafe
public fn encode(c: u32, into: SliceMut<u8>) -> usize
```

The UTF-8 of `c` (U+FFFD for a value that is no Unicode scalar value) into `into`: how many bytes.

### Show.padded

```ceesafe
@neverPanics
public fn padded<S: TextSink>(
    out: borrow mut S,
    sign: StringView,
    text: StringView,
    spec: FormatSpec,
    numeric: bool,
)
```

`text`, padded to `spec.width` with `spec.fill`; `numeric` says which side it goes to by default (numbers to
the right, text to the left). `sign` is a "-" or "" written before zeros (`{:08}`).

### Show.text

```ceesafe
@neverPanics
public fn text<S: TextSink>(out: borrow mut S, text: StringView, spec: FormatSpec)
```

A text, padded to the hole's width: how a `format` shows a `StringView` or `ByteStringView`, which cannot
implement `Display` (a `borrow` of a view would be a reference to a reference; ADR 0350, amendment). A
program's own `Display` shows a view field this way.

### Show.bytes

```ceesafe
@neverPanics
public fn bytes<S: TextSink>(out: borrow mut S, shown: ByteStringView, spec: FormatSpec)
```

A byte string's text: its UTF-8, each ill-formed part as U+FFFD (as `toUtf8Lossy`), padded to the hole's width,
without allocating.

### Show.finished

```ceesafe
@neverPanics
public fn finished<V, F>(status: Result<void, F>, value: V) -> Result<V, F>
```

`String.format`'s value (ADR 0350 §2.5): `value` once the run ended well, else the run's error.

### Show.optionalText

```ceesafe
@neverPanics
public fn optionalText<S: TextSink>(out: borrow mut S, text: StringView?, spec: FormatSpec)
```

An optional text: `null` when there is none.

### Show.optional

```ceesafe
@neverPanics
public fn optional<T: Display, S: TextSink>(out: borrow mut S, value: borrow (T?), spec: FormatSpec)
```

An optional value: its `display`, or `null` padded as a text when there is none.

### Show.float

```ceesafe
@neverPanics(trusted)
public fn float<S: TextSink>(out: borrow mut S, bits: u64, width: u32, spec: FormatSpec)
```

A float with IEEE bits `bits` (`width` 32, or 64 for any other): its shortest digits (type-system.md §35.7), or
with `spec.precision` that many digits after the point, rounded half to even on the exact value.
Safety: the runtime writes at most 32 bytes (CEE_FLOAT_CHARS), the array's length, during the call only.

Never panics: the runtime writes at most 32 bytes. A finite float is m·2^e with m below 2^53 and e from -1074 to
971, so its exact value has at most 1,075 decimal digits: `d` and `text` have room for them, a carry, the zeros
before the point and the point, and no product passes 2^35.

### Show.integer

```ceesafe
@neverPanics(trusted)
public fn integer<S: TextSink>(out: borrow mut S, magnitude: u64, negative: bool, spec: FormatSpec)
```

An unsigned magnitude in `spec.radix` (a `-` first when `negative`), padded: an integer's `display`. A radix
that is not from 2 to 36, which no hole gives and has no digits here, is taken as 10.
Never panics: `encode` writes at most 4 bytes, which `bytes` has; the radix is from 2 to 36, so a u64 has at
most 64 digits, each below 36.

## interface FormatTarget

```ceesafe
public interface FormatTarget<E> {
    fn put(borrow mut this, text: StringView) -> Result<void, E>;
}
```

A destination of formatted text: each piece appended, or the destination's own error.

## struct FormatRun

```ceesafe
public struct FormatRun<region r, T: FormatTarget<E>, E: Copy>
```

One `format` in progress over a destination: a `TextSink` that keeps the first error and appends nothing after
it, as ADR 0217's appenders keep `failed`.

### FormatRun.start

```ceesafe
@neverPanics
public fn start(dest: borrow mut(r) T) -> FormatRun<r, T, E>
```

A run over `dest`.

### FormatRun.end

```ceesafe
@neverPanics
public fn end(this) -> Result<void, E>
```

The first error, or `Ok()`.

### FormatRun.put

```ceesafe
@neverPanics
fn put(borrow mut this, text: StringView)
```

Implements `TextSink`.

## struct WriterTarget

```ceesafe
public struct WriterTarget<region r, W: Writer>
```

One `format` into a `Writer` (ADR 0349): the text gathered in 256 bytes on the stack, written when they are full
and at the end, so a `format` makes one `write` for each 256 bytes, not one for each piece (ADR 0350 §2.4). The
first error is kept and nothing is written after it.

### WriterTarget.over

```ceesafe
@neverPanics
public fn over(writer: borrow mut(r) W) -> WriterTarget<r, W>
```

A run over `writer`.

### WriterTarget.end

```ceesafe
@neverPanics
public fn end(borrow mut this) -> Result<void, IoError>
```

Writes what is gathered: the first error, or `Ok()`.

### WriterTarget.put

```ceesafe
@neverPanics(trusted)
fn put(borrow mut this, text: StringView)
```

Never panics: `used` is at most 256, and what is copied after it is no longer than the room left: `drain` sets
it to 0 where the two would pass 256 and the run has not failed.

Implements `TextSink`.

## struct SinkRun

```ceesafe
public struct SinkRun<region r, S: TextSink>
```

One `format` into a `TextSink` (ADR 0350 §2.4): a `TextWriter`, which never fails (it cuts, and `truncated()`
says so), or a program's own sink. The `format` is then a `void` statement.

### SinkRun.start

```ceesafe
@neverPanics
public fn start(sink: borrow mut(r) S) -> SinkRun<r, S>
```

A run over `sink`.

### SinkRun.end

```ceesafe
@neverPanics
public fn end(this)
```

The end of the run: nothing is held.

### SinkRun.put

```ceesafe
@neverPanics
fn put(borrow mut this, text: StringView)
```

Implements `TextSink`.

## struct Interpolation

```ceesafe
public struct Interpolation<region r>
```

An interpolated string, `$"User: {name}, age: {age}"` (ADR 0352): its text and the values its holes name, shown
when it is displayed and never kept. The checker makes one from the literal with `of`, over a closure that writes the
text into a `TextOut`; the closure borrows the values, so nothing is allocated and the value lives no longer than
they do.

### Interpolation.of

```ceesafe
@neverPanics
public fn of(show: borrow(r) fn(borrow mut TextOut)) -> Interpolation<r>
```

The interpolation `show` writes (made by the checker for a `$"…"`).

### Interpolation.display

```ceesafe
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

The text; a width pads it as a text (to the left unless the hole says otherwise), and the rest of a spec does
not apply to it.

Implements `Display`.

## struct TextOut

```ceesafe
public struct TextOut<region r>
```

The sink an interpolated string's text is written into: each piece goes to `write`, which passes it on to the sink
that shows the string. Generic code writes into it as into any `TextSink`.

### TextOut.over

```ceesafe
@neverPanics
public fn over(write: borrow mut(r) fn(StringView)) -> TextOut<r>
```

A sink that gives each piece of text to `write`.

### TextOut.put

```ceesafe
fn put(borrow mut this, text: StringView)
```

Implements `TextSink`.

## interface DerivedEqual

```ceesafe
public interface DerivedEqual<T> {
    fn derivedEqual(borrow this, other: borrow T) -> bool;
}
```

The equality `@derive(Equal)` gives a struct or enum: `a == b` on the type calls `a.derivedEqual(b)`, and `a != b`
negates it. Only the compiler and lib/core implement it: lib/core for the built-in types, each as the `==` the type
already has (ADR 0456 §2.2). An `impl` written elsewhere is N0290, so `==` keeps one meaning (language-spec.md §6).

## struct DerivedEqualElements

```ceesafe
public struct DerivedEqualElements<T: DerivedEqual<T>>
```

`==` on slices, arrays and vectors of a type with `DerivedEqual` (ADR 0087 §2.3, ADR 0456): the same length, and
each element equal to the other's, in order. The compiler calls it for `a == b`; a program has no need to.

### DerivedEqualElements.equal

```ceesafe
@neverPanics
public fn equal(a: Slice<T>, b: Slice<T>) -> bool
```

Whether `a` and `b` have the same length and equal elements.

## struct TextWriter

```ceesafe
public struct TextWriter<region r>
```

A writer of text into a caller's byte buffer, as C's `snprintf` writes: what does not fit is cut off, the text is
always zero-terminated in a buffer of at least one byte (so `cText` can be handed to C), and `wanted` counts every
byte asked for, as `snprintf`'s result does, so a caller can tell that the text was cut.

### TextWriter.create

```ceesafe
@neverPanics
public fn create(buffer: SliceMut<r, u8>) -> TextWriter<r>
```

A writer at the start of `buffer`, which it empties (a zero first byte, if it has one).

### TextWriter.byte

```ceesafe
@neverPanics(trusted)
public fn byte(borrow mut this, b: u8)
```

Appends one byte.
Never panics: `used` is below the length where it is an index, and `used` + 1 is too: that is compared first.

### TextWriter.bytes

```ceesafe
@neverPanics
public fn bytes(borrow mut this, data: Slice<u8>)
```

Appends bytes.

### TextWriter.text

```ceesafe
@neverPanics
public fn text(borrow mut this, s: StringView)
```

Appends text.

### TextWriter.decimal

```ceesafe
@neverPanics(trusted)
public fn decimal(borrow mut this, value: u64)
```

Appends an unsigned integer in decimal.
Never panics: a u64 has at most 20 decimal digits.

### TextWriter.signed

```ceesafe
@neverPanics
public fn signed(borrow mut this, value: i64)
```

Appends a signed integer in decimal, with a `-` if it is negative.

### TextWriter.hex

```ceesafe
@neverPanics(trusted)
public fn hex(borrow mut this, value: u64, width: u32)
```

Appends an unsigned integer in lowercase hexadecimal, with at least `width` digits (zeros before it), as
`%0*llx`; no `0x`.
Never panics: a u64 has at most 16 hexadecimal digits.

### TextWriter.written

```ceesafe
@neverPanics(trusted)
public fn written(borrow this) -> Slice<u8>
```

The bytes written, without the terminating zero.
Never panics: `used` is at most the buffer's length: `byte` alone moves it, over a byte that is there.

### TextWriter.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

How many bytes were written (at most the buffer's length less one).

### TextWriter.wanted

```ceesafe
@neverPanics
public fn wanted(borrow this) -> usize
```

How many bytes were asked for: more than `length()` when the text was cut, as `snprintf`'s result.

### TextWriter.truncated

```ceesafe
@neverPanics
public fn truncated(borrow this) -> bool
```

Whether some text did not fit.

### TextWriter.cText

```ceesafe
@neverPanics
public fn cText(borrow this) -> *CChar
```

The text as a zero-terminated C string, valid while the writer's buffer is. An empty buffer, which can hold no
terminator, gives an empty string that is not in it.

### TextWriter.put

```ceesafe
@neverPanics
fn put(borrow mut this, text: StringView)
```

Implements `TextSink`.

## enum TextAlign

```ceesafe
public enum TextAlign {
    Left,
    Right,
    Center,
}
```

Where `appendPadded` puts text in a wider field (ADR 0087 §2.9): Rust's `{:<w}`, `{:>w}` and `{:^w}`. A centred
text's extra fill character goes after it.

## struct Formatted

```ceesafe
public struct Formatted
```

The formatting helpers of `String` and `VectorBytes` (ADR 0087 §2.9): what Rust's `{:x}`, `{:08X}`, `{:o}`,
`{:.3}` and `{:>8}` write. Each appends to a byte vector; static functions, the struct is never made.

### Formatted.hex

```ceesafe
@neverPanics(trusted)
public fn hex(out: borrow mut Vector<u8>, value: u64, minWidth: u32, upper: bool) -> Result<void, AllocError>
```

`value` in hexadecimal, at least `minWidth` digits (zeros before it), uppercase when `upper`; no `0x`.
Never panics: a u64 has at most 16 hexadecimal digits.

### Formatted.octal

```ceesafe
@neverPanics(trusted)
public fn octal(out: borrow mut Vector<u8>, value: u64) -> Result<void, AllocError>
```

`value` in octal; no `0o`.
Never panics: a u64 has at most 22 octal digits.

### Formatted.fixed

```ceesafe
@neverPanics(trusted)
public fn fixed(out: borrow mut Vector<u8>, value: f64, digits: u32) -> Result<void, AllocError>
```

`value` in decimal with exactly `digits` digits after the point (none, and no point, for 0), rounded half to
even on its exact binary value, as Rust's `{:.N}` and C's `%.Nf` round; `NaN`, `inf` and `-inf` as Rust writes
them. A negative zero keeps its sign.
Never panics: a finite f64 is m·2^e with m below 2^53 and e from -1074 to 971, so its exact value has at most
1,075 decimal digits: `d` has room for them, a carry and the zeros before the point, and no product passes 2^35.

### Formatted.padded

```ceesafe
public fn padded(
    out: borrow mut Vector<u8>,
    text: StringView,
    width: usize,
    align: TextAlign,
    fill: u32,
) -> Result<void, AllocError>
```

`text` in a field of `width` characters (Unicode scalar values, as Rust counts them), filled with the
character `fill` on the side `align` leaves; text at least as wide is appended as it is.

## interface AppendFormatted

```ceesafe
public interface AppendFormatted {
    fn appendHex(borrow mut this, value: u64, minWidth: u32, upper: bool) -> Result<void, AllocError>;
    fn appendOctal(borrow mut this, value: u64) -> Result<void, AllocError>;
    fn appendFixed(borrow mut this, value: f64, digits: u32) -> Result<void, AllocError>;
    fn appendPadded(
        borrow mut this,
        text: StringView,
        width: usize,
        align: TextAlign,
        fill: u32,
    ) -> Result<void, AllocError>;
}
```

`s.appendHex(…)` and the other helpers (ADR 0087 §2.9), through `Formatted`: implemented here for a `Vector<u8>`,
and in lib/std for a `String`. Each appends ASCII, or for `appendPadded` the text and its fill, so a string stays
UTF-8.

## interface AppendDecimal

```ceesafe
public interface AppendDecimal {
    fn appendNumber(borrow mut this, value: i64) -> Result<void, AllocError>;
    fn appendUnsigned(borrow mut this, value: u64) -> Result<void, AllocError>;
}
```

`v.appendNumber(n)` and `v.appendUnsigned(n)` (ADR 0237 §2.2): decimal digits added to a `Vector<u8>`, as a
`ByteString`'s methods of those names add them. (A `String`'s built-in `appendNumber` takes any number.)

## interface AppendText

```ceesafe
public interface AppendText {
    fn appendChar(borrow mut this, c: u32) -> Result<bool, AllocError>;
    fn appendUtf8(borrow mut this, bytes: Slice<u8>) -> Result<bool, AllocError>;
}
```

`s.appendChar(c)` and `s.appendUtf8(bytes)` (ADR 0138 §6): text added a character, or a run of bytes, at a time.
Implemented here for a `Vector<u8>`, and in lib/std for a `String`, which stays UTF-8: a character is encoded
straight in, and bytes are checked once, with no copy before they are appended.

## interface Reader

```ceesafe
public interface Reader {
    fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>;
    fn readExact(borrow mut this, into: SliceMut<u8>) -> Result<bool, IoError> {
        var done: usize = 0;
        while (done < into.length) {
            let n = this.read(mut into[done..])?;
            if (n == 0) {
                return Ok(false);
            }
            done = done + n;
        }
        return Ok(true);
    }
    fn readToEnd(borrow mut this, out: borrow mut Vector<u8>) -> Result<usize, IoError> {
        var buffer: [u8; 4096] = [0; 4096];
        var total: usize = 0;
        loop {
            let n = this.read(mut buffer[..])?;
            if (n == 0) {
                return Ok(total);
            }
            let chunk = buffer[..n];
            if (out.extend(chunk).isErr()) {
                return Err(IoError.OutOfMemory);
            }
            total = total + n;
        }
    }
}
```

A source of bytes: a file, standard input, a pipe, a socket, a slice.

## interface Writer

```ceesafe
public interface Writer {
    fn write(borrow mut this, bytes: Slice<u8>) -> Result<void, IoError>;
    fn flush(borrow mut this) -> Result<void, IoError> => Ok();
}
```

A sink of bytes: a file, standard output or error, a pipe, a socket, a vector.

## struct SliceReader

```ceesafe
public struct SliceReader<region r>
```

A `Reader` over a borrowed slice: each `read` takes the next bytes, and the end of the slice is the end of the
stream.

### SliceReader.of

```ceesafe
@neverPanics
public fn of(bytes: Slice<r, u8>) -> SliceReader<r>
```

A reader of `bytes`, from the first.

### SliceReader.remaining

```ceesafe
@neverPanics(trusted)
public fn remaining(borrow this) -> Slice<r, u8>
```

The bytes not yet read.
Never panics: `at` counts bytes that were read, so it is at most the length.

### SliceReader.read

```ceesafe
@neverPanics(trusted)
fn read(borrow mut this, into: SliceMut<u8>) -> Result<usize, IoError>
```

Never panics: `at` counts bytes that were read, so it is at most the length, and `n` is at most both lengths.

Implements `Reader`.

## struct Streams

```ceesafe
public struct Streams
```

Moving bytes between streams: static functions; the struct has no fields and is never made.

### Streams.copy

```ceesafe
public fn copy<R: Reader, W: Writer>(from: borrow mut R, to: borrow mut W) -> Result<u64, IoError>
```

Copies `from` to `to` until `from` ends, through an 8 KiB buffer on the stack: the bytes copied. Nothing is
flushed. On an error, what was copied before stays written.

## enum PanicKind

```ceesafe
public enum PanicKind {
    Overflow,
    DivideByZero,
    Shift,
    Unreachable,
    Index,
    Slice,
    Unwrap,
    Scratch,
    UnwrapNull,
    StringBoundary,
    ForeignEnum,
    Length,
    FloatRange,
    Explicit,
    Poisoned,
    Overran,
    Other,
}
```

What kind of panic it was: the runtime's kinds (type-system.md §14.5).

## struct TaskCrash

```ceesafe
public struct TaskCrash {
    public task: u64;
    public leakedBytes: u64;
}
```

An isolated child of a task set that trapped and ended alone (`set.spawnIsolated`): what the set's watcher is
sent.

### TaskCrash.kind

```ceesafe
@neverPanics
public fn kind(borrow this) -> PanicKind
```

The panic's kind.

## struct Critical

```ceesafe
@noncopy
public struct Critical {
    drop { … }
}
```

A critical section: while this value lives in a task of an isolated unit, a trap in that unit ends the process,
as a trap outside one does.

```
{
    let critical = Critical.enter();
    table.word(slot).store(key);        // two steps that must both happen
    table.word(slot + 1).store(value);
}
```

An isolated task that traps leaves what it shared as it was at the trap. A lock it held is poisoned; state it
was changing without one (several atomics that must agree, words of shared memory, anything reached through
`unsafe`) has no such mark, and this is how the code that changes it says so. Outside an isolated task it does
nothing.

### Critical.enter

```ceesafe
@neverPanics
public fn enter() -> Critical
```

Enters a critical section, left when the value is dropped.
Safety: the runtime only counts.

## enum RunBound

```ceesafe
public enum RunBound {
    Count,
    Panic,
}
```

What `Async.runBound(ms, mode)` does to a task in no isolated unit that runs past the bound (ADR 0186 §2.4). A task
of an isolated unit is always ended, with `PanicKind.Overran`, as a trap would end it.

## struct AsyncBound

```ceesafe
public struct AsyncBound
```

What `Async.runBound` and `Async.overruns` call (type-system.md §40.11, ADR 0186).

### AsyncBound.runBound

```ceesafe
@neverPanics
public fn runBound(ms: u64, mode: RunBound) -> bool
```

The program's bound: how long one resume of a task may run without waiting, in milliseconds; 0 is none. False
in a build without polls (one not built with `--cflag -DCEE_POLLS=1`), where nothing would see the bound.
Safety: the runtime records the numbers and starts its monitor thread.

### AsyncBound.overruns

```ceesafe
@neverPanics
public fn overruns() -> u64
```

How many tasks ran past their bound, ended or not.
Safety: the runtime only reads its count.

### AsyncBound.runSlice

```ceesafe
@neverPanics
public fn runSlice(ms: u64) -> bool
```

The slice (ADR 0189): how long one resume of a task of an isolated unit may run before it is paused at its next
poll and the executor's other tasks run, in milliseconds; 0 (the default) is none. With a bound as well, the
bound counts the time one resume ran over its slices (ADR 0193). False, and nothing changes, in a build without polls or on a target
without stack switching (32-bit, freestanding); the interpreter takes it and pauses nothing. A task is also
paused before its slice ends once its thread has I/O to serve (ADR 0203), except on Windows.
Safety: the runtime records the number and starts its monitor thread.

### AsyncBound.pauses

```ceesafe
@neverPanics
public fn pauses() -> u64
```

How many times a task has been paused past its slice.
Safety: the runtime only reads its count.

## interface Iterator

```ceesafe
public interface Iterator<T> {
    fn next(borrow mut this) -> T?;
}
```

A source of values, one at a time: `next()` gives each, then null. `for (x in e)` calls it on a struct that has such
a method (the shape is enough, ADR 0074 §2.8), on a type parameter bounded by `Iterator<T>`, and on a
`borrow mut dyn Iterator<T>` or a `Box<dyn Iterator<T>>` (type-system.md §16.4). The item is a parameter, so callers
fix it directly (`I: Iterator<u8>`) and `dyn Iterator<T>` has a table.

## struct Location

```ceesafe
@derive(Equal)
@threadSafe
public struct Location
```

A place in a package's source: a file, a line and a column, `src/console/kernel.cee:12:5`. The file is the path
relative to its package's root, with `/` separators; a dependency's starts with its package's name
(`httpserver/src/router.cee`), so a program built from the same sources has the same locations wherever it was
checked out. Lines and columns count from 1, columns as diagnostics count them (UTF-16 code units).
Copy, `Send` and `Share` (its text is static); `==` compares the three parts.

### Location.here

```ceesafe
@neverPanics
public fn here() -> Location
```

The location of this call, folded to a constant: the start of `Location.here()` itself.

### Location.caller

```ceesafe
@neverPanics
public fn caller() -> Location
```

In a `@tracksCaller` function, the location of the call that invoked it; a call from another `@tracksCaller`
function passes that one's caller on. Anywhere else it is N0290, with a fix that adds the attribute.

### Location.file

```ceesafe
@neverPanics
public fn file(this) -> StringView<static>
```

The file: its path in its package (`src/console/kernel.cee`), or a dependency's with its package's name first.

### Location.line

```ceesafe
@neverPanics
public fn line(this) -> u32
```

The line, from 1.

### Location.column

```ceesafe
@neverPanics
public fn column(this) -> u32
```

The column, from 1, in UTF-16 code units as diagnostics count them.

### Location.write

```ceesafe
@neverPanics
public fn write(this, w: borrow mut TextWriter)
```

Writes `file:line:column`, as `src/console/kernel.cee:12:5`.

### Location.display

```ceesafe
@neverPanics
fn display<S: TextSink>(borrow this, out: borrow mut S, spec: FormatSpec)
```

Implements `Display`.

## struct Volatile

```ceesafe
@noncopy
public struct Volatile<T: Copy>
```

A cell read and written only by volatile accesses: a hardware register, or memory shared with a device.
Not Copy: a copy would read the register with an ordinary access, once, instead of each time it is used.

### Volatile.read

```ceesafe
@neverPanics
public fn read(borrow this) -> T
```

Safety: `this.value` is a live, aligned `T` (it is a field), and the read is a single volatile access.

### Volatile.write

```ceesafe
@neverPanics
public fn write(borrow mut this, v: T)
```

Safety: as `read`; `borrow mut this` makes the write exclusive.

## struct MmioPtr

```ceesafe
@noncopy
public struct MmioPtr<T>
```

The address of a memory-mapped `T`, typically a `@repr(C)` struct of `Volatile` registers. Not Copy: two
copies would be two owners of the same registers.

### MmioPtr.at

```ceesafe
@neverPanics
public unsafe fn at(address: usize) -> MmioPtr<T>
```

Safety: `address` is mapped, aligned for `T`, and no other `MmioPtr` or reference aliases the registers.

### MmioPtr.get

```ceesafe
@neverPanics
public fn get(borrow this) -> borrow T
```

Safety: `at`'s contract makes `base` a live `T` reached only through this value; the result borrows `this`.

### MmioPtr.getMut

```ceesafe
@neverPanics
public fn getMut(borrow mut this) -> borrow mut T
```

Safety: as `get`; `borrow mut this` makes the access exclusive.

### MmioPtr.address

```ceesafe
@neverPanics
public fn address(borrow this) -> usize
```

The address of the registers, as given to `at`.

## struct NumberParsing

```ceesafe
public struct NumberParsing
```

Parsing integers and floats from bytes: static functions; the struct has no fields and is never made.

### NumberParsing.parseU8

```ceesafe
@neverPanics
public fn parseU8(s: Slice<u8>) -> u8?
```

Decimal text as a `u8`.

### NumberParsing.parseU8Radix

```ceesafe
@neverPanics
public fn parseU8Radix(s: Slice<u8>, radix: u32) -> u8?
```

Text in `radix` (2 to 36; null otherwise) as a `u8`.

### NumberParsing.parseU16

```ceesafe
@neverPanics
public fn parseU16(s: Slice<u8>) -> u16?
```

Decimal text as a `u16`.

### NumberParsing.parseU16Radix

```ceesafe
@neverPanics
public fn parseU16Radix(s: Slice<u8>, radix: u32) -> u16?
```

Text in `radix` (2 to 36; null otherwise) as a `u16`.

### NumberParsing.parseU32

```ceesafe
@neverPanics
public fn parseU32(s: Slice<u8>) -> u32?
```

Decimal text as a `u32`.

### NumberParsing.parseU32Radix

```ceesafe
@neverPanics
public fn parseU32Radix(s: Slice<u8>, radix: u32) -> u32?
```

Text in `radix` (2 to 36; null otherwise) as a `u32`.

### NumberParsing.parseU64

```ceesafe
@neverPanics
public fn parseU64(s: Slice<u8>) -> u64?
```

Decimal text as a `u64`.

### NumberParsing.parseU64Radix

```ceesafe
@neverPanics
public fn parseU64Radix(s: Slice<u8>, radix: u32) -> u64?
```

Text in `radix` (2 to 36; null otherwise) as a `u64`.

### NumberParsing.parseUsize

```ceesafe
@neverPanics
public fn parseUsize(s: Slice<u8>) -> usize?
```

Decimal text as a `usize`.

### NumberParsing.parseUsizeRadix

```ceesafe
@neverPanics
public fn parseUsizeRadix(s: Slice<u8>, radix: u32) -> usize?
```

Text in `radix` (2 to 36; null otherwise) as a `usize`.

### NumberParsing.parseI8

```ceesafe
@neverPanics
public fn parseI8(s: Slice<u8>) -> i8?
```

Decimal text as an `i8`.

### NumberParsing.parseI8Radix

```ceesafe
@neverPanics
public fn parseI8Radix(s: Slice<u8>, radix: u32) -> i8?
```

Text in `radix` (2 to 36; null otherwise) as an `i8`.

### NumberParsing.parseI16

```ceesafe
@neverPanics
public fn parseI16(s: Slice<u8>) -> i16?
```

Decimal text as an `i16`.

### NumberParsing.parseI16Radix

```ceesafe
@neverPanics
public fn parseI16Radix(s: Slice<u8>, radix: u32) -> i16?
```

Text in `radix` (2 to 36; null otherwise) as an `i16`.

### NumberParsing.parseI32

```ceesafe
@neverPanics
public fn parseI32(s: Slice<u8>) -> i32?
```

Decimal text as an `i32`.

### NumberParsing.parseI32Radix

```ceesafe
@neverPanics
public fn parseI32Radix(s: Slice<u8>, radix: u32) -> i32?
```

Text in `radix` (2 to 36; null otherwise) as an `i32`.

### NumberParsing.parseI64

```ceesafe
@neverPanics
public fn parseI64(s: Slice<u8>) -> i64?
```

Decimal text as an `i64`.

### NumberParsing.parseI64Radix

```ceesafe
@neverPanics
public fn parseI64Radix(s: Slice<u8>, radix: u32) -> i64?
```

Text in `radix` (2 to 36; null otherwise) as an `i64`.

### NumberParsing.parseIsize

```ceesafe
@neverPanics
public fn parseIsize(s: Slice<u8>) -> isize?
```

Decimal text as an `isize`.

### NumberParsing.parseIsizeRadix

```ceesafe
@neverPanics
public fn parseIsizeRadix(s: Slice<u8>, radix: u32) -> isize?
```

Text in `radix` (2 to 36; null otherwise) as an `isize`.

### NumberParsing.parseF64

```ceesafe
@neverPanics
public fn parseF64(s: Slice<u8>) -> f64?
```

Text as an `f64`, correctly rounded, or null. `[+-]digits[.digits][(e|E)[+-]digits]` with a digit on at least one
side of the point, or `inf`, `infinity` or `nan` in any case, with an optional sign. Too large is ±infinity.

### NumberParsing.parseF32

```ceesafe
@neverPanics
public fn parseF32(s: Slice<u8>) -> f32?
```

Text as an `f32`, correctly rounded (once: not through an `f64`), or null; the grammar of parseF64.

## interface FloatClass

```ceesafe
public interface FloatClass {
    fn isNaN(this) -> bool;
    fn isInfinite(this) -> bool;
    fn isFinite(this) -> bool;
}
```

What kind of value a float is (ADR 0391 §2.2): tests of its bits, so they need no C library and are there in every
profile. `x.isNaN()`, `x.isInfinite()`, `x.isFinite()` on an `f32` or an `f64`.

## struct OsStringView

```ceesafe
@derive(Equal)
public struct OsStringView<region r>
```

A borrowed name in the system's encoding, valid for region `r` as a `StringView<r>` is. Copy; `==` compares the
bytes. A function that takes one also takes a string literal, a `StringView` or a lent `String` (type-system.md
§22.6). A field of this type needs a region parameter, as a view's does.

### OsStringView.fromText

```ceesafe
@neverPanics
public fn fromText(text: StringView<r>) -> OsStringView<r>
```

The bytes of `text`, as a name: no copy.

### OsStringView.fromBytes

```ceesafe
@neverPanics
public fn fromBytes(bytes: Slice<r, u8>) -> OsStringView<r>
```

`bytes` as a name in the system's encoding: no copy, and no check.

### OsStringView.fromByteString

```ceesafe
@neverPanics
public fn fromByteString(text: ByteStringView<r>) -> OsStringView<r>
```

The bytes of a byte string, as a name: no copy.

### OsStringView.bytes

```ceesafe
@neverPanics
public fn bytes(borrow this) -> Slice<r, u8>
```

The bytes, in the system's encoding.

### OsStringView.toByteStringView

```ceesafe
@neverPanics
public fn toByteStringView(borrow this) -> ByteStringView<r>
```

The bytes as a byte string: no copy.

### OsStringView.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

The length in bytes.

### OsStringView.isEmpty

```ceesafe
@neverPanics
public fn isEmpty(borrow this) -> bool
```

Whether there are no bytes.

### OsStringView.toUtf8

```ceesafe
@neverPanics
public fn toUtf8(borrow this) -> StringView<r>?
```

The name as text, with no copy, when its bytes are UTF-8; null otherwise.

### OsStringView.isUtf8

```ceesafe
@neverPanics
public fn isUtf8(borrow this) -> bool
```

Whether the bytes are UTF-8.

### OsStringView.toUtf8Lossy

```ceesafe
@neverPanics
public fn toUtf8Lossy(borrow this) -> Result<String, AllocError>
```

A new string: each encoded surrogate is one U+FFFD, and every other ill-formed sequence is replaced as
`ByteString.toUtf8Lossy` replaces it. The same on every system.

### OsStringView.isWtf8

```ceesafe
@neverPanics
public fn isWtf8(borrow this) -> bool
```

Whether the bytes are well-formed WTF-8: what a Windows call takes.

### OsStringView.toWide

```ceesafe
@neverPanics(trusted)
public fn toWide(borrow this) -> Result<Vector<u16>?, AllocError>
```

The UTF-16 units of well-formed WTF-8 (Windows' encoding of the name), or null for other bytes.
Never panics: the bytes were found to be well-formed WTF-8, so each sequence `decode` reads is whole.

### OsStringView.toOsString

```ceesafe
@neverPanics
public fn toOsString(borrow this) -> Result<OsString, AllocError>
```

A new `OsString` with a copy of the bytes.

### OsStringView.equals

```ceesafe
@neverPanics
public fn equals(borrow this, other: OsStringView) -> bool
```

Whether the two hold the same bytes (views of two regions).

## struct OsString

```ceesafe
@derive(Equal)
public struct OsString
```

An owned name in the system's encoding (type-system.md §22.6), in a growable buffer. A move type; `==` compares the
bytes.

### OsString.create

```ceesafe
@neverPanics
public fn create() -> OsString
```

An empty name; no allocation.

### OsString.fromBytes

```ceesafe
@neverPanics
public fn fromBytes(bytes: Vector<u8>) -> OsString
```

The bytes of `bytes`, which it takes: no copy, and no check.

### OsString.fromString

```ceesafe
@neverPanics
public fn fromString(text: String) -> OsString
```

The bytes of `text`, which it takes: no copy.

### OsString.fromByteString

```ceesafe
@neverPanics
public fn fromByteString(text: ByteString) -> OsString
```

The bytes of a byte string, which it takes: no copy.

### OsString.copyOf

```ceesafe
@neverPanics
public fn copyOf(bytes: Slice<u8>) -> Result<OsString, AllocError>
```

A new name with a copy of `bytes`: one allocation, none for no bytes.

### OsString.fromText

```ceesafe
@neverPanics
public fn fromText(text: StringView) -> Result<OsString, AllocError>
```

A new name with a copy of `text`'s bytes.

### OsString.fromWide

```ceesafe
@neverPanics
public fn fromWide(units: Slice<u16>) -> Result<OsString, AllocError>
```

The WTF-8 of any UTF-16 units: a pair is the four bytes of its code point, an unpaired surrogate the three bytes
UTF-8 would give its code point. Windows' encoding of a name, on every system.

### OsString.clone

```ceesafe
@neverPanics
public fn clone(borrow this) -> Result<OsString, AllocError>
```

A new name with a copy of the bytes.

### OsString.view

```ceesafe
@neverPanics
public fn view(borrow this) -> OsStringView
```

A view of the name, a loan of it.

### OsString.bytes

```ceesafe
@neverPanics
public fn bytes(borrow this) -> Slice<u8>
```

The bytes, a loan of the name.

### OsString.intoBytes

```ceesafe
@neverPanics
public fn intoBytes(this) -> Vector<u8>
```

The bytes, which the name gives up: no copy.

### OsString.intoByteString

```ceesafe
@neverPanics
public fn intoByteString(this) -> ByteString
```

The bytes as a byte string, which the name gives up: no copy.

### OsString.intoString

```ceesafe
@neverPanics
public fn intoString(this) -> Result<String, OsString>
```

The name as a `String`, which the name gives up, when its bytes are UTF-8: no copy. When they are not, the
name back, unchanged.

### OsString.length

```ceesafe
@neverPanics
public fn length(borrow this) -> usize
```

The length in bytes.

### OsString.isEmpty

```ceesafe
@neverPanics
public fn isEmpty(borrow this) -> bool
```

Whether there are no bytes.

### OsString.toUtf8

```ceesafe
@neverPanics
public fn toUtf8(borrow this) -> StringView?
```

The name as text, with no copy, when its bytes are UTF-8; null otherwise.

### OsString.isUtf8

```ceesafe
@neverPanics
public fn isUtf8(borrow this) -> bool
```

Whether the bytes are UTF-8.

### OsString.toUtf8Lossy

```ceesafe
@neverPanics
public fn toUtf8Lossy(borrow this) -> Result<String, AllocError>
```

As `OsStringView.toUtf8Lossy`.

### OsString.isWtf8

```ceesafe
@neverPanics
public fn isWtf8(borrow this) -> bool
```

Whether the bytes are well-formed WTF-8.

### OsString.append

```ceesafe
@neverPanics
public fn append(borrow mut this, name: OsStringView) -> Result<void, AllocError>
```

Appends `name` (a literal or a `StringView` too); unchanged on failure.

### OsString.appendBytes

```ceesafe
@neverPanics
public fn appendBytes(borrow mut this, bytes: Slice<u8>) -> Result<void, AllocError>
```

Appends bytes; unchanged on failure.

### OsString.appendByte

```ceesafe
@neverPanics
public fn appendByte(borrow mut this, b: u8) -> Result<void, AllocError>
```

Appends one byte.

### OsString.clear

```ceesafe
@neverPanics
public fn clear(borrow mut this)
```

Empties it, keeping its capacity.

## struct ResultMethods

```ceesafe
public struct ResultMethods<T, E>
```

`Result<T, E>`'s methods.

### ResultMethods.isOk

```ceesafe
@neverPanics
public fn isOk(r: borrow Result<T, E>) -> bool
```

Whether `r` is `Ok`.

### ResultMethods.isErr

```ceesafe
@neverPanics
public fn isErr(r: borrow Result<T, E>) -> bool
```

Whether `r` is `Err`.

### ResultMethods.ok

```ceesafe
@neverPanics
public fn ok(r: Result<T, E>) -> T?
```

The `Ok` value, or null; an `Err` value is destroyed.

### ResultMethods.err

```ceesafe
@neverPanics
public fn err(r: Result<T, E>) -> E?
```

The `Err` value, or null; an `Ok` value is destroyed.

## struct ResultMapping

```ceesafe
public struct ResultMapping<T, E>
```

`r.map(f)`, apart from `ResultMethods` so that a `Result<void, E>`, which has no value to map, has the others.

### ResultMapping.map

```ceesafe
@effectsOf(f)
@neverPanics
public fn map<U: Send>(r: Result<T, E>, f: borrow mut fn(T) -> U) -> Result<U, E>
```

`Ok(f(v))` for `Ok(v)`; an `Err` as it is. `U` is `Send`, as any result of a call of a function value is
(type-system.md §25.6): a type that borrows cannot be mapped to.

## struct ResultErrorMapping

```ceesafe
public struct ResultErrorMapping<T, E>
```

`r.mapErr(f)`.

### ResultErrorMapping.mapErr

```ceesafe
@effectsOf(f)
@neverPanics
public fn mapErr<F: Send>(r: Result<T, E>, f: borrow mut fn(E) -> F) -> Result<T, F>
```

`Err(f(e))` for `Err(e)`; an `Ok` as it is. `F` is `Send`, as `map`'s `U` is.

## struct OptionalResults

```ceesafe
public struct OptionalResults<T, E>
```

`o.okOr(e)`: an optional as a `Result`.

### OptionalResults.okOr

```ceesafe
@neverPanics
public fn okOr(o: T?, e: E) -> Result<T, E>
```

`Ok` with the value, or `Err(e)` for null; `e` is destroyed when there is a value.

## struct SliceHalves

```ceesafe
public struct SliceHalves<region r, T> {
    public left: Slice<r, T>;
    public right: Slice<r, T>;
}
```

The two parts of a slice that `splitAt` divides (type-system.md §16.5): the elements before the split, and from it on.

## struct SliceHalvesMut

```ceesafe
public struct SliceHalvesMut<region r, T> {
    public left: SliceMut<r, T>;
    public right: SliceMut<r, T>;
}
```

The two parts of a mutable slice that `splitAtMut` divides: disjoint, so both may be written at once.

## struct SliceSplitting

```ceesafe
public struct SliceSplitting<region r, T>
```

Splitting a slice in two (type-system.md §16.5): `s.splitAt(mid)` is `SliceSplitting<T>.splitAt(s, mid)`. The
struct's region ties the halves to the slice they come from; it has no fields and is never made.

### SliceSplitting.splitAt

```ceesafe
@neverPanics
public fn splitAt(s: Slice<r, T>, mid: usize) -> SliceHalves<r, T>
    requires (mid <= s.length)
```

The elements before `mid`, and from `mid` on; panics if `mid` is past the end.

### SliceSplitting.splitAtMut

```ceesafe
@neverPanics
public fn splitAtMut(s: SliceMut<r, T>, mid: usize) -> SliceHalvesMut<r, T>
    requires (mid <= s.length)
```

As splitAt, for a mutable slice: two mutable slices that do not overlap.
Safety: slicing `s[mid..]` checks `mid` against the length (it panics past the end), so `[0, mid)` and
`[mid, length)` are inside `s` and disjoint, and each is lent for as long as `s` is.

## struct SliceAccess

```ceesafe
public struct SliceAccess<region r, T>
```

Elements and parts of a slice that may not be there, as optionals (type-system.md §16.5, ADR 0439 §2.5): `s.get(i)`
is `SliceAccess<T>.get(s, i)`. The struct's region ties what they give to the slice; it is never made.

### SliceAccess.get

```ceesafe
@neverPanics
public fn get(s: Slice<r, T>, i: usize) -> (borrow(r) T)?
```

The element at `i`, or null past the end.

### SliceAccess.getMut

```ceesafe
@neverPanics
public fn getMut(s: SliceMut<r, T>, i: usize) -> (borrow mut(r) T)?
```

As get, to change the element in place.

### SliceAccess.range

```ceesafe
@neverPanics
public fn range(s: Slice<r, T>, low: usize, high: usize) -> Slice<r, T>?
```

The elements from `low` to before `high`, or null if that is not a range inside the slice.

## struct SliceAlgorithms

```ceesafe
public struct SliceAlgorithms<T>
```

The algorithms over a slice of `T`, as static functions: the struct has no fields and is never made.

### SliceAlgorithms.sortBy

```ceesafe
@effectsOf(cmp)
@neverPanics(trusted)
public fn sortBy(s: SliceMut<T>, cmp: borrow mut fn(borrow T, borrow T) -> i32)
```

Orders `s` so that `cmp` of each element and the next is at most zero, for a consistent `cmp`. Not stable.
An introsort (ADR 0057): quicksort with a median-of-three pivot and a partition without a branch on `cmp`'s
result, the elements equal to an earlier pivot set aside at once, insertion sort for short runs, and heapsort
past a depth of 2·log₂ n, so O(n log n) calls of `cmp` in the worst case. A slice that is one ascending run is
left as it is, and one strictly descending run is reversed. Allocates nothing; the shorter side is sorted
first, so at most 64 ranges wait. An inconsistent `cmp` leaves some permutation of `s`.
Never panics: every index is inside `s` whatever `cmp` answers: a partition's bounds move toward each other, a
heap's child is compared with its size first, and since the longer side of a partition waits, at most 64 ranges
do.

### SliceAlgorithms.sortStableBy

```ceesafe
@effectsOf(cmp)
@neverPanics(trusted)
public fn sortStableBy(s: SliceMut<T>, cmp: borrow mut fn(borrow T, borrow T) -> i32)
```

Orders `s` as `sortBy` does, and keeps the elements that `cmp` finds equal in the order they had: a stable
sort (ADR 0225). Allocates nothing: insertion sort of blocks of 20 elements, then the blocks merged in place,
pairwise and bottom up, by SymMerge (Kim and Kutzner, 2004), which rotates where a merge sort would copy to a
buffer. O(n log n) calls of `cmp` and O(n log² n) swaps, so it is slower than `sortBy` on long slices. An
inconsistent `cmp` leaves some permutation of `s`.
Never panics: every index is inside `s` whatever `cmp` answers: the blocks are cut at its length, SymMerge's
searches stay between bounds that the runs' lengths alone set, and at most one range waits at each of 64 depths.

### SliceAlgorithms.forEach

```ceesafe
@effectsOf(visit)
@neverPanics
public fn forEach(s: Slice<T>, visit: borrow mut fn(borrow T))
```

Calls `visit` on each element, in index order.

### SliceAlgorithms.any

```ceesafe
@effectsOf(test)
@neverPanics
public fn any(s: Slice<T>, test: borrow mut fn(borrow T) -> bool) -> bool
```

Does `test` return true for some element? Stops at the first that does.

### SliceAlgorithms.all

```ceesafe
@effectsOf(test)
@neverPanics
public fn all(s: Slice<T>, test: borrow mut fn(borrow T) -> bool) -> bool
```

Does `test` return true for every element? Stops at the first that does not.

### SliceAlgorithms.partitionPoint

```ceesafe
@effectsOf(test)
@neverPanics(trusted)
public fn partitionPoint(s: Slice<T>, test: borrow mut fn(borrow T) -> bool) -> usize
```

The index of the first element for which `test` is false, in a slice partitioned by `test`: every element
for which it is true comes before every element for which it is false. The length, if it is true for all;
0 for an empty slice. A binary search: `test` is called at most ⌈log₂ n⌉ + 1 times, on elements chosen by
the length and the earlier answers. On a slice that is not partitioned the result is some index of it or its
length, with no panic. The number of steps depends on the length alone, not on the answers (ADR 0103): the
loop's own branch does not wait for `test`, which makes it faster than a loop that ends when two bounds meet.
Never panics: `base` plus `size` is at most the length whatever `test` answers, and `size` is at least 1.

### SliceAlgorithms.retain

```ceesafe
@effectsOf(keep)
@neverPanics(trusted)
public fn retain(s: SliceMut<T>, keep: borrow mut fn(borrow T) -> bool) -> usize
```

Moves the elements for which `keep` returns true to the front, in order, calling it once on each element in
index order; returns how many there are. `v.retain(keep)` then truncates the vector to that length.
Never panics: `kept` is at most `i`: it moves at most once for each element.

## struct SliceCopying

```ceesafe
public struct SliceCopying<T: Copy>
```

Copying elements inside one slice (ADR 0138 §5): `s.copyWithin(from, to, count)` is
`SliceCopying<T>.copyWithin(s, from, to, count)`. The elements are copied, so they must be Copy.

### SliceCopying.copyWithin

```ceesafe
@neverPanics(trusted)
public fn copyWithin(s: SliceMut<T>, from: usize, to: usize, count: usize)
    requires (count <= s.length)
    requires (from <= s.length - count)
    requires (to <= s.length - count)
```

Copies the `count` elements from index `from` to index `to`, as C's `memmove`: the two ranges may overlap, and
the elements end as the source was before the copy. Panics, copying nothing, if either range passes the end.
One `memmove`, through `copyFrom`'s (an element at a time it was a byte loop with two index checks per byte,
which GCC does not turn into one: a fifth of a TLS tunnel's time, in ceevpn's profile).
Safety: slicing `s[from..from + count]` and `s[to..to + count]` checks both ranges against the length (each
panics past the end), so both are inside `s`; `copyFrom` is C's `memmove`, which copies overlapping ranges as
if through a temporary, and the two slices made here live only for the copy.
Never panics: both ranges are inside `s` by the clauses, and `copyFrom`'s two slices are made with `count` elements.

## struct VectorDrain

```ceesafe
public struct VectorDrain<region r, T> {
    drop { … }
}
```

`v.drain()` (ADR 0224, type-system.md §23.1): the elements of a vector moved out one at a time, first to last, as
an iterator, `for (x in v.drain())`, while the vector is borrowed exclusively. The vector is left empty with its
capacity: elements that were not taken are destroyed with the iterator, first to last. `drain` reverses the
elements once, by swaps, `next` pops the last, and the drop reverses what is left back, so draining n elements is
O(n) and allocates nothing. `VectorDrainFailing` and
`VectorDrainSecret` are the same for a vector of `FailingAllocator` and of `SecretHeap`, whose `pop` wipes the slot.

### VectorDrain.drain

```ceesafe
@neverPanics
public fn drain(v: borrow mut(r) Vector<T>) -> VectorDrain<r, T>
```

`v.drain()`: an iterator over the elements of `v`, in order.

### VectorDrain.next

```ceesafe
@neverPanics
public fn next(borrow mut this) -> T?
```

The next element, moved out of the vector; null once all have been taken.

## struct VectorDrainFailing

```ceesafe
public struct VectorDrainFailing<region r, T> {
    drop { … }
}
```

`v.drain()` for a vector of `FailingAllocator`: as VectorDrain.

### VectorDrainFailing.drain

```ceesafe
@neverPanics
public fn drain(v: borrow mut(r) Vector<T, FailingAllocator>) -> VectorDrainFailing<r, T>
```

`v.drain()`: an iterator over the elements of `v`, in order.

### VectorDrainFailing.next

```ceesafe
@neverPanics
public fn next(borrow mut this) -> T?
```

The next element, moved out of the vector; null once all have been taken.

## struct VectorDrainSecret

```ceesafe
public struct VectorDrainSecret<region r, T> {
    drop { … }
}
```

`v.drain()` for a vector of `SecretHeap`: as VectorDrain; each slot is wiped as its element leaves.

### VectorDrainSecret.drain

```ceesafe
@neverPanics
public fn drain(v: borrow mut(r) Vector<T, SecretHeap>) -> VectorDrainSecret<r, T>
```

`v.drain()`: an iterator over the elements of `v`, in order.

### VectorDrainSecret.next

```ceesafe
@neverPanics
public fn next(borrow mut this) -> T?
```

The next element, moved out of the vector; null once all have been taken.

## struct VectorEditing

```ceesafe
public struct VectorEditing<T>
```

`v.insert(at, x)`, `v.remove(at)` and `v.swapRemove(at)` (ADR 0075 §2.12). The index is checked at the call, so a
panic names the program's line: `at <= length` for `insert`, `at < length` for the others. The elements move by
`swap`, so they may be of any type. A vector's allocator is `SystemHeap`, `FailingAllocator` or `SecretHeap`
(type-system.md §23.1, §42.2); the `…Failing` and `…Secret` functions are the latter two's. A `SecretHeap` vector's
`pop` wipes the slot it gives up, so `remove` and `swapRemove` leave none behind.

### VectorEditing.insert

```ceesafe
@neverPanics(trusted)
public fn insert(v: borrow mut Vector<T>, at: usize, x: T) -> Result<void, AllocError>
    requires (at <= v.length)
```

Puts `x` at `at`, moving the elements from `at` on one place up. O(length - at). If growing fails, `v` is
unchanged and `x` is destroyed.
Never panics: `i` goes from the old length, the last index after `push`, down to `at`, and is above 0 where it is used.

### VectorEditing.remove

```ceesafe
@neverPanics(trusted)
public fn remove(v: borrow mut Vector<T>, at: usize) -> T
    requires (at < v.length)
```

Takes the element at `at` out, moving the later elements one place down. O(length - at).
Never panics: `i` + 1 is below the length where it is used, and `v` has the element at `at`, so `pop` gives one.

### VectorEditing.swapRemove

```ceesafe
@neverPanics(trusted)
public fn swapRemove(v: borrow mut Vector<T>, at: usize) -> T
    requires (at < v.length)
```

Takes the element at `at` out and puts the last element in its place. O(1); the order is not kept.
Never panics: `v` has the element at `at`, so the length is at least 1 and `pop` gives one.

### VectorEditing.insertFailing

```ceesafe
@neverPanics(trusted)
public fn insertFailing(v: borrow mut Vector<T, FailingAllocator>, at: usize, x: T) -> Result<void, AllocError>
    requires (at <= v.length)
```

`insert` for a vector of `FailingAllocator`.
Never panics: `i` goes from the old length, the last index after `push`, down to `at`, and is above 0 where it is used.

### VectorEditing.insertSecret

```ceesafe
@neverPanics(trusted)
public fn insertSecret(v: borrow mut Vector<T, SecretHeap>, at: usize, x: T) -> Result<void, AllocError>
    requires (at <= v.length)
```

`insert` for a vector of `SecretHeap`.
Never panics: `i` goes from the old length, the last index after `push`, down to `at`, and is above 0 where it is used.

### VectorEditing.removeFailing

```ceesafe
@neverPanics(trusted)
public fn removeFailing(v: borrow mut Vector<T, FailingAllocator>, at: usize) -> T
    requires (at < v.length)
```

`remove` for a vector of `FailingAllocator`.
Never panics: `i` + 1 is below the length where it is used, and `v` has the element at `at`, so `pop` gives one.

### VectorEditing.removeSecret

```ceesafe
@neverPanics(trusted)
public fn removeSecret(v: borrow mut Vector<T, SecretHeap>, at: usize) -> T
    requires (at < v.length)
```

`remove` for a vector of `SecretHeap`.
Never panics: `i` + 1 is below the length where it is used, and `v` has the element at `at`, so `pop` gives one.

### VectorEditing.swapRemoveFailing

```ceesafe
@neverPanics(trusted)
public fn swapRemoveFailing(v: borrow mut Vector<T, FailingAllocator>, at: usize) -> T
    requires (at < v.length)
```

`swapRemove` for a vector of `FailingAllocator`.
Never panics: `v` has the element at `at`, so the length is at least 1 and `pop` gives one.

### VectorEditing.swapRemoveSecret

```ceesafe
@neverPanics(trusted)
public fn swapRemoveSecret(v: borrow mut Vector<T, SecretHeap>, at: usize) -> T
    requires (at < v.length)
```

`swapRemove` for a vector of `SecretHeap`.
Never panics: `v` has the element at `at`, so the length is at least 1 and `pop` gives one.

## struct VectorCopying

```ceesafe
public struct VectorCopying<T: Copy>
```

`v.clone()` (ADR 0108, type-system.md §23.1): a new vector holding a copy of the elements, so the element type is
Copy. One allocation, sized as `withCapacity` of the length sizes it, none for an empty slice. The `…Failing`
function makes a vector of `FailingAllocator`, the `…Secret` one of `SecretHeap`.

### VectorCopying.clone

```ceesafe
@neverPanics
public fn clone(s: Slice<T>) -> Result<Vector<T>, AllocError>
```

A vector with a copy of the elements of `s`: its length is `s.length`, its capacity at least that.

### VectorCopying.cloneFailing

```ceesafe
@neverPanics
public fn cloneFailing(s: Slice<T>) -> Result<Vector<T, FailingAllocator>, AllocError>
```

`clone` for a vector of `FailingAllocator`.

### VectorCopying.cloneSecret

```ceesafe
@neverPanics
public fn cloneSecret(s: Slice<T>) -> Result<Vector<T, SecretHeap>, AllocError>
```

`clone` for a vector of `SecretHeap`.

## struct VectorParts

```ceesafe
public struct VectorParts<T> {
    public pointer: *mut T;
    public length: usize;
    public capacity: usize;
}
```

What a vector is made of (ADR 0090 §2.1, type-system.md §23.3): `pointer` is null when `capacity` is 0.

## struct VectorRaw

```ceesafe
public struct VectorRaw<T>
```

`Vector.intoRaw` and `Vector.fromRaw` (ADR 0090, type-system.md §23.3). `releaseBuffer` and `adoptBuffer` are the
compiler's, for the libraries alone: the first makes a vector the empty one without freeing its buffer or dropping
its elements, the second gives an empty vector a buffer; their last argument moves the block out of, or into, the
allocation report's `live`. The `…Failing` functions are for a vector of `FailingAllocator`, the `…Secret` ones for
`SecretHeap` (whose vectors have no Foreign pair: C would free the block unwiped, ADR 0197 §2.3).

### VectorRaw.intoRaw

```ceesafe
@neverPanics
public fn intoRaw(v: Vector<T>) -> VectorParts<T>
```

`Vector.intoRaw(v)`: the caller owns the buffer and its elements.

### VectorRaw.fromRaw

```ceesafe
@neverPanics
public unsafe fn fromRaw(pointer: *mut T, length: usize, capacity: usize) -> Vector<T>
```

`Vector.fromRaw(pointer, length, capacity)`. A capacity of 0 gives the empty vector.
Safety: the caller's, as type-system.md §23.3 states it: the parts of one vector of this type, given once.

### VectorRaw.intoRawFailing

```ceesafe
@neverPanics
public fn intoRawFailing(v: Vector<T, FailingAllocator>) -> VectorParts<T>
```

`Vector.intoRaw(v)` for a vector of `FailingAllocator`: the caller owns the buffer and its elements.

### VectorRaw.intoRawSecret

```ceesafe
@neverPanics
public fn intoRawSecret(v: Vector<T, SecretHeap>) -> VectorParts<T>
```

`Vector.intoRaw(v)` for a vector of `SecretHeap`: the caller owns the buffer and its elements.

### VectorRaw.fromRawFailing

```ceesafe
@neverPanics
public unsafe fn fromRawFailing(pointer: *mut T, length: usize, capacity: usize) -> Vector<T, FailingAllocator>
```

`Vector.fromRaw(pointer, length, capacity)` for a vector of `FailingAllocator`. A capacity of 0 gives the empty vector.
Safety: the caller's, as type-system.md §23.3 states it: the parts of one vector of this type, given once.

### VectorRaw.fromRawSecret

```ceesafe
@neverPanics
public unsafe fn fromRawSecret(pointer: *mut T, length: usize, capacity: usize) -> Vector<T, SecretHeap>
```

`Vector.fromRaw(pointer, length, capacity)` for a vector of `SecretHeap`. A capacity of 0 gives the empty vector.
Safety: the caller's, as type-system.md §23.3 states it: the parts of one vector of this type, given once.

## struct VectorForeign

```ceesafe
public struct VectorForeign<T: Copy>
```

`Vector.intoForeign` and `Vector.fromForeign` (ADR 0090 §2.3, type-system.md §23.3): a buffer of plain values that
changes sides in a host program. The element type is Copy, also when a program names this struct itself.

### VectorForeign.intoForeign

```ceesafe
@neverPanics
public unsafe fn intoForeign(v: Vector<T>) -> VectorParts<T>
```

`Vector.intoForeign(v)`: the host owns the buffer; it leaves the report's `live`.
Safety: the caller names the host that frees the block with the allocator both sides share (type-system.md
§23.3).

### VectorForeign.fromForeign

```ceesafe
@neverPanics
public unsafe fn fromForeign(pointer: *mut T, length: usize, capacity: usize) -> Vector<T>
```

`Vector.fromForeign(pointer, length, capacity)`. A capacity of 0 gives the empty vector.
Safety: the caller's, as type-system.md §23.3 states it: the parts of one vector of this type, given once.

### VectorForeign.intoForeignFailing

```ceesafe
@neverPanics
public unsafe fn intoForeignFailing(v: Vector<T, FailingAllocator>) -> VectorParts<T>
```

`Vector.intoForeign(v)` for a vector of `FailingAllocator`: the host owns the buffer; it leaves the report's `live`.
Safety: the caller names the host that frees the block with the allocator both sides share (type-system.md
§23.3).

### VectorForeign.fromForeignFailing

```ceesafe
@neverPanics
public unsafe fn fromForeignFailing(
    pointer: *mut T,
    length: usize,
    capacity: usize,
) -> Vector<T, FailingAllocator>
```

`Vector.fromForeign(pointer, length, capacity)` for a vector of `FailingAllocator`. A capacity of 0 gives the empty vector.
Safety: the caller's, as type-system.md §23.3 states it: the parts of one vector of this type, given once.

## struct TextHalves

```ceesafe
public struct TextHalves<region r> {
    public left: StringView<r>;
    public right: StringView<r>;
}
```

The parts of a text before and after a separator: what `s.splitOnce(sep)` finds.

## struct ByteHalves

```ceesafe
public struct ByteHalves<region r> {
    public left: Slice<r, u8>;
    public right: Slice<r, u8>;
}
```

The parts of bytes before and after a separator: what `s.splitOnce(sep)` finds on a `Slice<u8>`.

## struct TextSplit

```ceesafe
public struct TextSplit<region r>
```

The pieces of a text between separators, in order: `s.split(sep)`. `next()` gives each piece, then null. `"a,,b"`
split by `","` is `"a"`, `""`, `"b"`; an empty text is one empty piece; an empty separator gives the text whole.

### TextSplit.next

```ceesafe
@neverPanics(trusted)
fn next(borrow mut this) -> StringView<r>?
```

The next piece, or null after the last.
Never panics: `position` is 0 or just past a separator found in `text`, so it is inside the text and, as valid
UTF-8 found in valid UTF-8 is, on a character boundary.

Implements `Iterator<StringView<r>>`.

## struct ByteSplit

```ceesafe
public struct ByteSplit<region r>
```

The pieces of bytes between separators, in order: `s.split(sep)` on a `Slice<u8>`, as TextSplit.

### ByteSplit.next

```ceesafe
@neverPanics(trusted)
fn next(borrow mut this) -> Slice<r, u8>?
```

The next piece, or null after the last.
Never panics: `position` is 0 or just past a separator found in `bytes`, so it is inside them.

Implements `Iterator<Slice<r, u8>>`.

## struct TextSearch

```ceesafe
public struct TextSearch<region r>
```

The methods of a `StringView` that search it (ADR 0071 §2.4), as static functions: the struct is never made.

### TextSearch.get

```ceesafe
@neverPanics
public fn get(s: StringView<r>, i: usize) -> u8?
```

The byte at `i`, or null past the end (ADR 0439 §2.5).

### TextSearch.range

```ceesafe
@neverPanics(trusted)
public fn range(s: StringView<r>, low: usize, high: usize) -> StringView<r>?
```

The text from byte `low` to before `high`, or null if that is not a range inside the text or an end is inside a
character (ADR 0441 §2.4).
Never panics: `low` is at most `high`, `high` at most the length, and both are on character boundaries.

### TextSearch.indexOf

```ceesafe
@neverPanics
public fn indexOf(s: StringView<r>, needle: StringView) -> usize?
```

### TextSearch.lastIndexOf

```ceesafe
@neverPanics
public fn lastIndexOf(s: StringView<r>, needle: StringView) -> usize?
```

### TextSearch.indexOfByte

```ceesafe
@neverPanics
public fn indexOfByte(s: StringView<r>, b: u8) -> usize?
```

### TextSearch.contains

```ceesafe
@neverPanics
public fn contains(s: StringView<r>, needle: StringView) -> bool
```

### TextSearch.startsWith

```ceesafe
@neverPanics
public fn startsWith(s: StringView<r>, prefix: StringView) -> bool
```

### TextSearch.endsWith

```ceesafe
@neverPanics
public fn endsWith(s: StringView<r>, suffix: StringView) -> bool
```

### TextSearch.equalsIgnoreAsciiCase

```ceesafe
@neverPanics
public fn equalsIgnoreAsciiCase(s: StringView<r>, other: StringView) -> bool
```

### TextSearch.trim

```ceesafe
@neverPanics(trusted)
public fn trim(s: StringView<r>) -> StringView<r>
```

Never panics: both indexes are inside the text and at one of its ends or beside an ASCII byte, so on character
boundaries.

### TextSearch.trimStart

```ceesafe
@neverPanics(trusted)
public fn trimStart(s: StringView<r>) -> StringView<r>
```

Never panics: the index is at most the length, and at the start or after an ASCII byte, so on a character
boundary.

### TextSearch.trimEnd

```ceesafe
@neverPanics(trusted)
public fn trimEnd(s: StringView<r>) -> StringView<r>
```

Never panics: the index is at most the length, and at the end or before an ASCII byte, so on a character
boundary.

### TextSearch.splitOnce

```ceesafe
@neverPanics(trusted)
public fn splitOnce(s: StringView<r>, separator: StringView) -> TextHalves<r>?
```

The text before the first `separator` and after it, or null if it does not occur. An empty separator is found
at the start.
Never panics: the separator is there, whole, from `i` on, and valid UTF-8 found in valid UTF-8 starts and ends
on character boundaries.

### TextSearch.split

```ceesafe
@neverPanics
public fn split(s: StringView<r>, separator: StringView<r>) -> TextSplit<r>
```

## struct ByteSearch

```ceesafe
public struct ByteSearch<region r>
```

The methods of a `Slice<u8>` that search it (ADR 0071 §2.4), as TextSearch's.

### ByteSearch.indexOf

```ceesafe
@neverPanics
public fn indexOf(s: Slice<r, u8>, needle: Slice<u8>) -> usize?
```

### ByteSearch.lastIndexOf

```ceesafe
@neverPanics
public fn lastIndexOf(s: Slice<r, u8>, needle: Slice<u8>) -> usize?
```

### ByteSearch.indexOfByte

```ceesafe
@neverPanics
public fn indexOfByte(s: Slice<r, u8>, b: u8) -> usize?
```

### ByteSearch.contains

```ceesafe
@neverPanics
public fn contains(s: Slice<r, u8>, needle: Slice<u8>) -> bool
```

### ByteSearch.startsWith

```ceesafe
@neverPanics
public fn startsWith(s: Slice<r, u8>, prefix: Slice<u8>) -> bool
```

### ByteSearch.endsWith

```ceesafe
@neverPanics
public fn endsWith(s: Slice<r, u8>, suffix: Slice<u8>) -> bool
```

### ByteSearch.equalsIgnoreAsciiCase

```ceesafe
@neverPanics
public fn equalsIgnoreAsciiCase(s: Slice<r, u8>, other: Slice<u8>) -> bool
```

### ByteSearch.trim

```ceesafe
@neverPanics(trusted)
public fn trim(s: Slice<r, u8>) -> Slice<r, u8>
```

Never panics: `end` is at most the length, and `start` is below it where both are used.

### ByteSearch.trimStart

```ceesafe
@neverPanics(trusted)
public fn trimStart(s: Slice<r, u8>) -> Slice<r, u8>
```

Never panics: the index is at most the length.

### ByteSearch.trimEnd

```ceesafe
@neverPanics(trusted)
public fn trimEnd(s: Slice<r, u8>) -> Slice<r, u8>
```

Never panics: the index is at most the length.

### ByteSearch.splitOnce

```ceesafe
@neverPanics(trusted)
public fn splitOnce(s: Slice<r, u8>, separator: Slice<u8>) -> ByteHalves<r>?
```

Never panics: the separator is there, whole, from `i` on.

### ByteSearch.split

```ceesafe
@neverPanics
public fn split(s: Slice<r, u8>, separator: Slice<r, u8>) -> ByteSplit<r>
```

## struct StringCopying

```ceesafe
public struct StringCopying
```

`String.from(text)` and `s.clone()` (ADR 0108, type-system.md §23.2): a new string holding a copy of a text. One
allocation, sized as `withCapacity` of the length in bytes sizes it, none for an empty text. The `…Failing`
function makes a string of `FailingAllocator`, the `…Secret` one of `SecretHeap`.

### StringCopying.from

```ceesafe
@neverPanics
public fn from(text: StringView) -> Result<String, AllocError>
```

A string with a copy of `text`: its length is `text.length`, its capacity at least that.

### StringCopying.fromFailing

```ceesafe
@neverPanics
public fn fromFailing(text: StringView) -> Result<String<FailingAllocator>, AllocError>
```

`from` for a string of `FailingAllocator`.

### StringCopying.fromSecret

```ceesafe
@neverPanics
public fn fromSecret(text: StringView) -> Result<String<SecretHeap>, AllocError>
```

`from` for a string of `SecretHeap`.

## interface ShortenText

```ceesafe
public interface ShortenText {
    fn truncate(borrow mut this, length: usize)
        requires (this.canTruncate(length), "string truncated not on a character boundary");
    @neverPanics
    fn canTruncate(borrow this, length: usize) -> bool;
    fn popChar(borrow mut this) -> u32?;
}
```

`s.truncate(length)` and `s.popChar()` (ADR 0426, type-system.md §23.2): a string made shorter in place, with no
allocation, its capacity kept. Implemented for a string of each allocator.

## struct StringBytes

```ceesafe
public struct StringBytes
```

`s.intoBytes()` and `String.fromUtf8(v)` (ADR 0236, type-system.md §23.2): a string and a byte vector of one
allocator become each other with no copy, the buffer, its length and its capacity moving as they are. They are
written over the libraries' `releaseBuffer` and `adoptBuffer` (as `VectorRaw` is), with the block kept in the
allocation report's `live`. The `…Failing` functions are for `FailingAllocator`, the `…Secret` ones for `SecretHeap`.

### StringBytes.intoBytes

```ceesafe
@neverPanics
public fn intoBytes(s: String) -> Vector<u8>
```

`s.intoBytes()`: the bytes of `s`, which it gives up. Nothing is copied, allocated or freed.

### StringBytes.fromUtf8

```ceesafe
@neverPanics
public fn fromUtf8(v: Vector<u8>) -> Result<String, Vector<u8>>
```

`String.fromUtf8(v)`: the bytes of `v` as a string, without a copy, when they are UTF-8; `Err(v)`, unchanged,
when they are not.

### StringBytes.intoBytesFailing

```ceesafe
@neverPanics
public fn intoBytesFailing(s: String<FailingAllocator>) -> Vector<u8, FailingAllocator>
```

`intoBytes` for a string of `FailingAllocator`.

### StringBytes.fromUtf8Failing

```ceesafe
@neverPanics
public fn fromUtf8Failing(
    v: Vector<u8, FailingAllocator>,
) -> Result<String<FailingAllocator>, Vector<u8, FailingAllocator>>
```

`fromUtf8` for a vector of `FailingAllocator`.

### StringBytes.intoBytesSecret

```ceesafe
@neverPanics
public fn intoBytesSecret(s: String<SecretHeap>) -> Vector<u8, SecretHeap>
```

`intoBytes` for a string of `SecretHeap`: the vector wipes the bytes when it frees them, as the string would.

### StringBytes.fromUtf8Secret

```ceesafe
@neverPanics
public fn fromUtf8Secret(v: Vector<u8, SecretHeap>) -> Result<String<SecretHeap>, Vector<u8, SecretHeap>>
```

`fromUtf8` for a vector of `SecretHeap`.

## interface TextView

```ceesafe
public interface TextView: Copy {
    fn bytes(this) -> Slice<u8>;
    fn slice(this, start: usize, end: usize) -> Self;
    fn isCharBoundary(this, at: usize) -> bool => at <= this.bytes().length;
    fn length(this) -> usize => this.bytes().length;
    fn isEmpty(this) -> bool => this.bytes().length == 0;
    fn byteAt(this, index: usize) -> u8 {
        let b = this.bytes();
        return b[index];
    }
    fn sliceFrom(this, start: usize) -> Self => this.slice(start, this.bytes().length);
    fn sliceTo(this, end: usize) -> Self => this.slice(0, end);
    fn toUtf8(this) -> StringView? => StringView.fromUtf8(this.bytes());
    fn isUtf8(this) -> bool => StringView.fromUtf8(this.bytes()) != null;
    fn equals<N: TextView>(this, other: N) -> bool => TextScan.compare(this.bytes(), other.bytes(), false) == 0;
    fn compare<N: TextView>(this, other: N) -> i32 => TextScan.compare(this.bytes(), other.bytes(), false);
    fn equalsIgnoreAsciiCase<N: TextView>(this, other: N) -> bool =>
        TextScan.compare(this.bytes(), other.bytes(), true) == 0;
    fn compareIgnoreAsciiCase<N: TextView>(this, other: N) -> i32 =>
        TextScan.compare(this.bytes(), other.bytes(), true);
    fn indexOf<N: TextView>(this, needle: N) -> usize? => TextScan.indexOfFrom(this, needle.bytes(), 0, false);
    fn lastIndexOf<N: TextView>(this, needle: N) -> usize? => TextScan.lastIndexOf(this, needle.bytes());
    fn indexOfByte(this, b: u8) -> usize? => ByteScan.indexOfByte(this.bytes(), b);
    fn indexOfIgnoreAsciiCase<N: TextView>(this, needle: N) -> usize? =>
        TextScan.indexOfFrom(this, needle.bytes(), 0, true);
    fn contains<N: TextView>(this, needle: N) -> bool => TextScan.indexOfFrom(this, needle.bytes(), 0, false) != null;
    fn startsWith<N: TextView>(this, prefix: N) -> bool => TextScan.prefix(this, prefix.bytes(), false);
    fn endsWith<N: TextView>(this, suffix: N) -> bool => TextScan.suffix(this, suffix.bytes(), false);
    fn startsWithIgnoreAsciiCase<N: TextView>(this, prefix: N) -> bool => TextScan.prefix(this, prefix.bytes(), true);
    fn endsWithIgnoreAsciiCase<N: TextView>(this, suffix: N) -> bool => TextScan.suffix(this, suffix.bytes(), true);
    fn trim(this) -> Self {
        let b = this.bytes();
        let start = ByteScan.trimStartIndex(b);
        let end = ByteScan.trimEndIndex(b);
        return if (start >= end) this.slice(0, 0) else this.slice(start, end);
    }
    fn trimStart(this) -> Self => this.slice(ByteScan.trimStartIndex(this.bytes()), this.bytes().length);
    fn trimEnd(this) -> Self => this.slice(0, ByteScan.trimEndIndex(this.bytes()));
    fn splitOnce<N: TextView>(this, separator: N) -> TextPair<Self>? {
        let sep = separator.bytes();
        let i = TextScan.indexOfFrom(this, sep, 0, false)?;
        return TextPair { left: this.slice(0, i), right: this.slice(i + sep.length, this.bytes().length) };
    }
    fn split<N: TextView>(this, separator: N) -> TextPieces<Self, N> =>
        TextPieces { text: this, separator: separator, position: 0, finished: false };
    fn chars(this) -> TextChars<Self> => TextChars { text: this, position: 0 };
}
```

A borrowed text: `StringView`, `ByteStringView` or `Slice<u8>`, taken and returned by value (a view is Copy).
Lengths and indexes count bytes. Needles are any `TextView`: a string literal, either view, or bytes. On a view
whose positions are not all character boundaries (a `StringView`), a match is a whole run of characters: a needle
found inside a character is not found there, so every view a method returns is a valid `slice`.

## interface TextBuffer

```ceesafe
public interface TextBuffer {
    fn append<N: TextView>(borrow mut this, text: N) -> Result<bool, AllocError>;
    fn appendLossy<N: TextView>(borrow mut this, text: N) -> Result<void, AllocError>;
    fn bytes(borrow this) -> Slice<u8>;
    fn clear(borrow mut this);
}
```

A text that grows: `String` (UTF-8 only) and `ByteString` (any bytes). Generic code reads one through its view
(`s.view()`) and writes it through this.

## struct TextPair

```ceesafe
public struct TextPair<T> {
    public left: T;
    public right: T;
}
```

The parts of a text before and after a separator: what `t.splitOnce(sep)` finds.

## struct TextPieces

```ceesafe
public struct TextPieces<T: TextView, N: TextView>
```

The pieces of a text between separators, in order: `t.split(sep)`. `next()` gives each, then null.

### TextPieces.next

```ceesafe
fn next(borrow mut this) -> T?
```

The next piece, or null after the last.

Implements `Iterator<T>`.

## struct TextChar

```ceesafe
@derive(Equal)
public struct TextChar {
    public value: u32;
    public offset: usize;
    public length: usize;
    public valid: bool;
}
```

A character of a text (`t.chars()`): a scalar value and where its bytes are, or, where the bytes are not UTF-8,
one maximal subpart of an ill-formed sequence (1 to 3 bytes) with `value` U+FFFD and `valid` false.

## struct TextChars

```ceesafe
public struct TextChars<T: TextView>
```

The characters of a text, in order: `t.chars()`. `next()` gives each, then null.

### TextChars.next

```ceesafe
fn next(borrow mut this) -> TextChar?
```

The next character, or null after the last.

Implements `Iterator<TextChar>`.

## struct Unicode

```ceesafe
public struct Unicode
```

Unicode's character classes and simple case mappings of a code point (ADR 0368), as Unicode 17.0.0 defines them:
static functions; the struct has no fields and is never made. A character is a `u32` code point, as a character
literal (`'é'`) and `t.chars()`'s `value` are. A value that is no code point (a surrogate, or past U+10FFFF) is in no
class and maps to itself. ASCII is answered without a table.

```ceesafe
for (ch in "Grüße 42".chars()) {
    if (Unicode.isAlphabetic(ch.value)) { … }
}
```

### Unicode.version

```ceesafe
@neverPanics
public fn version() -> StringView<static>
```

The version of Unicode whose data the classes and mappings follow: "17.0.0".

### Unicode.isAlphabetic

```ceesafe
@neverPanics
public fn isAlphabetic(c: u32) -> bool
```

Whether `c` is Alphabetic (DerivedCoreProperties.txt): the letters, the letter numbers (Nl, such as Roman
numerals) and the other marks that are part of words (Other_Alphabetic). Rust's `char::is_alphabetic`.

### Unicode.isNumeric

```ceesafe
@neverPanics
public fn isNumeric(c: u32) -> bool
```

Whether `c` is numeric: of the general category Nd (decimal digits, in every script), Nl (letter numbers) or
No (other numbers, such as `²` and `½`). Rust's `char::is_numeric`.

### Unicode.isAlphanumeric

```ceesafe
@neverPanics
public fn isAlphanumeric(c: u32) -> bool
```

Whether `c` is alphabetic or numeric. Rust's `char::is_alphanumeric`.

### Unicode.isWhitespace

```ceesafe
@neverPanics
public fn isWhitespace(c: u32) -> bool
```

Whether `c` is White_Space (PropList.txt): ASCII's tab, line feed, vertical tab, form feed, carriage return and
space, and U+0085, U+00A0, U+1680, U+2000 to U+200A, U+2028, U+2029, U+202F, U+205F and U+3000. Rust's
`char::is_whitespace`.

### Unicode.isLowercase

```ceesafe
@neverPanics
public fn isLowercase(c: u32) -> bool
```

Whether `c` is Lowercase (DerivedCoreProperties.txt). Rust's `char::is_lowercase`.

### Unicode.isUppercase

```ceesafe
@neverPanics
public fn isUppercase(c: u32) -> bool
```

Whether `c` is Uppercase (DerivedCoreProperties.txt). Rust's `char::is_uppercase`.

### Unicode.toUppercase

```ceesafe
@neverPanics
public fn toUppercase(c: u32) -> u32
```

`c`'s simple uppercase mapping (UnicodeData.txt), one code point for one: `'é'` to `'É'`, `'ǆ'` to `'Ǆ'`, and
`c` itself where it has none. A mapping to several characters (SpecialCasing.txt: `'ß'` to "SS") is not
made: `'ß'` stays `'ß'`.

### Unicode.toLowercase

```ceesafe
@neverPanics
public fn toLowercase(c: u32) -> u32
```

`c`'s simple lowercase mapping (UnicodeData.txt), one code point for one: `'É'` to `'é'`, and `c` itself where
it has none.
