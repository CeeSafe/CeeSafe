# ADR 0402 — A MySQL and MariaDB client: CeeSafe/MySQLClient

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: a new repository, `CeeSafe/MySQLClient`, package `mysql`, beside PostgresClient. Depends on lib/std
  (`AsyncTcpStream`, `AsyncUnixStream`, `Sha1`, `Sha256`, `Montgomery`) and CeeSafeLibs' `tls` (TLS through
  OpenSSL 3, as PostgresClient's). No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md: "MySQL client — `db` with MySQL (PostgreSQL and SQLite clients exist)". Laravel for Rust's
   `database-mysql` feature uses `mysql_async`, for MySQL and MariaDB alike (`database.md`): `mysql://` URLs with
   `ssl-mode=REQUIRED` and the other query options, `insert_returning_id` reading the auto-increment id, stored
   procedures with several result sets (`select_result_sets`), JSON columns, `DECIMAL` read exactly
   (`laravel::numeric::Decimal`), microsecond times, and `db::is_lost_connection`.
2. The port's driver layer (`src/db.cee`) is an enum `Link` of `sqlite.Connection` and `postgres.PgConnection`,
   with `?` placeholders sent as they are to MySQL's prepared statements; its grammar (`src/grammar.cee`) already
   has the shape for a third dialect.
3. MySQL 8 authenticates with `caching_sha2_password` by default. Its fast path is a SHA-256 scramble; its full path
   (the first login after a server restart) sends the password over TLS or a Unix socket, or, on plain TCP,
   encrypted with the server's RSA key (OAEP). Local development (Docker, Laravel's default `127.0.0.1:3306`) is plain
   TCP, so a client without the RSA path fails there, intermittently.
4. Lesson from the PostgresClient row of the gap list: a failed `connect` must keep the server's error code,
   SQLSTATE and message.

## 2. Decision

```ceesafe
let options = MyOptions.parse("mysql://app:secret@127.0.0.1:3306/app?ssl-mode=preferred")?;
var c = await MyConnection.connect(borrow options)?;                     // Result<MyConnection, MyError>
let done = await c.execute("UPDATE users SET name = ? WHERE id = ?", params)?;   // MyDone { affectedRows, lastInsertId, warnings }
let rows = await c.query("SELECT id, name FROM users WHERE id > ?", params)?;    // MyRows: columns, then rows of MyValue
let sets = await c.queryAll("CALL report(?)", params)?;                 // Vector<MyResult>, one per result set
var s = await c.prepare(sql)?;  await c.run(borrow s, params)?;  await c.closeStatement(s)?;
await c.unprepared("SET time_zone = '+00:00'")?;                        // text protocol, one statement
await c.ping()?;  await c.reset()?;                                     // for ADR 0401's check and return
await c.close()?;
```

