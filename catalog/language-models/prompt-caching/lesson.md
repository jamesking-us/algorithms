## The idea

An agent does not send the model a new message each step. It sends the whole conversation
again with one more step on the end: the system prompt, the tool definitions, and every turn
so far. Over a session the same opening tokens are paid for again and again. **Prompt
caching** lets the provider keep the work it did for a prompt and reuse it when a later
request starts with exactly the same text. **Token pricing** then has three rates instead of
one: tokens read from the cache are cheap, tokens written to it cost a little more than plain
input, and without caching every token pays the plain input rate. The **cache hit rate** is
the share of all input tokens that were read from the cache, and it largely decides the
**cost per task**: what the whole session costs in the end.

The `prompt` table has one column per request and one row per block of the prompt, each cell
holding that block's tokens. Green cells were read from the cache and yellow cells were
written. The `cache` table lists the stored prefixes: the last four digits of the key, how
many tokens the prefix covers, the minute it expires and how often it was read. The `bill`
table and the `total cost` chart compare each request, and the running total, with what the
same session costs uncached.

What is real here is the mechanism: one hash per prefix, the search for the longest stored
prefix, the time to live and the billing arithmetic. No language model runs. The requests are
scripted, each block's text is a short label standing for its content, and the token counts
are numbers in the script. The prices (10 for input, 12 for a cache write, 1 for a cache
read) and the time to live of 5 minutes are illustrative, not any provider's.

## Why it works

A model reads left to right, and what it computes for a token depends on every token before
it. So saved work can only be reused for a prefix that is identical from the first character.
The keys are built to match: the key of blocks 1 to k is the FNV-1a hash carried on from the
key of blocks 1 to k - 1, so changing one block changes its key and every key after it. To
serve a request, the cache is asked for the whole request's key first, then for one block
fewer each time, until a stored prefix is found. That prefix is read, the rest is written, and
the whole request is stored for the next one. Reading an entry also resets its clock.

- **agent-session**: seven requests a minute apart. The first writes all 132 tokens. Every
  later one finds the previous request in the cache and writes only the two new blocks. The
  hit rate climbs to 80% and the session costs 5237 against 16620 uncached, about a third.
- **timestamp-in-system-prompt**: the same session, but the system prompt contains the
  current time. The first block differs on every request, so no prefix ever matches and every
  request is written in full at the higher write price: 19944, a fifth more than not caching
  at all. Entries pile up in `cache` and their `reads` stay at 0.
- **expiry**: the first four requests go as before, then the user pauses for 7 minutes. The
  entry written at minute 3 expires at minute 8, so request 5 at minute 10 finds nothing and
  writes all 269 tokens again. The session recovers afterwards and ends at 7976.

## Cost

Serving a request of n blocks hashes each block once and makes at most n lookups in a hash
table, O(n) plus the length of the text. The cache holds one entry per request that wrote
something. The quantity to watch is the bill. Every request re-sends everything before it,
so the tokens sent over a session grow with the square of its length. Without caching all of
them pay the full input price. With it each token pays the write price once and the read
price on every later request, a tenth of the input price at the rates used here.

## Pitfalls

- **Anything that changes goes at the end.** A timestamp, a user name or a reordered tool
  list near the start of the prompt gives every request a new prefix.
  **timestamp-in-system-prompt** shows the result.
- **A cache that is never read costs more than no cache.** Writes carry a premium, so caching
  pays off only when the prefix is read at least once before it expires.
- **Pauses are part of the cost.** After the time to live runs out, the next request pays the
  write price for the whole conversation, however long it has grown.
- **Editing history breaks the prefix.** Compacting the conversation or clearing old tool
  results changes early blocks, so the request after it is written in full.
- **This cache keeps keys, not the saved work.** A real provider stores the model's internal
  state for the prefix, decides where prefixes may end, and sets its own prices, minimum
  sizes and lifetimes. The table here only models which tokens are billed at which rate.

## In practice

Hosted model APIs commonly offer prompt caching, either automatically or at breakpoints the
caller marks, with a lifetime of minutes that each read extends. Agent frameworks are built
around it: a fixed system prompt and tool list first, the conversation appended and never
rewritten, and volatile details such as the date placed late or sent as a message. Teams
track the cache hit rate next to total tokens because it moves the bill more than most other
settings. The same idea, reusing the computed state of a shared prefix, is used when running
models locally, where it saves time instead of money.
