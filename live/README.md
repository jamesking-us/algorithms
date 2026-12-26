# The service: live lectures, accounts and leaderboards

The one part of Visual Algorithms that is not a static file. It does two things, and the site works
without either: [live lectures](#live-lectures), and [accounts and leaderboards](#accounts-and-leaderboards).

# Live lectures

When a lecturer presses
**Share live with the class** on the lecture page, the step on their screen is passed to a *room*,
and every phone that joined the room with its six-letter code follows it. When the lecturer's
player asks "what happens next?", the phones can answer, and the answers are counted.

The room is a [Cloudflare Worker](https://developers.cloudflare.com/workers/) with one
[Durable Object](https://developers.cloudflare.com/durable-objects/) per lecture
([`src/index.js`](src/index.js), about 250 lines). The free plan is enough: a room holds its
connections asleep between steps, and a lecture of a few thousand steps is a few hundred billed
requests.

The site looks for the service at `https://live.visualalgorithms.org`. Until something answers
there, the lecture page does not offer sharing and nothing else changes. Putting the service up
switches the feature on: the site does not need to be built again.

## What is kept

- **In storage:** a hash of the secret the lecturer's page made up, so that only that page can lead
  the room. It is deleted when the lecturer stops sharing, or eight hours after they last connected.
- **With the open connections, and gone when they close:** the topic, input, step and language on
  screen; the question being asked; each follower's answer to it.
- **Never:** names, addresses, cookies. A lecture asks for no account. Followers are counted, not known.

## Put it on your Cloudflare account

You need Node 22 or later, and the Cloudflare account that holds the `visualalgorithms.org` domain.

```sh
cd live
npm install
npx wrangler login      # opens a browser to sign in to Cloudflare
npx wrangler deploy
```

`wrangler deploy` creates the worker, its Durable Objects, and the address
`live.visualalgorithms.org` (a custom domain on the worker; Cloudflare adds the DNS record and the
certificate, which can take a minute or two). Then check it:

```sh
curl https://live.visualalgorithms.org/health     # prints: ok
```

Open <https://visualalgorithms.org/lecture/>: **Share live with the class** is now under the list
of stops.

To take it down again: `npx wrangler delete`. The site goes back to not offering it. This also deletes
every account, with its progress and classes.

To use another address, change `pattern` in [`wrangler.toml`](wrangler.toml) and `LIVE_SERVICE`
in [`web/site/src/lib/live.ts`](../web/site/src/lib/live.ts), and build the site.
`ALLOWED_ORIGINS` in `wrangler.toml` lists the pages that may use the service.

## Work on it

```sh
npm run dev      # the service on http://127.0.0.1:8787, open to any page
npm test         # the tests, against that (they start it if it is not running)
```

This copy lets anyone sign in under a made-up name (`POST /auth/dev`), and its Google and GitHub are
stand-ins that only answer while the tests run. What it keeps is in `live/.wrangler`: delete that folder
to begin again, and also after a change to the tables in `src/ledger.js`. The tests move this copy's clock
(`POST /dev/clock`), which a deployed service does not allow.

To run the tests while something else uses these ports, choose others:

```sh
LIVE_SERVER=http://127.0.0.1:8797 LIVE_PROVIDER=http://127.0.0.1:8796 LIVE_BARE=http://127.0.0.1:8799 npm test
```

After a topic is added to the catalog or removed from it, run `node live/scripts/topics.mjs` and commit
`live/src/topics.json`. Only the topics in that file earn points. The service has to be deployed again to
learn of them.

To try the site against a local service, run the site (`npm run dev` in `web/`), and in the
browser's console on that page:

```js
localStorage.setItem('algoviz.live', 'http://127.0.0.1:8787')
```

Only an address on the local machine is accepted there. `web/scripts/smoke.mjs` has two checks that do
this by themselves, `live: a phone follows the lecture and answers its question` and
`account: signing in keeps one record on two devices, with a place on the world board and a class board`.
They use the copy that is running, or start one with storage of its own (`web/scripts/service.mjs`) and
stop it afterwards. On a build machine they are passed over unless `CHECKS_SERVICE=1` is set.

## The messages

JSON text over a WebSocket at `/room/<CODE>`; the lecturer adds `?role=host&key=<secret>`.

| From | Message | Meaning |
|---|---|---|
| lecturer | `{t:'state', topic, input, step, lang}` | what is on screen |
| lecturer | `{t:'poll', step, choices}` | a question is being asked |
| lecturer | `{t:'reveal', step, answer}` | the question was answered |
| lecturer | `{t:'end'}` | the lecture is over |
| follower | `{t:'vote', step, choice}` | an answer, which may be changed until the reveal |
| service, to the lecturer | `{t:'people', n}`, `{t:'tally', step, counts, n}` | who is following, how they answered |
| service, to followers | `state`, `poll`, `reveal` (with `counts` and `n`), `{t:'wait'}`, `{t:'end'}` | |

Everything a lecturer sends is checked for its shape before it is passed on, and the pages check
it again on arrival. A room takes 400 followers. A connection that floods the room is closed.

# Accounts and leaderboards

A reader can sign in with Google or GitHub. Their progress is then the same on every device, and they
have a place on the leaderboards. A lecturer can start a class, which is a leaderboard for its members
only. [`ACCOUNTS.md`](ACCOUNTS.md) lists every request and its answer.

Accounts are off until you do the steps below. Live lectures do not need them.

## What is stored

- **For each account:** a scrambled form of the Google or GitHub account number, which cannot be turned
  back without a secret that only the service has; a made-up name such as `Patient Heap 4821`; the day it
  was made; what was watched and how the questions went; and whether you have hidden it from the world boards.
- **What each account was credited with:** the topic, what it was for, the points, and when the service
  counted it.
- **For each device signed in:** a scrambled form of its session cookie, for 60 days.
- **For each class:** its name, its code, who started it, who is in it and who was taken out of it.
- **How many accounts have each number of points,** so that a place on the board can be found without
  counting everyone.
- **Not stored:** email addresses, real names, pictures, IP addresses. Google and GitHub are not asked for
  an email address or a real name. GitHub sends the public profile along with the account number; only the
  number is read.

A reader can delete their account on the site. Everything above goes with it, and so do the classes they
started.

## Switch it on

You need two apps, one at Google and one at GitHub. One alone works too: the site offers the ones that are
set up. An app here is only an entry with a name, an id and a secret.

**1. Google.** Open <https://console.cloud.google.com/auth/clients> (the **Clients** page of the **Google Auth
Platform**) and make a project, or choose one. The menus have been renamed more than once: if a name below is
not there, look for the nearest one.

1. The first time, it asks you to set the platform up (**Get started**). Fill in the app name (Visual
   Algorithms) and your email address, and choose **External** as the audience.
2. Add no scopes. The service asks for `openid` alone, which needs no review by Google.
3. Under **Audience**, press **Publish app**. Until then only the test users you list can sign in.
4. Under **Clients**, press **Create client**. The type is **Web application**.
5. Under **Authorized redirect URIs** add exactly
   `https://live.visualalgorithms.org/auth/google/callback`.
6. Press **Create**. Copy the client ID and the client secret now, for step 3 below: Google shows the secret
   only this once. A change here can take a few minutes to take effect.

**2. GitHub.** Open <https://github.com/settings/developers>.

1. Choose **OAuth Apps**, then **New OAuth App**. (Not a "GitHub App".)
2. The homepage is `https://visualalgorithms.org`, with no space after it: a phone's keyboard likes to add
   one, and GitHub then says the address is not valid.
3. Under **Redirect URIs** press **Add redirect URI** (older forms call this field **Authorization callback
   URL**) and enter exactly `https://live.visualalgorithms.org/auth/github/callback`. Leave wildcard matching off.
4. Press **Register application**, then **Generate a new client secret**. Keep the client ID and the secret.
   There are no scopes to choose.

**3. Give the service its secrets.** Each command asks for the value; paste it there.

```sh
cd live
npx wrangler secret put ACCOUNT_PEPPER         # any long random text, such as the output of: openssl rand -hex 32
npx wrangler secret put GOOGLE_CLIENT_ID
npx wrangler secret put GOOGLE_CLIENT_SECRET
npx wrangler secret put GITHUB_CLIENT_ID
npx wrangler secret put GITHUB_CLIENT_SECRET
```

Keep a copy of `ACCOUNT_PEPPER` somewhere safe, and never change it. With another value the service does not
recognise anyone, and everyone who signs in gets a new, empty account.

Never set `DEV_SIGNIN` here. It is for tests on your own machine.

**4. Put it up, and check.**

```sh
npx wrangler deploy
curl https://live.visualalgorithms.org/accounts     # prints: {"providers":["google","github"],"dev":false}
```

A provider that is missing from the list lacks one of its two values, or `ACCOUNT_PEPPER` is not set. Then
sign in on the site once with each. If you come back to the site and are not signed in, look at the
callback address first: it must match to the letter. `npx wrangler tail` shows why a sign-in failed.

## Keeping the boards honest

A reader's record is made in their browser, and the service has only the browser's word for it. So it does not
take the record's word for when things happened, or let points come all at once:

- Each thing is credited once, at the service's own time.
- An account is credited with at most 2000 points a day. The rest waits for another day. Someone who signs in
  for the first time with a lot of progress therefore sees it arrive over a few days.
- Only topics in the catalog count, each up to a fixed number of points.
- A weekly challenge counts in its own week or the week after, and not later.

**What this stops:** one made-up request that puts someone at the top of every board, points dated in the past
or the future, and the same thing counted twice.

**What it does not stop:** a patient script. It can claim what nobody did and still be credited with up to 2000
points every day, for as long as there is something left to claim. The service cannot tell it from a person.
That is what the two things below are for.

**In a class,** the one who started it can remove a member, who then cannot join that class again.

**On the world boards,** you can hide an account. Give the service a key of your own first, long and random
(such as the output of `openssl rand -hex 32`), and keep a copy:

```sh
cd live
npx wrangler secret put ADMIN_KEY
```

Then, with the name as it stands on the board:

```sh
curl -X POST https://live.visualalgorithms.org/admin/hide -H "Authorization: Bearer $ADMIN_KEY" -d '{"handle":"Patient Heap 4821"}'
curl -X POST https://live.visualalgorithms.org/admin/show -H "Authorization: Bearer $ADMIN_KEY" -d '{"handle":"Patient Heap 4821"}'
```

(`$ADMIN_KEY` here is a variable in your terminal: `read -rs ADMIN_KEY`, then paste the key.) Without the
secret, both answer 404. A hidden account keeps its progress, its points and its classes, and stays hidden
under a new name.

Deleting an account deletes everything about it, and so also that it was hidden or removed. Someone can do that
and sign in again, but they begin from no points.

## When it grows

All accounts are in one Durable Object with a small database. That should do for tens of thousands of
accounts on the free plan. The plan limits the requests, the rows read and the rows written in a day (see
[Cloudflare's limits](https://developers.cloudflare.com/durable-objects/platform/pricing/)); past them the
service answers with errors until the next day. The first thing to do then is to move to the paid Workers
plan, which needs no change here. If one object is ever too slow, give each class board an object of its
own, or move the tables to [D1](https://developers.cloudflare.com/d1/), which speaks the same SQL.
