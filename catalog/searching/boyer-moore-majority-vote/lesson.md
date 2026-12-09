## The idea

A **majority** value fills more than half of the array. Finding it seems to need counting every
value, but one pass with a single `candidate` and a single `count` is enough to name the only
value that could be the majority.

Read the values left to right. When `count` is zero, the current value becomes the candidate
(its bar turns pink). A value equal to the candidate adds a vote; any other value takes one
away. Whatever is left as candidate at the end is the only possible majority. A second pass
counts its `occurrences` to confirm: its copies are marked as the target, everything else is
ruled out.

## Why it works

Think of each vote taken away as cancelling **one copy of the candidate against one different
value**. Removing two different values from an array never destroys a majority: if `m` copies
out of `n` were more than half, then at most one of the two removed was a copy, and `m - 1` is
still more than half of `n - 2`. When `count` falls to zero, the stretch read so far has been
cancelled entirely, so the true majority, if there is one, is still a majority of what remains.

A majority value has more copies than all other values together, so the others cannot cancel
it all. It must be the candidate at the end. In **The majority arrives late**, the first four
values cancel each other in pairs, and the block of 6s that follows is never outvoted. The
converse is false: the survivor is just a suspect, which is why the second pass is needed.

## Cost

Two passes, `O(n)` time, and `O(1)` memory: a candidate and a counter, then a counter of
occurrences. Counting every value with a hash map is also `O(n)`, but its memory grows with the
number of different values; sorting and taking the middle element costs `O(n log n)`.

## Pitfalls

- **Skipping the second pass.** In **No majority: 4 is common, 2 survives**, the 4s are cancelled
  by the other values and the last two values, both 2, are left standing. The 2 is not even the
  most common value. Without the check, it would be reported as the majority.
- **Half is not more than half.** In **Exactly half is not enough**, 5 fills 5 of the 10 places.
  It survives the vote, but the check finds no majority.
- **Resetting at the wrong time.** The new candidate is taken when `count` is zero *before* the
  vote, and it votes for itself straight away.
- **Hoping for the most common value.** Without a majority the vote says nothing about which
  value is most common.

## In practice

The algorithm needs one look at each value and constant memory, so it suits streams that are
too large to store. Its generalisation, the Misra–Gries summary, keeps `k − 1` candidates with
counters and finds every value that fills more than `1/k` of a stream; it is a standard tool
for finding heavy hitters in network traffic and query logs. The same cancellation idea is used
in fault-tolerant systems that must agree on a value reported by several replicas.
