# ADR 0400 — Libraries for the Laravel port: where each lives, and in what order

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: this ADR decides nothing of its own beyond where the libraries of ADRs 0401 to 0411 live and the order in
  which to build them. Each library is its own ADR, accepted or rejected on its own. No change to the language,
  lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md, "Libraries that don't exist yet", lists fourteen libraries the port needs and CeeSafe lacked, each a
   blocker for a Laravel feature. `regex` was the first; it was settled by ADR 0369 and lives in CeeSafeLibs. This
   ADR and the eleven that follow cover the rest:

   | ADR | Library | Laravel feature it unblocks |
   |---|---|---|
   | 0401 | `pool`: a connection pool, generic over a driver | `DB_MAX_CONNECTIONS`, read hosts, sticky writes, `sqlite::memory:` shared across queries; the Redis connections of 0403 |
   | 0402 | `mysql`: a MySQL and MariaDB client | `db` on MySQL |
   | 0403 | `redis`: a Redis and Valkey client | cache, queues, sessions, broadcasting and locks on Redis |
   | 0404 | `sigv4`, and `s3`, `sqs`, `ses` on it | `storage` on S3, queues on SQS, mail through SES; Laravel Cloud's buckets |
   | 0405 | `jinja`: a template engine, a MiniJinja-compatible subset | views and mail templates |
   | 0406 | Server-side rendering for Inertia | `INERTIA_SSR` |
   | 0407 | `time` and `tzdata`: IANA time zones, spans and zoned arithmetic on ADR 0390's civil types | Carbon-style dates in a zone, the scheduler's zones, the `date` filter, date validation |
   | 0408 | `args`: a command-line parser | `laravel` commands (`serve`, `migrate`, `queue:work`, `make:*`) |
   | 0409 | `idna`, `url` and `validate`: the formats (e-mail, URL, IP, UUID, ULID, file types) | the rules the port's `Rules` lacks |
   | 0410 | `fake`: fake data | model factories, seeders |
   | 0411 | `inflect`: English plurals and singulars | `Str::plural`, table and relation names, `make:*` |

2. Decision 0008 keeps `lib/` (core, std, kernel) for what every CeeSafe program may need and what the compiler
   embeds. Everything above is application-level, and changes on its own schedule, so none of it goes in `lib/`.
3. The organisation already has two homes for libraries: **CeeSafeLibs** (one repository, many small packages, no C
   of its own, GPL-2.0-only with an OpenSSL exception: json, regex, tls, sha256, encoding, ...) and **a repository
   per network client** (PostgresClient, sqlite, httpclient, mailserver), each with its own release cadence and a
   server to test against.

## 2. Decision

1. **Where each lives.**
   - CeeSafeLibs, one package each: `pool`, `sigv4`, `jinja`, `time`, `tzdata`, `args`, `idna`, `url`,
     `validate`, `fake`, `inflect`. They
     need no server to test and depend only on lib/std and other CeeSafeLibs packages.
   - A repository of its own, as PostgresClient: `CeeSafe/MySQLClient` (package `mysql`), `CeeSafe/RedisClient`
     (package `redis`), `CeeSafe/aws` (packages `s3`, `sqs`, `ses`, which need httpclient). Each tests against a real
     server in CI.
   - In the port, not a library: Inertia's SSR gateway (ADR 0406), the validation rules and their messages (ADR
     0409 §2.4), read/write splitting and sticky writes (ADR 0401 §2.5), `for_humans` (ADR 0407 §2.6).
