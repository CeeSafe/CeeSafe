# ADR 0408 — A command-line parser: CeeSafeLibs' `args`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `args` (new): `src/`, `tests/`, `tools/oracle`. Depends on lib/std only. No change to the
  language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "Command-line parser — `artisan`-style commands (`serve`, `migrate`, `make:*`)". Laravel for Rust
   parses every command's input with clap 4's derive (`console.md`): positional arguments, `long` and `short`
   options, `bool` switches, `Vec<T>` for repeated values, `ValueEnum` choices listed in `--help`, defaults
   (`default_value_t`), `value_name`, `required`, `visible_alias`, flattened shared groups, and the global flags
   `-q`/`--quiet`, `-v` (up to three times), `-n`/`--no-interaction`, `--env`. Doc comments become `--help` text.
   `app.command("posts:publish 42 --force")` splits a line with shell quoting (shlex) in tests.
2. The port has a stopgap (`src/console.cee`, `Signature.parse`): PHP Laravel's signature syntax (`name {arg}
   {arg?} {--flag} {--option=default}`), with no short options, no repeated values, no typed values, no choices, no
   grouped short flags and no generated help beyond a list.
3. CeeSafe has no macros (ADR 0087), so there is no derive: a parser is built by calls, or by the port's generator
   from a command function's parameters. lib/std gives the arguments (`Process.argument`, ADR 0259 on Windows).

## 2. Decision

```ceesafe
var command = Command.create("posts:publish", "Publish draft posts.")?;
command.argument(Arg.named("ids").many().required().help("The posts to publish"))?;
command.option(Arg.named("force").short('f').flag().help("Publish even if not reviewed"))?;
command.option(Arg.named("min-votes").valueName("VOTES").defaultValue("0"))?;
command.option(Arg.named("status").choices(["draft", "published"]))?;
let matches = command.parse(arguments)?;            // Result<Matches, ArgError>
let ids = matches.values("ids");                    // Vector<StringView>
let force = matches.flag("force");                  // bool
let votes = matches.parse<i64>("min-votes")?;       // through FromArg; a typed error names the option
let verbosity = matches.count("verbose");           // u32
let help = command.help()?;                         // String, clap's layout
```

1. **Grammar, as clap and POSIX/GNU**: `--name value`, `--name=value`, `-n value`, `-nvalue`, `-abc` for grouped
   flags, `--` ending options, a lone `-` as a value; options anywhere among positionals unless
   `trailingVarArg`; negative numbers as values when a value is expected. Repeated options collect (`--tag a --tag
   b`), or are an error for a single-valued option. `--no-x` only where declared.
2. **Declarations**: arguments (`required`, `many`, `defaultValue`), options (`short`, `long`, `alias`, `flag`,
   `count`, `valueName`, `defaultValue`, `choices`, `requires`, `conflictsWith`, `env` fallback, `hidden`,
   `global`), subcommands (`laravel migrate:fresh` is one command named with a colon; `Command.subcommand` nests for
   programs that want `git remote add`), and argument groups to share between commands (clap's `flatten`).
3. **Typed values** through `interface FromArg { fn fromArg(text: StringView) -> Result<Self, StringView>; }`,
   implemented for the integer types, `f64`, `bool`, `String`, and for a program's enums by the generator or by hand.
4. **Errors and help**: `ArgError` with a kind (`Unknown`, `MissingValue`, `MissingRequired`, `Invalid`,
   `NotAChoice`, `Conflict`, `UnexpectedValue`, `Help`, `Version`, `Alloc`) and `describe()`, which writes clap's
   messages, with "a similar argument exists: '--force'" from an edit distance. `--help` and `-h` are kinds, not
   exits, so a program (and Laravel's tests) decide what to print. Help text follows clap's layout and wrapping.
5. **`Shell.split(line)`**: shell-like splitting (quotes, backslashes, no expansion) as Python's `shlex.split` and
   the `shlex` crate, for `app.command("…")` in tests.
6. **The port** builds an `args.Command` from each command's declaration; its generator can write those calls from a
   command function's typed parameters, as clap's derive does. PHP-style signature text may stay as one way to
   declare.
7. **Out of the first version**: shell completions, coloured help, localised messages, `@file` argument files.

## 3. Alternatives

- **Keep the port's signature parser**: no new package, but it lacks short options, counts, repeated and typed values
  and clap's help, which `laravel … --help` output is compared against.
- **getopt from libc**: C, process-global state, no long options on every system.
- **A declaration language parsed at run time** (docopt): one string per command, but errors in it appear at run
  time, and docopt's grammar is large; calls are checked by the compiler.

## 4. Consequences

- The port's `laravel` command and every `make:*`, `migrate`, `queue:work` and `schedule:*` command take clap-style
  input and print clap-style help and errors. Other CeeSafe tools (the compiler's own `ceesafec` has its own) may use
  it.
- Safety: no `unsafe`; arguments are text views, nothing is copied except collected `Vector`s.
- Licence: clap is MIT or Apache-2.0; its behaviour is the oracle, its code is not taken.

## 5. Testing

- `tests/cases.txt`: about 400 command lines against a dozen declarations, with the expected matches or error kind,
  produced by `tools/oracle`, a Rust program with the same declarations in clap 4 (and `shlex` for §2.5); help output
  compared to clap's, byte for byte, for each declaration at widths 80 and 100.
- The port's console tests and the differential comparison of `laravel list`, `--help` and error messages.
- `--sweep alloc`.

## 6. Size estimate

About 1,500 to 2,000 lines, with 1,200 of tests. Two person-weeks.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **A clap-compatible parser built by calls, in CeeSafeLibs**? Recommended: **yes**.
2. **Help and error text in clap's layout**, not a layout of its own? Recommended: **yes**: Laravel's output is
   compared with Laravel for Rust's.
3. **`--help` and `--version` returned as error kinds**, not exits inside the library? Recommended: **yes**.
4. **The port's generator writes the declarations from typed command functions** (in place of clap's derive)?
   Recommended: **yes**, as ADR 0087 intends; by hand until the generator does.
