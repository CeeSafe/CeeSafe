# ADR 0443 — `@linear`: a value that must be ended

- Status: **Accepted** by the owner, 2026-12-24 ("I accept  ADR 0443"), with §8 answered as recommended. Phase 3 of
  `ASSURANCE_ROADMAP.md`.
- Scope: a new §14.8 in type-system.md, with changes to §14.2, §15, §17, §22, §36.5 and §40; diagnostics.md (N0377, N0378); one type
  in lib/std. A program without `@linear` is checked and compiled as before.

## 1. Context

A CeeSafe value that nobody ends is dropped. For memory, a descriptor or a lock that is right. It is wrong for a value
whose end is a decision, or can fail:

- **A database transaction** must be committed or rolled back. A `drop` block could only guess, cannot return the
  error, and in an `async fn` may not wait for the server.
- **A file written durably** is done after a sync, a rename and a sync of the directory, any of which can fail.

What exists does not help enough. A method that takes `this` by value and takes it apart (§14.2) says how a value
ends, and the move checker forbids ending it twice. Nothing says that it must be ended at all: this program is
accepted, and leaves the transaction open.

```ceesafe
struct Transaction<region r> {
    db: borrow mut(r) Connection;

    fn run(borrow mut this, sql: StringView) -> Result<void, DbError> => this.db.run(sql);
    fn commit(this) -> Result<void, DbError> { let Transaction { db } = this; return db.run("COMMIT"); }
    fn rollback(this) -> Result<void, DbError> { let Transaction { db } = this; return db.run("ROLLBACK"); }
}

fn move100(db: borrow mut Connection) -> Result<void, DbError> {
    var t = db.transaction()?;
    t.run("UPDATE a …")?;  // leaves with the transaction open
    t.run("UPDATE b …")?;
    return Ok();           // and so does this
}
```

N0402 warns of a `Result` that is not used. It says nothing once the value is in a local.

## 2. Decision

### 2.1 The attribute

`@linear` on a struct, without arguments. A linear type is a move type.

- It has no `drop` block (N0378): its end is never implicit. Its fields drop as their own types say.
- **A struct with a linear field must be `@linear` too** (N0378, with a fix that adds it). The roadmap would infer it;
  written out, a new private field cannot silently change what every user of the type must do.
- An enum is linear when a payload is, as it needs drop when a payload does (§14.2). `@linear` on an enum is N0378.

### 2.2 The rule

**Wherever ceesafec would drop a linear value, it is N0377 instead.** So a linear value that is initialised on some
path must have been moved out when that path reaches:

- the end of its scope, by any way out: the last statement, `return`, `break`, `continue`, `?`, `else`;
- the end of its statement, for a temporary: `db.transaction()?;`, `let _ = …;`;
- an assignment over it, also through a `borrow mut`.

Moved out means: passed by value, returned, stored in another linear value, or **taken apart** (§14.2), which only the
type's own file can do. So the type's file decides how its values end, and every other file has to call one of its
functions that take the value. A `_` for a linear field in the pattern is N0377 as well.

A path that ends in a panic or in `Process.exit` is no error: neither runs drops (§14.5). `using t = …` of a linear
value is N0377, since `using` is a drop at the end. `defer t.rollback();` ends the value on every way out, and works
as today.

The message names the value, the way out and the functions that end it:

```text
error[N0377]: 't' must be ended before the function returns here: it is a 'Transaction', which is @linear
  |     t.run("UPDATE a …")?;
  |                        ^
  = note: end it with 'commit' or 'rollback', which take it by value
  = help: in a function that only borrows it, '?' leaves nothing open
```

### 2.3 How it is written

The function that owns the value has no `?` between its start and its end; the work, with as many as it likes, is in
one that borrows it:

```ceesafe
fn move100(db: borrow mut Connection) -> Result<void, DbError> {
    var t = db.transaction()?;
    let done = work(mut t);
    let ended = if (done is Ok(_)) t.commit() else t.rollback();
    done?;
    return ended;
}

fn work(t: borrow mut Transaction) -> Result<void, DbError> {
    t.run("UPDATE a …")?;
    return t.run("UPDATE b …");
}
```

This form, without the attribute, runs with the compiler of today.

### 2.4 Generic code

A type parameter stands for a type that may be dropped, and generic code is checked once on that ground. So a linear
type is **not a type argument** (N0378), except of what the compiler itself takes apart:

- `T?` and `Result<T, E>`, with `?`, `!`, `??`, `is`, `match` and `let … else`: without these no function could fail
  to make one;
- `Box<T>`, made by `Box.create` and moved out of; and tuples.

Each is linear when its argument is. `Vector<T>`, `Arc<T>`, `Mutex<T>`, a function of lib/core such as `mapErr` or
`replace`, and `Box<dyn I>` of a linear type are refused in this version. A bound that lets a parameter be linear
(`T: Linear`, a promise that the body never drops a `T`) can come later without breaking anything; I would rather see
first which functions people miss.

### 2.5 Closures, threads and statics

- A closure may borrow a linear value. An owning closure (`move`) that captures one is N0378: a closure can be dropped
  without having run. That includes an `async move` child.
- A `static` cannot be linear: nothing ends it.

### 2.6 Async code

**A linear value may be held across an `await`.** Cancellation does not lose it. In CeeSafe a cancelled task is not
destroyed where it waits: the wait returns `Err(AsyncError.Cancelled)` and the code after it runs (type-system.md
§40.7). So the rule of §2.2 already covers it: the `?` after the `await` is a way out, and is refused while the value is
held.

