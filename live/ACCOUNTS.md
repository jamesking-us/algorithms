# Accounts and leaderboards

What the service promises the site, beside live lectures. The site works without any of this: progress
is kept in the reader's browser. An account adds two things: the same progress on every device, and a
place on a leaderboard.

## What is kept, and what is not

- No email address, no real name, no picture, no IP address.
- For each account: a one-way hash of "which provider, which account number there" mixed with a secret
  only the service holds (`ACCOUNT_PEPPER`); a generated handle such as `Patient Heap 4821`; when it
  was made; the progress record (the same JSON the browser keeps, see `web/site/src/lib/progress.ts`);
  and the points worked out from it.
- Sessions are kept as hashes of their tokens.
- `DELETE /me` removes all of it at once.

A reader never types a name: handles are made by the service from two word lists and a number.

## Points

The service does not invent rules: it imports `web/site/src/lib/score.ts` and
`web/site/src/lib/progress.ts` and calls `clean`, `merge` and `standing` from them, so the site and the
service cannot disagree. Only topics listed in `live/src/topics.json` count (made from the catalog by
`node live/scripts/topics.mjs`; a unit test of the site fails when it is out of date), and nothing dated
later than five minutes from now counts.

A record is made in the reader's browser, so someone determined can make one up. The limits above keep
a made-up record within what a real one could hold (80 points a topic); they do not prove it is real.

## Sessions and safety

- The session is a cookie, `va_session`: `HttpOnly; Path=/; SameSite=Lax; Max-Age=5184000` and `Secure`
  when the request came over https. It is set for the service's own host only. The site
  (`visualalgorithms.org`) and the service (`live.visualalgorithms.org`) are the same site to a browser,
  so `fetch(..., { credentials: 'include' })` from the site carries it.
- Every answer to an allowed origin carries `Access-Control-Allow-Origin: <that origin>`,
  `Access-Control-Allow-Credentials: true` and `Vary: Origin`. `OPTIONS` is answered for the methods and
  the `Content-Type` header used below.
- Every request that changes anything (`POST`, `PUT`, `DELETE`) must carry an `Origin` in
  `ALLOWED_ORIGINS`, or it is refused with 403. Bodies are JSON, at most 512 KB.
- Answers are JSON with `Cache-Control: no-store`. An error is `{ "error": "<word>" }` with a fitting
  status: `signed-out` 401, `forbidden` 403, `not-found` 404, `too-large` 413, `too-many` 429,
  `bad-request` 400.

## Signing in

| Request | Answer |
|---|---|
| `GET /accounts` | `{ "providers": ["google", "github"], "dev": false }`: the ways of signing in that are set up. `[]` when none is, and then the site offers no accounts at all. |
| `GET /auth/<provider>/start?return=<url>` | A redirect to the provider. `return` must begin with an origin in `ALLOWED_ORIGINS` (400 otherwise). A `va_state` cookie (HttpOnly, ten minutes) holds what the callback must be given back. |
| `GET /auth/<provider>/callback?code=…&state=…` | Checks the state, exchanges the code, reads the account number, finds the account or makes it, sets the session, and redirects to `return` with `#signed-in` added, or `#sign-in-failed` when anything went wrong. |
| `POST /auth/signout` | `{ "signedIn": false }`, and the session is gone. |
| `POST /auth/dev` `{ "as": "<name>" }` | Only when the service runs with `DEV_SIGNIN=1` **and** was reached on `127.0.0.1` or `localhost`: signs in as a made-up account of that name. For tests. 404 otherwise. |

Google is asked for the `openid` scope alone, GitHub for no scope: enough to learn an account number
and nothing else. The callbacks to register with them are
`https://live.visualalgorithms.org/auth/google/callback` and
`https://live.visualalgorithms.org/auth/github/callback`.

Secrets (`npx wrangler secret put <NAME>`): `ACCOUNT_PEPPER` (any long random text), `GOOGLE_CLIENT_ID`,
`GOOGLE_CLIENT_SECRET`, `GITHUB_CLIENT_ID`, `GITHUB_CLIENT_SECRET`. A provider is set up when both its
values and the pepper are present.

## The reader's own account

| Request | Answer |
|---|---|
| `GET /me` | `{ "signedIn": false }`, or `{ "signedIn": true, "handle", "since", "standing": { "points", "week", "watched", "passed", "level" }, "rank": { "all", "week" }, "classes": [{ "code", "name", "owner", "members" }] }`. `rank.week` is null for someone with no points this week. |
| `PUT /me/progress` with a progress record | The record is cleaned, merged with the one kept, and kept. Answers `{ "progress": <the merged record>, "standing", "rank" }`. Merging is the same in either order and harmless to repeat, so a browser may send its record whenever it likes and keep what comes back. |
| `POST /me/handle` | `{ "handle": "<a new one>" }`. At most 20 a day (429 after). |
| `DELETE /me` | `{ "signedIn": false }`. The account, its record, its memberships and the classes it started are gone. |

## Leaderboards

| Request | Answer |
|---|---|
| `GET /board?span=week` or `span=all` | `{ "span", "weekStart", "players", "top": [{ "rank", "handle", "points", "passed", "level", "you"? }], "you": { "rank", "points" } or null }`. The first 50; `you` is given to a signed-in reader, wherever they stand. Anyone may read it. |

Equal points share a rank. The week begins on Monday at midnight, universal time (`weekStart` of
score.ts). A reader's points for the week are worked out when their browser sends its record, so
someone who has not opened the site this week is not on the week's board.

## Classes

A class is a private board: a lecturer starts one and gives its six-letter code to the class.

| Request | Answer |
|---|---|
| `POST /classes` `{ "name" }` | `{ "code", "name" }`. The name is 1 to 60 characters once trimmed, with control characters removed; only members ever see it. One account may start 20 classes. The one who starts it is a member. |
| `GET /classes/<code>` | `{ "code", "name", "members", "member", "owner" }`, for a signed-in reader who has the code. |
| `POST /classes/<code>/join` | `{ "code", "name" }`. A class takes 500 members and an account can be in 30 (429 after). |
| `POST /classes/<code>/leave` | `{ "left": true }`. The one who started a class cannot leave it, only delete it. |
| `DELETE /classes/<code>` | `{ "deleted": true }`, for the one who started it. |
| `GET /classes/<code>/board?span=week` or `all` | The same shape as `/board`, with every member. Members only (403 otherwise). |

Codes use the letters and digits of lecture rooms (`^[A-HJ-NP-Z2-9]{6}$`) and are made by the service.

## Where it lives

One Durable Object with SQLite storage, `Ledger`, named `ledger`, behind the binding `LEDGER`
(migration `v2`). Tables: `users`, `sessions`, `classes`, `members`. It is enough for tens of thousands
of accounts on Cloudflare's free plan; the README says what to do beyond that.
