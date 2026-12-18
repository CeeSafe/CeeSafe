# ADR 0416 — An SMTP client and a MIME writer: CeeSafeLibs' `smtp` and `mime`

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md), as ADR 0400's question 3 (accepted 2026-12-17) asked
- Scope: two new CeeSafeLibs packages: `mime` (writing RFC 5322 messages with MIME parts) and `smtp` (an async SMTP
  submission client). They depend on lib/std (`AsyncTcpStream`, `Random`, `UnixTime` and ADR 0390's
  `OffsetDateTime` for the `Date` header), CeeSafeLibs' `encoding` (base64) and `tls` (STARTTLS and implicit TLS).
  No change to the language, lib/core or lib/std.

## 1. Context

1. ADR 0400 §2.4: Phase 5's mail needs an SMTP client and a MIME writer, which neither the gap list nor ADRs 0401 to
   0411 cover. The porting plan's Phase 5 says "mail over SMTP"; the CeeSafe mail server (CeeSafe/mailserver) is a
   server, which reads MIME but does not write messages for submission or speak to another server as a client
   through an API a program can call.
2. Laravel for Rust's mail (`mail.md`): a `Message` with from, to, cc, bcc, reply-to, subject, an HTML body (a
   rendered view, ADR 0405), a text body, attachments (bytes or files, with a name and type), inline images referred
   to as `cid:logo`, and extra headers; transports `log`, `resend` (an HTTP API), `ses` (ADR 0404, which sends the
   raw MIME message), `failover`, and custom transports ("Laravel does not bundle an SMTP transport out of the box,
   though applications and packages may add one"). PHP Laravel's default mailer is SMTP, so the port's users expect
   one, and local development uses Mailpit or Mailhog over SMTP.
3. So two pieces are missing: building the bytes of a message (needed by SMTP and by SES's raw form, and by any
   transport that takes MIME), and handing those bytes to a submission server.

## 2. Decision

```ceesafe
// mime
var m = MailMessage.create()?;
m.from(Mailbox.named("Acme", "hello@acme.test")?)?;
m.to(Mailbox.address("ana@example.com")?)?;
m.subject("Your order has shipped — № 42")?;
m.text(textBody)?;  m.html(htmlBody)?;
m.inline("logo", "image/png", logoBytes)?;           // referred to as cid:logo in the HTML
m.attach("invoice.pdf", "application/pdf", pdfBytes)?;
m.header("X-Mailer-Tag", "orders")?;
let bytes = m.write(Clock.utcNow())?;                // Result<Vector<u8>, MimeError>: CRLF, 7-bit or 8BITMIME-safe
let envelope = m.envelope()?;                        // sender and every recipient, bcc included

// smtp
let options = SmtpOptions.parse("smtp://user:secret@mail.example.com:587?tls=starttls")?;
var c = await SmtpClient.connect(borrow options)?;   // EHLO, STARTTLS, EHLO again, AUTH
await c.send(borrow envelope, bytes.view())?;        // MAIL FROM, RCPT TO each, DATA with dot-stuffing
await c.quit()?;
```

1. **`mime`** writes a message as RFC 5322 and RFC 2045 to 2049 say: the structure is `multipart/mixed` (attachments)
   around `multipart/related` (inline parts) around `multipart/alternative` (text, then HTML), each level only when
   needed; `Date` (from 0390's `OffsetDateTime`, RFC 5322's form), `Message-ID` (random, at the sender's domain),
   `MIME-Version`; headers folded at 78 columns, non-ASCII header text as RFC 2047 encoded words (UTF-8, `B` or `Q`,
   whichever is shorter), address display names quoted or encoded, attachment names as RFC 2231 parameters; bodies
   as quoted-printable for text (UTF-8) and base64 for binary, lines at most 76 characters. Boundaries are random
   and checked not to occur in the parts. Bcc recipients are in the envelope, never in the headers. A header name or
   value with CR or LF from the caller is refused (`MimeError.HeaderInjection`).
2. **`smtp`** is a submission client (RFC 5321, RFC 6409): implicit TLS (`smtps://`, port 465) or STARTTLS (required
   or opportunistic, `tls=` in the URL), certificate verification through `tls`; EHLO with the extensions read:
   `SIZE` (a message over the limit fails before sending), `8BITMIME`, `SMTPUTF8`, `PIPELINING` (recipients sent in
   one write), `ENHANCEDSTATUSCODES`, `AUTH` with `PLAIN` and `LOGIN` (only over TLS unless the options allow
   otherwise) and `XOAUTH2`; `RSET` between messages so one connection sends several; timeouts per command (5 min for
   DATA's end, RFC 5321 §4.5.3.2's). `SmtpError` keeps the reply code, the enhanced status and the server's text,
   and says whether it is permanent (5xx) or temporary (4xx), so Laravel's failover and queue retries can choose.
3. **Recipients refused one by one**: if some `RCPT TO` are refused and others accepted, `send` delivers to the
   accepted ones and returns their list and the refusals, as PHP's mailers report it; if all are refused, it fails.
4. **The port** builds a `MailMessage` from a mailable (rendered views, attachments), adds an `smtp` mailer reading
   `MAIL_HOST`, `MAIL_PORT`, `MAIL_USERNAME`, `MAIL_PASSWORD`, `MAIL_SCHEME` (PHP Laravel's names), and gives the
   same bytes to SES (ADR 0404) and to the `log` mailer.
5. **Out of the first version**: DKIM signing (a `pkey` signature over canonicalized headers; a later addition),
   S/MIME and PGP, reading MIME (mailserver has its own reader), SMTP pipelining of DATA (`CHUNKING`/`BDAT`), LMTP,
   and connection pooling (ADR 0401 can pool `SmtpClient`s later).

## 3. Alternatives

- **In the mailserver repository**: it reads MIME and speaks SMTP as a server, and CeeSafeLibs was written for it;
  but the port would depend on the whole mail server's repository to send one message. CeeSafeLibs' packages are the
  pieces mailserver itself is built from, so the client and the writer belong with them, and mailserver may use
  them (a bounce, a forward).
- **Only an HTTP transport (Resend, SES)**, as Laravel for Rust: no SMTP code, but no local development with
  Mailpit, and no self-hosted mail, which PHP Laravel's users rely on.
- **The writer inside the port**: smaller, but SES, SMTP and other programs (alerts from a server, the compiler's
  tools) want the same bytes, and header encoding is where mail goes wrong.

## 4. Consequences

- The port can send mail in Phase 5 over SMTP and, later, SES, with one message builder.
- Safety: no `unsafe` or C beyond `tls`'s documented contract; header injection refused at the API; replies from the
  server are bounded (a line at most 2,048 bytes, a multi-line reply at most 100 lines) before allocating.
- Licence: the RFCs are the specification; no code is taken from other mailers.

## 5. Testing

- `mime`: messages written by the package parsed by Python's `email` package (policy `SMTP`, strict) from
  `tools/oracle`, every header and part compared with what was given; RFC 2047 and 2231 encodings decoded by Python
  and by mailserver's reader; lines' lengths and CRLFs checked; boundaries not in the parts.
- `smtp`: a scripted fake server in the tests (every reply code, multi-line replies, a refused recipient, a dropped
  connection, `SIZE` too small, STARTTLS refused when required); against a real server in CI: Mailpit (no auth),
  and Postfix or mailserver with STARTTLS and AUTH; the received message compared byte for byte.
- `--sweep alloc` for both.

## 6. Size estimate

`mime` about 1,200 lines, `smtp` about 1,000, with 1,500 of tests. Two person-weeks.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **Both in CeeSafeLibs** (`mime`, `smtp`), rather than in the mailserver repository? Recommended: **yes** (§3).
2. **A submission client only** (to a relay or provider on 587 or 465), not direct delivery by MX lookup? Recommended:
   **yes**: delivery to the world is a mail server's job, with queues and retries mailserver has.
3. **DKIM later**? Recommended: **yes, later**: providers and relays sign for the sender.
4. **Partial delivery when only some recipients are refused** (§2.3)? Recommended: **yes**, with the refusals returned.
