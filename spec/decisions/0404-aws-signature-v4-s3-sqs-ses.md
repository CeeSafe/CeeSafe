# ADR 0404 — AWS Signature Version 4, and S3, SQS and SES clients on it

- Status: **Accepted** by the owner, 2026-12-17 (as recommended, with the recommended answers), asked for by the
  Laravel for Rust port (CeeSafe/laravel, CEESAFE_GAPS.md)
- Scope: CeeSafeLibs' `sigv4` (new; lib/std's `Sha256`, `HmacSha256` and `encoding`'s hex only), and a new
  repository `CeeSafe/aws` with packages `aws_core` (credentials, endpoints, errors, a small XML reader), `s3`, `sqs`
  and `ses`, on httpclient and `json`. No change to the language, lib/core or lib/std.

## 1. Context

1. CEESAFE_GAPS.md lists three blockers: "S3 client — `storage` on S3", "SQS client — queues on SQS", "SES client —
   mail through SES". Laravel for Rust uses the AWS SDK for Rust for each, behind the `s3`, `sqs` and `ses` features.
2. What it uses (`filesystem.md`, `queues.md`, `mail.md`, `laravel-rust-http`'s `storage/s3.rs`):
   - S3: `put_object`, `get_object`, `head_object`, `delete_object`, `copy_object`, `list_objects_v2`, multipart
     upload (create, upload part, complete, abort), presigned GET and PUT URLs (`temporary_url`,
     `temporary_upload_url`, up to seven days); `AWS_ENDPOINT`, `AWS_USE_PATH_STYLE_ENDPOINT` and `AWS_URL` for
     R2, Spaces and MinIO.
   - SQS: send (delay, FIFO message group and deduplication id), receive with long polling and the receive count,
     delete, change visibility, queue URL by name (`SQS_PREFIX`, `SQS_SUFFIX`), queue size; payloads up to 1 MiB.
   - SES: send one message with a configuration set (`SES_CONFIGURATION_SET`).
   - Credentials: `AWS_ACCESS_KEY_ID`, `AWS_SECRET_ACCESS_KEY`, `AWS_SESSION_TOKEN`, else "the SDK's default
     chain, such as an EC2 or ECS IAM role".
3. Every AWS request is signed with Signature Version 4: an HMAC-SHA-256 chain over a canonical form of the request.
   lib/std has both primitives. Laravel for Rust's own Laravel Cloud disk (`storage/laravel_cloud.rs`) already signs
   by hand with `hmac`: the signer alone is small and has users of its own.
4. SQS has spoken JSON (the AWS JSON 1.0 protocol) since 2023, and SES's v2 API is JSON over REST; only S3 answers
   in XML. httpclient (HTTP/1.1, 2 and 3, TLS) exists in the organisation; CeeSafe has no XML library.

## 2. Decision

```ceesafe
// sigv4 (CeeSafeLibs)
let key = SigningKey.derive(borrow credentials, "20261217", "eu-west-1", "s3")?;   // cacheable for a day
var request = SignableRequest.create("PUT", "https://bucket.s3.eu-west-1.amazonaws.com/reports/a.pdf")?;
request.header("content-type", "application/pdf")?;
SigV4.sign(borrow mut request, borrow credentials, "eu-west-1", "s3", at, PayloadHash.Sha256(digest))?;
let url = SigV4.presign("GET", objectUrl, borrow credentials, "eu-west-1", "s3", at, 300)?;     // String

// aws (CeeSafe/aws)
let config = AwsConfig.fromEnvironment()?;                       // region, endpoint overrides, credential chain
let s3 = S3Client.create(borrow config, S3Options.bucket("acme").pathStyle(false))?;
await s3.put("reports/a.pdf", bytes, PutOptions.contentType("application/pdf"))?;
let object = await s3.get("reports/a.pdf")?;                     // S3Object? { body, contentType, length, etag, lastModified }
let page = await s3.list("reports/", continuation)?;
var upload = await s3.startMultipart("videos/v.mp4", options)?;  // then uploadPart, complete or abort
let sqs = SqsClient.create(borrow config)?;
let url = await sqs.queueUrl("emails-production")?;
await sqs.send(url.view(), body, SendOptions.delaySeconds(30))?;
let messages = await sqs.receive(url.view(), ReceiveOptions.waitSeconds(20).max(1))?;
let ses = SesClient.create(borrow config)?;
await ses.sendRaw(mime, SesOptions.configurationSet("transactional"))?;
```

1. **`sigv4`** in CeeSafeLibs: canonical request (URI encoding per segment, S3's single encoding, sorted query,
   lower-case trimmed headers, signed-header list), string to sign, the derived key, the `Authorization` header with
   `x-amz-date`, `x-amz-content-sha256` and `x-amz-security-token`; query-string presigning with
   `X-Amz-Expires` up to 604800; `UNSIGNED-PAYLOAD`. Times are `UnixTime`, formatted here (no `time` dependency).
   Streaming chunked signing (`aws-chunked`) is out: multipart covers large uploads.
2. **Credentials** (`aws_core`), tried in order: the environment, the shared files (`~/.aws/credentials` and
   `config`, static keys of a profile), ECS's container endpoint (`AWS_CONTAINER_CREDENTIALS_RELATIVE_URI` or
   `_FULL_URI` with its token), EC2's instance metadata (IMDSv2, with its session token). Temporary credentials are
   refreshed five minutes before they expire. `AssumeRoleWithWebIdentity` (EKS) and SSO are out (§7.3).