1. **Protocol**: the client/server protocol 10 handshake with `CLIENT_PROTOCOL_41`, `SECURE_CONNECTION`,
   `PLUGIN_AUTH`, `CONNECT_WITH_DB`, `DEPRECATE_EOF`, `MULTI_RESULTS` and `PS_MULTI_RESULTS`; TLS by `SSLRequest`
   (`ssl-mode` `disabled`, `preferred`, `required`, `verify_ca`, `verify_identity`, as MySQL's own client); Unix
   sockets (`socket=` in the URL). Character set `utf8mb4` only, collation the server's default for it.
2. **Authentication**: `mysql_native_password` (SHA-1), `caching_sha2_password` (fast path; full path over TLS or a
   socket in clear, and on plain TCP with the server's RSA public key, asked for with `get-server-public-key` and
   used with RSA-OAEP-SHA-1, written in this package on lib/std's `Montgomery`: a public-key operation, so constant
   time does not matter), `auth_switch` between them, and MariaDB's `client_ed25519` left out (§7.3).
3. **Statements**: `query` and `execute` with parameters use the binary protocol (`COM_STMT_PREPARE`,
   `COM_STMT_EXECUTE`, `COM_STMT_CLOSE`), keeping a small per-connection cache of prepared statements keyed by the
   SQL (`statementCache` in the URL, 0 turns it off for proxies); without parameters, the text protocol. Several
   result sets are read in order; `query` takes the first and drains the rest.
4. **Values**: `MyValue` is `Null`, `Int(i64)`, `UInt(u64)`, `Float(f32)`, `Double(f64)`, `Decimal(String)` (the
   exact text), `Text(String)`, `Bytes(Vector<u8>)`, `Date(MyDate)`, `DateTime(MyDateTime)` with microseconds,
   `Time(MyTime)` (signed, days), `Json(String)`, `Bit(u64)`. Columns carry name, table, type, flags (unsigned,
   binary, nullable) and decimals. No conversion to a time zone: `DATETIME` is civil, as the server stores it.
5. **Errors**: `MyError` has a `kind` (`Io`, `Tls`, `Auth`, `Server`, `Protocol`, `Alloc`, `ConnectionLost`), and
   for a server error its `code` (1045, 1049, ...), `sqlState` and `message`, on `connect` too. `isLostConnection()`
   answers Laravel's `is_lost_connection`: socket errors, `ConnectionLost`, and the codes 2006, 2013, 1927, 4031
   and a read-only server's 1290 / 1836 after a failover.
6. **Out of the first version**: compression, `LOAD DATA LOCAL INFILE` (refused: it lets a server read client
   files), the X protocol, replication, query attributes, cursors (`COM_STMT_FETCH`), MariaDB's ed25519 and GSSAPI
   plugins, a pool (ADR 0401's is used).

## 3. Alternatives

- **libmysqlclient or libmariadb through C**: complete and fast, but C with `unsafe` bindings, a GPL or LGPL client
  library to link, and blocking calls (each in `Async.blocking`, as SQLite's are now).
- **No RSA path, TLS required for `caching_sha2_password`** (§2.2): 200 lines less, but logins fail on plain TCP
  after every server restart; or `allowPublicKeyRetrieval` delegated to `pkey` through OpenSSL: possible, but the
  RSA public operation is small in CeeSafe and keeps `pkey` out.
- **Text protocol only, with parameters interpolated client-side** (as PHP's PDO emulation): one protocol less, but
  quoting in the client is where SQL injection lives; the binary protocol sends values apart.

## 4. Consequences

- Safety: no `unsafe` or C in the package; TLS through `tls`'s documented contract. Values are bounded by the packet
  lengths the server sends, checked against `maxPacket` (default 64 MiB) before allocating.
- The port gains a third `Link` and a MySQL grammar; `DB_CONNECTION=mysql` and `mariadb` work.
- Licence: the package is the organisation's (its licence as PostgresClient's). MySQL's documentation of the
  protocol is used as a specification; no code is taken from MySQL, MariaDB or `mysql_async`.

## 5. Testing

- The oracle is the real server: MySQL 8.0 and 8.4 LTS and MariaDB 10.11 and 11.4 in CI, run as the gap list's
  PostgreSQL is (a throwaway server in a temporary directory). Each type round-trips through both protocols, with
  edge values (zero dates, `TIME` of -838:59:59, `DECIMAL(65,30)`, 16 MB `LONGBLOB`, 4-byte UTF-8).
- Authentication: each plugin, the full `caching_sha2_password` path after `FLUSH PRIVILEGES` on TCP, TLS and a
  socket; wrong passwords; `auth_switch`.
- `mysql_async`'s decoding of the same rows, from a small Rust program in `tools/oracle`, compared value by value.
- The packet reader under a fuzzer (truncated and oversized packets must error, never trap); `--sweep alloc`.
- The port's database suite, run on MySQL as it runs on PostgreSQL.

## 6. Size estimate

About 5,000 to 7,000 lines, with 3,000 of tests. Three to four person-weeks.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **Its own repository, `CeeSafe/MySQLClient`**, as PostgresClient? Recommended: **yes**.
2. **The RSA path of `caching_sha2_password` in the first version**, in CeeSafe on `Montgomery`? Recommended:
   **yes** (§1.3).
3. **MariaDB's `client_ed25519` later?** Recommended: **yes, later**: MariaDB's default is still
   `mysql_native_password`.
4. **The binary protocol with a per-connection statement cache by default**? Recommended: **yes**, as `mysql_async`
   does, with `statementCache=0` for ProxySQL-style poolers.
