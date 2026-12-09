## The idea

Choose `k` items at random from a stream: lines of a log, packets on a network, rows of a
query result. The stream is read once, it is too long to store, and its length is unknown
until it ends. Every item must still have the same chance of being chosen.

Keep a reservoir of `k` items. The first `k` items of the stream fill it. For each later
item, at position `i` counting from 0, pick a random position among 0 to `i`. If the
position is below `k`, it is a place in the reservoir, and the new item replaces the item
kept there. Otherwise the new item is let go.

The row `stream` is the input and the row `reservoir` is the sample. The pointer `item`
walks along the stream, and `random position` shows each draw. A stream bar is orange while its item is in
the reservoir, and grey once the item has been passed over or thrown out. Watch for an
orange bar turning grey: an item that was in the sample has just lost its place.

In **Three of sixteen** the sample ends as 12, 33, 83. The 83 arrived third and survived
all thirteen draws. The 12 was the last item of the stream and got in on the final draw.

## Why it works

The claim is that after `n` items have gone by, each of them is in the reservoir with
probability `k / n`.

It is true when `n = k`: all `k` items are in. Suppose it is true after `n` items, and
item `n + 1` arrives.

- The new item draws one of `n + 1` positions, and `k` of them are in the reservoir. It
  gets in with probability `k / (n + 1)`.
- An item already in the reservoir is thrown out only if the draw hits its own place,
  which has probability `1 / (n + 1)`. So it stays with probability `n / (n + 1)`. It was
  there with probability `k / n`, and `k / n × n / (n + 1) = k / (n + 1)`.

Both kinds of item now have probability `k / (n + 1)`, so the claim holds for every `n`.

A late item is less likely to get in, and it faces fewer draws that could throw it out.
The two effects cancel exactly.

**One of twelve** keeps a single item. Item `i` takes the place with probability
`1 / (i + 1)`: the second with one half, the third with one third. The kept item changes
four times after the first, and the last item of the stream wins. Its chance was 1 in 12,
the same as every other item's.

**The same stream, another seed** ends with 41, 12 and 64. Fair does not mean that one
sample looks evenly spread. It means that over many runs every item is chosen equally
often.

## Cost

One pass over the stream, one random number for each item after the first `k`, and `k`
places of memory however long the stream is.

Replacements become rare as the stream goes on, because item `i` gets in with probability
`k / (i + 1)`. In **Six of twenty**, 6 of the 14 later items enter the reservoir, four of
them in the first six draws. The expected number of replacements is about `k × ln(n / k)`.
Faster variants use this: they compute how many items to skip before the next replacement
and draw far fewer random numbers.

## Pitfalls

- **The range of the draw.** It must cover `i + 1` positions, 0 to `i`, with the new item
  counted. Drawing among `i` positions, or among `k`, gives a biased sample, and the result
  still looks random.
- **A stream shorter than `k`.** The reservoir is never filled. Return only the items that
  arrived, as this code does.
- **Expecting a random order.** The sample is a fair choice of items, but their order in
  the reservoir is not random: an early item that survives stays in the place where it
  started. Shuffle the sample if the order matters.
- **Items of unequal weight.** If some items should be more likely than others, this
  algorithm does not apply. There are weighted versions.
- **Combining samples.** Two reservoirs from two streams cannot simply be merged. The
  lengths of the streams have to be taken into account.

## In practice

Reservoir sampling is used wherever data flows past and only a fixed amount can be kept:
choosing example requests for monitoring and tracing, building the statistics that a
database query planner works from, and picking random lines from a file of unknown length.
With `k = 1` it chooses a random node of a linked list in one pass.

It is a relative of the Fisher-Yates shuffle, which makes the same kind of draw for every
position of an array whose length is known.