3. **S3**: the calls of §1.2, virtual-host and path style, custom endpoints, `AWS_URL` for public URLs; errors read
   from S3's XML (`Code`, `Message`, `RequestId`). The XML reader is `aws_core`'s own: elements, text and the five
   entities and character references, no DTDs, no external entities, depth-limited, enough for S3's answers.
4. **SQS** on the JSON protocol: `SendMessage`, `ReceiveMessage` (with `ApproximateReceiveCount`), `DeleteMessage`,
   `ChangeMessageVisibility`, `GetQueueUrl`, `GetQueueAttributes`, `PurgeQueue`. Laravel's 15-minute delay limit,
   overflow to a cache and FIFO naming are the port's.
5. **SES** v2: `SendEmail` with `Content.Raw` (the MIME message the port's mail builds) and a configuration set.
6. **Errors**: one `AwsError` with `kind` (`Credentials`, `Http`, `Service` with code and request id, `Throttled`,
   `Decode`, `Alloc`), and retries with jittered backoff for throttling and 5xx, three attempts, as the SDKs' standard
   mode.

## 3. Alternatives

- **The AWS SDK's C libraries** (aws-c-auth, aws-c-s3): complete, but C, and a large build.
- **Everything in CeeSafeLibs**: `s3`, `sqs` and `ses` need httpclient, which is not in CeeSafeLibs; the signer does
  not, so it can live there and serve Laravel Cloud and other S3-compatible code without the clients.
- **A generated client from AWS's Smithy models**: every operation for free, but a generator and its runtime is a
  project of its own; three services' dozen calls are written by hand in less.
- **SQS's older XML (query) protocol**: needed only for very old endpoints and emulators; ElasticMQ and LocalStack
  speak JSON.

## 4. Consequences

- Safety: no `unsafe` or C; TLS is httpclient's. Secrets (the secret key, derived keys) are wiped after use with
  lib/std's value barrier, as `HmacSha256` already wipes its state (ADR 0194).
- The port can add the `s3` disk, the `sqs` queue connection and the `ses` mailer, and Laravel Cloud's storage on
  `sigv4` alone.
- Licence: AWS's documentation is used as the specification. The SigV4 test suite and the SDKs are Apache-2.0, which
  a GPL-2.0-only CeeSafeLibs package cannot take in; their vectors are run by an oracle tool, not copied (§5).

## 5. Testing

- `sigv4`: vectors produced by `tools/oracle` with botocore's signer (or aws-sigv4 in Rust) for a few hundred
  generated requests (methods, paths needing encoding, repeated and empty query keys, header folding, session
  tokens, presigning), compared byte for byte; run in CI, not committed. AWS's published examples in the
  documentation for S3 presigning, by hand.
- Clients: MinIO for S3, ElasticMQ or LocalStack for SQS and SES, in CI; the port's storage, queue and mail tests
  against them. A smoke test against real AWS with a throwaway account, run by hand before a release.
- The XML reader under a fuzzer; `--sweep alloc` everywhere.

## 6. Size estimate

`sigv4` 500 to 700 lines; `aws_core` (credentials, XML, retries) 1,200; `s3` 1,500; `sqs` 500; `ses` 300. About
4,000 to 4,500 lines, with 2,500 of tests. Three person-weeks.

## 7. Questions for the owner (answered 2026-12-17: each as recommended)

1. **`sigv4` in CeeSafeLibs and the clients in a new `CeeSafe/aws` repository**? Recommended: **yes**.
2. **SQS on the JSON protocol only**? Recommended: **yes**.
3. **Web identity (EKS) and SSO credentials later**? Recommended: **yes, later**: they need STS, whose answer is
   XML and whose flow is a feature of its own; the environment, files, ECS and EC2 cover Laravel's documented cases.
4. **No streaming (`aws-chunked`) signing**, multipart instead? Recommended: **yes**.
