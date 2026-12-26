# Accounts and leaderboards

What the service promises the site, beside live lectures. The site works without any of this: progress
is kept in the reader's browser. An account adds two things: the same progress on every device, and a
place on a leaderboard.

## What is kept, and what is not

- No email address, no real name, no picture, no IP address.
- For each account: a one-way hash of "which provider, which account number there" mixed with a secret
  only the service holds (`ACCOUNT_PEPPER`); a generated handle such as `Patient Heap 4821`; when it
  was made; the progress record (the same JSON the browser keeps, see `web/site/src/lib/progress.ts`);
  what it was credited with (which topic, for what, how many points, and when the service counted it);
  the points that add up to; and whether the site's owner has hidden it from the world boards.
- For each class: its name, its members, and who was taken out of it.
- Sessions are kept as hashes of their tokens.
- `DELETE /me` removes all of it at once.

A reader never types a name: handles are made by the service from two word lists and a number.

## Points

The service does not invent rules: it imports `web/site/src/lib/score.ts` and
`web/site/src/lib/progress.ts` and calls `clean`, `merge`, `gains` and `level` from them, so the site and the
service agree on what each thing is worth. Only topics listed in `live/src/topics.json` count (made from the
catalog by `node live/scripts/topics.mjs`; a unit test of the site fails when it is out of date), and nothing
dated later than five minutes from now counts.

When something counts is for the service to say. Each time a record is sent, the service looks for gains it
has not credited yet, and credits them:

- **Once.** A gain is known by its kind, its id, and a count for a kind that can come more than once for one
  id. The service knows no kinds by name: one that is added to `gains` is credited like the others.
- **At the service's own time**, whatever the record says. Points for the week are those credited since
  Monday, so an old record sent for the first time counts for this week.
- **At most 2000 points a day** for one account (`DAILY_POINTS`; a day of universal time). The rest waits,
  and is credited when the record is sent on a later day, oldest first. The first gain that does not fit ends
  the day's crediting, so a day can end a few points short of 2000.
- **A week's challenge in its week or the next.** A gain of kind `challenge` whose week began more than a week
  before this one is never credited: the weeks in a record are the browser's word.
- **For good.** Taking back a "watched" mark, or a topic leaving the catalog, takes no points away.

`points`, `week`, `watched` and `passed` in a standing are sums and counts of these credits, and `level` comes
from `points`. `waiting` is the points in the record that were not credited yet when it was last sent. The
points the site works out from the record alone can therefore be more than the service's (some are waiting),
or fewer (a mark was taken back).

The README says what this stops and what it does not ("Keeping the boards honest").

## Sessions and safety

- The session is a cookie, `va_session`: `HttpOnly; Path=/; SameSite=Lax; Max-Age=5184000` and `Secure`
  when the request came over https. It is set for the service's own host only. The site
  (`visualalgorithms.org`) and the service (`live.visualalgorithms.org`) are the same site to a browser,
  so `fetch(..., { credentials: 'include' })` from the site carries it.
- Every answer to an allowed origin carries `Access-Control-Allow-Origin: <that origin>`,
  `Access-Control-Allow-Credentials: true` and `Vary: Origin`. `OPTIONS` is answered for the methods and
  the `Content-Type` header used below.
- Every request that changes anything (`POST`, `PUT`, `DELETE`), except the two under `/admin`, must carry an `Origin` in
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
| `POST /dev/clock` `{ "ahead": <ms> }` | Under the same condition: sets the service's clock that far ahead of the real one, until it is set again or the service stops. Answers `{ "now" }`. For tests. 404 otherwise. |

Google is asked for the `openid` scope alone, GitHub for no scope: enough to learn an account number
and nothing else. The callbacks to register with them are
`https://live.visualalgorithms.org/auth/google/callback` and
`https://live.visualalgorithms.org/auth/github/callback`.