A test program confirms it, with `Async.race` and `Async.timeout`, in the interpreter and compiled: after the cancelled
wait the task went on, a second wait was refused at once, a wait under `Async.shield` worked, and the value was
dropped only when the task returned.

What cancellation does break is **ending the value with a wait**: `await db.run("ROLLBACK")` in a cancelled task gets
`Err(Cancelled)` before anything is sent. So:

- a function that ends a linear value and waits does so under `Async.shield(ms, …)`. The guide says so, and lib/std's
  and the database clients' functions do it. It is not a rule of the compiler, which cannot know which wait matters;
- the way to write it exists: take the value apart, then wait under the shield with its fields.

A linear value is lost with its task in one case, as everything else is: a panic in an isolated task (§40.10), which
frees and closes nothing.

### 2.7 What is not promised

That the value ended well: `rollback` can fail, and its `Result` is an ordinary one. That it ends soon. That nobody
wrote a function in the type's file that takes the value and does nothing. And `unsafe` code can lose one, as it can
break anything.

## 3. How it is checked

- `analyzeMoves` (`src/nir/move_paths.cee`) already knows, at each `StorageDead` and each assignment, whether a value
  may still be initialised; `elaborateDrops` inserts the drop from it. The new check asks the same question, and
  reports N0377 where the answer is a drop of a linear value.
- It runs beside `checkMoves`, not in `elaborateDrops`: that one runs only for functions that are compiled, so a
  mistake in a generic function would show only at its instances.
- A function in which no local has a linear type is skipped, so other programs pay for one look at their locals.
- Nothing is generated: at run time a linear value costs what the struct costs.

## 4. Proof of use

The roadmap's gate names sqlite's `Transaction`. **There is no such type**: sqlite and the sqlclient and MySqlClient
packages have `begin`, `commit` and `rollback` as methods of the connection. So the gate becomes two new types:

1. **lib/std: `FileReplacement`** (new). It writes a file under a temporary name in the same directory.
   `commit(this)` syncs it, renames it over the old one and syncs the directory; `discard(this)` removes it. Today
   lib/std's documentation tells the programmer to do these steps by hand.
2. **sqlite: `Connection.transaction()`**, a `Transaction` as in §1, beside the present methods. It is another
   repository, so it needs the owner's word when it is time.

No existing type becomes linear: for `File`, every program that lets one drop would stop compiling.

## 5. Alternatives

- **A warning instead of an error.** `ceesafec` has N0402 for the mild case. A transaction left open is a bug each
  time, and `defer` or a borrowing function is always there to end it.
- **A `drop` block that may return an error or wait.** Where would the error go, and who waits? This is the question
  that made other languages' "async drop" long work.
- **The library calls a closure**, `db.transaction((t) => …)`, which commits or rolls back by its result. Good where it
  fits, possible today, and no help for a value that is kept in a struct or ends in another function.

## 6. Tests

Corpus cases, accepted and refused, for each way out in §2.2, each place in §2.4 and §2.5, partial moves, loops,
generic functions, and a value held across an `await`; run tests in which every way through a function ends its value
once; `ceesafec fix` for the missing attribute; the tests of `FileReplacement`, with a failure at each step.

## 7. Steps

1. The attribute, the rule for locals and temporaries, optionals and results; the specification.
2. `Box`, tuples, closures, `async fn`, interfaces; the messages that name the ending functions; the guide.
3. `FileReplacement`; then sqlite's `Transaction`, if the owner says so.

## 8. Questions for the owner

1. **May a linear value be held across an `await`?** On 2026-12-24 the owner chose to forbid it outside
   `Async.shield`. **The question put to them was wrong**: it said that a cancelled task loses the value. It does not
   (§2.6). To forbid it would also refuse every query of an async transaction that is not under a shield, and a shield
   has a time limit. *Recommended:* allow it, as §2.6 says.
2. **Must a struct with a linear field say `@linear` itself?** *Recommended:* yes (§2.1), against the roadmap, which
   infers it.
3. **No linear type arguments in this version** but for optionals, results, `Box` and tuples? *Recommended:* yes.
4. **`FileReplacement` as lib/std's first linear type**, and `Transaction` as a new type in sqlite? *Recommended:* yes to
   both.

## 9. As built (2026-12-24)

- The section is type-system.md §14.8 (§14.7 is `defer`).
- "Initialised" was not enough for §2.2: a `Result` that is `Err` is initialised and holds nothing to end. The check
  keeps, beside the init states, which parts may hold a linear value; a value made as a variant without one and a test of
  the variant clear it. It follows `match`, `is`, `isOk()`, `isSome()`, `?`, `??`, `let … else` and `for`, negated ones
  too, and a test in a `bool` only up to an `if` that stands right after it.
- Of a value without a name, a temporary or a pattern's `_`, the error is where the value is made. The message has the
  ending functions in its one line, not in a note, and leaves the help to the guide.
- A field is not moved out of a `@linear` struct by itself (N0252), as of a struct with a `drop` block: a value with a
  part gone could be ended by no function.
- A linear type does not inherit an interface's default body that takes `this` by value: that body is generic code (§2.4).
- `FileReplacement` also has `file()` and `temporaryPath()`.
- `tools/linear_fuzz.py` tests the rule from outside: random programs, each accepted one run with a counting `drop` block
  in the place of `@linear`.
- Found after the first push, by GitHub's run and the reading it led to, and in no release: the question whether a type
  is linear stopped the compiler on a `StableVector`, did not count a `Thread<T>`'s result or a `Pool<T>`, and missed what
  a `Box` of a type visited later holds, so that such a value could be dropped. Now asked again until nothing changes
  (`computeCopyAndDrop`), with each case in the corpus. The random programs make none of these types.
