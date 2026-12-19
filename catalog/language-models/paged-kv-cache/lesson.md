## The idea

While a language model writes a reply it keeps the key and value of every token so far:
the key-value cache. A server runs many requests at once, and each request's cache grows by
one token per step until the reply ends. How long it will get is not known in advance.

The simple answer is to give every request one contiguous block big enough for the longest
text allowed. Most replies are much shorter, so most of each block sits empty, and the
memory runs out long before the device is actually full.

A **paged** cache borrows the answer from operating systems' virtual memory:

- The cache memory is cut into **pages** of a fixed number of slots (here 4 tokens each).
- Each request has a **block table**: its first 4 positions live in some page, positions
  5 to 8 in another, and so on. The pages need not be next to each other or in order.
- Free pages wait in a **free list**. A request takes a page only when its last page is
  full, so it never wastes more than part of one page.
- A page has a **reference count**. Requests whose prompts start with the same tokens can
  point their block tables at the same pages. A request about to write into a page that
  others also use first copies it to a page of its own: **copy on write**.
- When a request needs a page and none is free, the request admitted last is **evicted**:
  its pages go back to the free list and it waits to be computed again.

What is real and what is a stand-in: there is no model. The tokens are words from the
input and the replies are scripted, one word per step. The pages, block tables, reference
counts, free list, sharing, copying and eviction are the real mechanism, at a tiny scale.

On screen the table *pages* shows the token in every slot, the reference count (coloured
when a page is shared) and which requests use it. *block tables* gives, for each request,
the page that holds each range of its positions. The queue *free pages* is the free list,
*waiting* the requests not yet admitted. The chart *memory* compares the tokens the running
requests hold (a shared token counts once for each of them), the slots held by pages, and
the slots that contiguous reservations would hold.

## Why it works

In **Three requests: pages are taken one at a time as each request grows** each request
takes a page for its prompt and then a new page only when position 5, 9 or 13 is written.
When a request finishes, its note says how many slots it left unused: at most 3, against
the 7 to 11 that a reservation of 16 would have left. At the peak, pages held 16 slots
where contiguous reservations would have held 32.

**Two requests with the same prompt share its pages, and copy the last one before
writing** gives A and B the same six-word prompt. B is admitted while A is running, finds
A's block table holding those six tokens, and points its own first two entries at the same
two pages; the reference counts become 2. The second page holds only two of its four slots.
When A writes its first reply word into that page, B would see it too, so A copies the
page first and writes into the copy. C, whose prompt shares only the first four words, shares
only the first, full page.

**A small pool: pages freed by a finished request go straight to the next** has room for
6 pages, 24 slots: two contiguous reservations of 16 would not even fit. Pages freed when a
request ends go to the back of the free list and are taken by the next request that needs
one; the table *pages* shows the same physical page holding different requests' tokens
over time.

**Out of pages: the newest request is evicted and waits for its turn again** runs a long
request alongside two others in 6 pages. When A needs a page and none is free, B, the last
admitted, is evicted. Its pages return to the free list, and it waits in the queue until
enough pages are free for everything it had written so far. Its reply resumes where it
stopped, but its prompt and reply tokens must be computed into the cache again.

## Cost

| Measure | Contiguous reservation | Paged |
|---|---|---|
| Memory held by one request of L tokens | the maximum length, always | ⌈L / page size⌉ pages, under one page wasted |
| Appending a token | O(1) | O(1); a page from the free list when the last is full |
| Finding a position | an offset | a block-table lookup, then an offset |
| Shared prompt | stored once per request | stored once, pages counted |
| Running out | refuse the request | evict one, recompute it later |

The block table adds one indirection to every read of the cache; attention kernels are
written to follow it. The page size is a trade: smaller pages waste less at the end of each
request but make the tables longer and the reads less contiguous.

## Pitfalls

- **Writing into a shared page without copying** corrupts every other request that uses
  it. The reference count is what tells a request it must copy.
- **Only whole pages, or a last page with nothing but the common prefix, can be shared.**
  A page that holds three common tokens and then a different fourth cannot be.
- **Freed pages must be emptied or overwritten** before they can be trusted, and a request
  must never read past its own length in its last page.
- **Eviction costs recomputation.** An evicted request has to compute its cache again.
  Evicting the newest keeps the oldest requests moving, so every request finishes, but a
  pool that is always full spends much of its time recomputing.
- **Admitting a request it cannot finish** leads to a cycle of evictions. A request is
  admitted only when the pages for its current text are free.
- **This is a toy.** Four slots per page, a handful of pages, words for tokens.

## In practice

Paged caches are the standard design in serving systems for large language models. They
let a server fit several times as many concurrent requests on one device as fixed
reservations would, which is what makes continuous batching (see that topic) pay off.
Prefix sharing is how a system prompt used by thousands of requests is stored once, and it
is the in-memory side of prompt caching. Real systems also swap evicted pages to slower
memory instead of discarding them, choose page sizes of 16 tokens or so, and keep separate
pages for every layer of the model. The key-value cache topic shows what each slot holds.
