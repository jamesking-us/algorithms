# Live lectures

The one part of Visual Algorithms that is not a static file. When a lecturer presses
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
- **Never:** names, accounts, addresses, cookies. Followers are counted, not known.

## Put it on your Cloudflare account

You need Node 22 or later, and the Cloudflare account that holds the `visualalgorithms.org` domain.

```sh
cd live
npm install
npx wrangler login      # opens a browser to sign in to Cloudflare
npx wrangler deploy
```

`wrangler deploy` creates the worker, its Durable Object, and the address
`live.visualalgorithms.org` (a custom domain on the worker; Cloudflare adds the DNS record and the
certificate, which can take a minute or two). Then check it:

```sh
curl https://live.visualalgorithms.org/health     # prints: ok
```

Open <https://visualalgorithms.org/lecture/>: **Share live with the class** is now under the list
of stops.

To take it down again: `npx wrangler delete`. The site goes back to not offering it.

To use another address, change `pattern` in [`wrangler.toml`](wrangler.toml) and `LIVE_SERVICE`
in [`web/site/src/lib/live.ts`](../web/site/src/lib/live.ts), and build the site.
`ALLOWED_ORIGINS` in `wrangler.toml` lists the pages that may open or join a room.

## Work on it

```sh
npm run dev      # the service on http://127.0.0.1:8787, open to any page
npm test         # the protocol tests, against that (they start it if it is not running)
```

To try the site against a local service, run the site (`npm run dev` in `web/`), and in the
browser's console on that page:

```js
localStorage.setItem('algoviz.live', 'http://127.0.0.1:8787')
```

Only an address on the local machine is accepted there. `web/scripts/smoke.mjs` has a check,
`live: a phone follows the lecture and answers its question`, that does this by itself when the
service is running locally.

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
