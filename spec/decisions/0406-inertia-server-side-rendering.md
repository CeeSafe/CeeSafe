# ADR 0406 — Server-side rendering for Inertia: a gateway in the port, no CeeSafe library

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: the Laravel port (`src/inertia.cee`, a new `src/inertia_ssr.cee`), on httpclient. Nothing in the compiler,
  lib/, or CeeSafeLibs. This ADR records why, so the gap list can close the row.

## 1. Context

1. CEESAFE_GAPS.md: "Server-side rendering for Inertia — `INERTIA_SSR` (needs a Node process to render React)".
2. How Laravel for Rust does it (`inertia.md`, "Server-side rendering"; `laravel-rust-http`'s `inertia/mod.rs`,
   `HttpGateway` from `inertia-laravel-rust`): with `INERTIA_SSR=true`, the page object is POSTed as JSON to an SSR
   server, which answers `{"head": [...], "body": "..."}`; the head elements join the root view's `<head>` (the
   ones Laravel's head metadata already owns are dropped) and the body replaces the empty root `<div>`. In
   production the server is `node bootstrap/ssr/app.js`, which the operator runs beside the binary (or Laravel Cloud
   runs); in development Vite's dev server renders, found through `public/hot`. If the server is unreachable or a
   page fails, the page renders on the client as usual. Outside debug mode the bundle's existence is checked once at
   start.
3. So Laravel for Rust does not run JavaScript itself, and does not start or supervise Node: it is an HTTP client of
   a process someone else runs. The React code is the application's, built by Vite.
4. The port already has the page object (`Inertia.render`), the root view and head handling (`src/inertia.cee`,
   `src/view.cee`), and httpclient exists in the organisation.

## 2. Decision

1. **No JavaScript engine and no Node supervision in CeeSafe.** Rendering React needs a JavaScript runtime with the
   application's bundle; embedding one (V8, QuickJS) would be a large C dependency with `unsafe` bindings, and
   writing one is out of all proportion. Laravel does not do it either.
2. **An `SsrGateway` in the port**, Laravel for Rust's `HttpGateway`:
   `async fn render(borrow this, page: borrow JsonValue) -> SsrResult?`, which POSTs to `http://127.0.0.1:13714/render`
   (Inertia's default, configurable), or in debug to the Vite URL in `public/hot` + `/__inertia_ssr`; parses
   `head` and `body`; and returns null on any failure (connection refused, timeout of 5 s, a non-2xx, bad JSON), so
   the page falls back to client rendering, with a log line at `warning`.
3. **The bundle check**: `bootstrap/ssr/app.js` must exist when `INERTIA_SSR` is on and debug is off, checked once at
   boot as Laravel for Rust does; in debug each request checks `public/hot`.
4. **Running Node** stays the operator's (a process manager, a container, Laravel Cloud). The port's `laravel` command
   may later offer `inertia:start-ssr`, which spawns `node bootstrap/ssr/app.js` with lib/std's `ChildProcess`
   (ADR 0169) and waits on it, as PHP Laravel's command does; that is a convenience, not part of this ADR.

## 3. Alternatives

- **Embed a JavaScript engine** (QuickJS through C, or V8): self-contained deployment, but C and `unsafe`, a large
  dependency, and React's server renderer expects Node's APIs (streams, `TextEncoder`), which QuickJS lacks.
- **Supervise Node from the application** (spawn and restart it): one process to deploy, but process supervision is
  the deployment's job, and httpserver's supervisor (worker processes) is for CeeSafe workers.
- **A CeeSafeLibs `inertia` package** holding the protocol and the gateway: the protocol is a few hundred lines and
  Laravel-specific in its head merging; it can move out if a second framework wants it.

## 4. Consequences

- `INERTIA_SSR=true` works as in Laravel for Rust, with the same fallback.
- Safety: nothing new; httpclient's HTTP, `json`'s parser on the answer, sizes bounded (1 MiB answer by default).
- Licence: nothing taken in; Inertia's SSR protocol is its documentation and `inertia-laravel-rust`'s behaviour.

## 5. Testing

- The port's tests with a fake SSR server (an httpserver route in the test) that returns head and body, fails,
  times out, or answers garbage: the rendered page or the client-side fallback each time.
- Differential: the skeleton with `npm run build:ssr` and `node bootstrap/ssr/app.js` running, the welcome page
  from the Rust skeleton and from the port compared byte for byte, as `differential/` already does without SSR.

## 6. Size estimate

About 200 to 300 lines in the port, with 300 of tests. Two to three days.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **No JavaScript engine in CeeSafe for this**? Recommended: **yes** (§2.1).
2. **The gateway in the port, not a library**? Recommended: **yes**, until a second user appears.
3. **Leave running Node to the operator**, with a possible `inertia:start-ssr` convenience later? Recommended:
   **yes**.