Secrets (`npx wrangler secret put <NAME>`): `ACCOUNT_PEPPER` (any long random text), `GOOGLE_CLIENT_ID`,
`GOOGLE_CLIENT_SECRET`, `GITHUB_CLIENT_ID`, `GITHUB_CLIENT_SECRET`, and `ADMIN_KEY` for the site's owner (below). A provider is set up when both its
values and the pepper are present.

## The reader's own account

| Request | Answer |
|---|---|
| `GET /me` | `{ "signedIn": false }`, or `{ "signedIn": true, "handle", "since", "standing": { "points", "week", "watched", "passed", "level", "waiting" }, "rank": { "all", "week" }, "classes": [{ "code", "name", "owner", "members" }] }`. `rank.week` is null for someone with no points this week, and both ranks are null for an account that is hidden. |
| `PUT /me/progress` with a progress record | The record is cleaned, merged with the one kept, and kept. Answers `{ "progress": <the merged record>, "standing", "rank" }`. Merging is the same in either order and harmless to repeat, so a browser may send its record whenever it likes and keep what comes back. |
| `POST /me/handle` | `{ "handle": "<a new one>" }`. At most 20 a day (429 after). |
| `DELETE /me` | `{ "signedIn": false }`. The account, its record, its credits, its memberships and the classes it started are gone. |

## Leaderboards

| Request | Answer |
|---|---|
| `GET /board?span=week` or `span=all` | `{ "span", "weekStart", "players", "top": [{ "rank", "handle", "points", "passed", "level", "you"? }], "you": { "rank", "points" } or null }`. The first 50; `you` is given to a signed-in reader, wherever they stand. Anyone may read it. |

Equal points share a rank. The week begins on Monday at midnight, universal time (`weekStart` of
score.ts). Points are credited when a reader's browser sends its record, so someone who has not opened the
site this week is not on the week's board. A hidden account is on neither board and not counted in `players`,
and its reader gets `you: null`.

## The site's owner

| Request | Answer |
|---|---|
| `POST /admin/hide` `{ "handle" }` | `{ "hidden": true }`. The account is off the world boards. Everything else works for it as before, class boards included. |
| `POST /admin/show` `{ "handle" }` | `{ "hidden": false }`. It is back on them. |

Both need the header `Authorization: Bearer <ADMIN_KEY>` and no `Origin`. They answer 404 when `ADMIN_KEY` is
not set, 403 when the key is wrong, 400 when no handle is given, and 404 when no account has it. An account
stays hidden when it changes its handle.

## Classes

A class is a private board: a lecturer starts one and gives its six-letter code to the class.

| Request | Answer |
|---|---|
| `POST /classes` `{ "name" }` | `{ "code", "name" }`. The name is 1 to 60 characters once trimmed, with control characters removed; only members ever see it. One account may start 20 classes. The one who starts it is a member. |
| `GET /classes/<code>` | `{ "code", "name", "members", "member", "owner" }`, for a signed-in reader who has the code. |
| `POST /classes/<code>/join` | `{ "code", "name" }`. A class takes 500 members and an account can be in 30 (429 after). 403 for someone who was removed from it. |
| `POST /classes/<code>/leave` | `{ "left": true }`. The one who started a class cannot leave it, only delete it. |
| `POST /classes/<code>/remove` `{ "handle" }` | `{ "removed": true }`, for the one who started it (403 otherwise). That member is out and cannot join this class again. 404 if no member has that handle, 400 for the owner's own. |
| `DELETE /classes/<code>` | `{ "deleted": true }`, for the one who started it. |
| `GET /classes/<code>/board?span=week` or `all` | The same shape as `/board`, with every member. Members only (403 otherwise). |

Codes use the letters and digits of lecture rooms (`^[A-HJ-NP-Z2-9]{6}$`) and are made by the service.

## Where it lives

One Durable Object with SQLite storage, `Ledger`, named `ledger`, behind the binding `LEDGER`
(migration `v2`). Tables: `users`, `credits`, `sessions`, `classes`, `members`,
`removed`, `tally`. It is enough for tens of thousands
of accounts on Cloudflare's free plan; the README says what to do beyond that.