2. **Shared rules for all of them**, as ADR 0369 did for `regex`: CeeSafe only, no `unsafe` and no C beyond what a
   documented contract in CeeSafeLibs' `tls` or lib/std already allows; every allocating call returns
   `Result<…, AllocError>` (or an error type that carries it), never panics, so a caller chooses `out-of-memory`
   (ADR 0261); `ceesafec test` natively and with `--interp`, and `--sweep alloc` clean; an oracle outside the code
   under test (§5 of each ADR); a dependency on another CeeSafeLibs package by path inside CeeSafeLibs, and on
   anything outside by git `rev` (CEESAFE_GAPS.md's PostgresClient row is the lesson: no `../../` paths).
3. **The build order**, for Laravel's Phase 5 (events, queues, mail, notifications, cache, broadcasting) and then
   Phase 6. Events and the sync queue need no new library; the rest does:

   | Order | Library | Why there |
   |---|---|---|
   | 1 | `pool` (0401) | The database queue's worker, the database cache store and its locks, and every request hold a connection between awaits. Without a pool each of them opens one (a TLS handshake on PostgreSQL), and `sqlite::memory:` cannot be shared, so the queue's and cache's tests cannot use it. Small, and 0403 builds on it. |
   | 2 | `jinja` (0405) | Mail is views: `mail.order-shipped`, and Laravel's own `laravel::mail.layout`, `message` and `components` are templates with `extends`, `block`, `macro` and `call`. Notifications' mail channel renders the same. The largest library here, so start it early, in parallel with 1. |
   | 3 | `time` (0407), after ADR 0390's civil types | Named zones for the `date(tz=…)` filter in mail, the scheduler's zones (now a fixed offset), `date_format` validation; ADR 0390 already gives civil dates, RFC 3339 and formatting. |
   | 4 | `redis` (0403) | The production backend of cache, queue, sessions, locks and broadcasting (pub/sub). Phase 5 can ship on the database drivers; Redis is the first thing a deployed app asks for after. |
   | 5 | `args` (0408) | `queue:work --queue=high,default --tries=3 --timeout=60`, `queue:retry all`, `cache:clear store`. The port's `Signature` parser (`src/console.cee`) works meanwhile. |
   | 6 | `inflect` (0411), `fake` (0410) | Small; the port's stopgaps (`schema.cee`'s regular plural, `faker.cee`) work. `make:job`, `make:mail` and `make:notification` want `inflect`. |
   | 7 | `sigv4` and `aws` (0404) | Phase 6: queues on SQS, mail through SES, storage on S3. `sigv4` alone earlier if Laravel Cloud storage is ported. |
   | 8 | `idna`, `url`, `validate` (0409) | Phase 4's rules work; the formats (`email` with IDNA, `url`, files) are breadth. |
   | 9 | `mysql` (0402) | Phase 6; PostgreSQL and SQLite cover the port's tests. The largest client. |
   | — | SSR (0406) | No library: a small gateway in the port, whenever Inertia SSR is wanted. |

4. **Not covered by 0401 to 0411, and needed by Phase 5:** an SMTP client (the plan's "mail over SMTP"; mailserver
   is a server, and Laravel for Rust ships Resend and SES, not SMTP), and a MIME writer for multipart messages with
   attachments and inline `cid:` images (SES's raw form needs it too). They are small and are the mail port's to
   propose, probably in the mailserver repository, which already reads MIME.

## 3. Alternatives

- **One `laravel-support` package holding all of them**: one place to look, but every program that wants a template
  engine or a time zone would depend on Laravel's port, and the network clients would share one release cadence.
- **Bind the Rust crates or C libraries** (hiredis, libmysqlclient, the AWS C SDK): fast to start, but C with
  `unsafe` bindings where a safe design exists (AGENTS.md), and none of it runs in the interpreter.
- **Everything in CeeSafeLibs**, the clients included: possible, but CeeSafeLibs has no dependency outside itself
  today, and `aws` needs httpclient; the clients also want a server in CI that the other packages do not.

## 4. Consequences

- Eleven new CeeSafeLibs packages and three new repositories, each with its own ADR's tests.
- Licences: CeeSafeLibs is GPL-2.0-only with the OpenSSL exception. Code from Apache-2.0 projects (MiniJinja, the
  AWS SDKs, `idna`) cannot be copied into a GPL-2.0-only package; their behaviour is used as an oracle that runs
  outside the repository (as `regex` ran Rust's crate from `tools/rust-oracle`). Data with its own licence (tzdb:
  public domain; Unicode's IDNA tables: Unicode licence; word lists) is named in each ADR.

## 5. Testing

Each ADR names its own oracle. This ADR is tested by the port: each library is done when the port's stopgap it
replaces is deleted and the port's tests, and its differential comparison with Laravel for Rust, still pass.

## 6. Size estimate

About 40,000 to 50,000 lines of CeeSafe with tests, of which `jinja`, `mysql`, `time` and `aws` are two thirds.
The per-ADR figures are in each §6.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **The homes of §2.1** (pure libraries in CeeSafeLibs, network clients in their own repositories)? Recommended:
   **yes**, as `regex` and PostgresClient already are.
2. **The order of §2.3** (`pool`, `jinja`, `time`, `redis` for Phase 5)? Recommended: **yes**; `pool` and `jinja`
   can be built at the same time.
3. **An SMTP client and a MIME writer** (§2.4): a further ADR from the mail port, in mailserver's repository?
   Recommended: **yes**, before Phase 5's mail.

**Answered 2026-12-17.** All three as recommended; ADR 0407 was narrowed to build on ADR 0390's civil types
(lib/core) and `TimeZone` (lib/std), so `time` adds the IANA zones, spans, `Zoned`, parsing and RFC 9557 only.
