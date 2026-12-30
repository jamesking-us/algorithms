## The idea

A [Bloom filter](../bloom-filter/) answers "was this word added?" with "definitely not" or
"probably", in a few bits per word. Its weakness is that it cannot forget: clearing a word's
bits might clear bits that other words share. A **cuckoo filter** gives the same kind of
answer in about the same space and can also remove words.

It stores a short **fingerprint** of each word, here a number from 1 to 15 (four bits), in a
table of buckets with two slots each. Each word has two candidate buckets:

- `i1 = hash(word) mod buckets`
- `i2 = i1 xor offset(fingerprint)`, where the offset depends only on the fingerprint.

The variables panel shows both for the word being handled, as in `cat: 7` and
`i1 = 6, i2 = 6 xor 3 = 5`. Because xor undoes itself, `i1 = i2 xor offset(fingerprint)`
too: from either bucket and the fingerprint alone, the filter can find the other bucket. That
is what lets it move fingerprints around without knowing the words they came from.

- **Add**: put the fingerprint in whichever candidate bucket has a free slot.
- **Query**: look for the fingerprint in the two buckets. If neither has it, the word was
  definitely not added. If one does, it probably was.
- **Remove**: delete one copy of the fingerprint from one of the two buckets.

When both buckets are full, the filter does what [cuckoo hashing](../cuckoo-hashing/) does:
it pushes out a fingerprint, chosen at random, takes its slot, and sends the evicted
fingerprint to *its* other bucket, which it computes from its bucket and the fingerprint.
In **Both buckets full**, ape (fingerprint 14) belongs in bucket 2 or 0, and both are full.
Bucket 0 is chosen; its 10 is pushed out to its other bucket, 2, which pushes 15 back to 0,
which pushes ape's own 14 on to 2, which pushes 7 out to bucket 1, which has room. Four moves,
and every fingerprint is still in one of its two buckets.

## Why it works

The invariant is: **every fingerprint of an added word is in one of that word's two
buckets** (or, in this version, in a one-entry stash, described below). Adds and kicks keep
it, because a fingerprint only ever moves between its two buckets, and the other bucket is
the same for every word with that fingerprint and that first bucket. So a query that finds
neither bucket holding the fingerprint has proved the word was never added.

"Probably" is the price of fingerprints. In **Add four words, then query**, dog has
fingerprint 6 and buckets 4 and 7. owl was never added, but it also has fingerprint 6 and the
same two buckets, so the query finds dog's fingerprint and answers "probably". That is a
false positive. fox, with fingerprint 1 and buckets 7 and 5, finds no 1 in either and gets a
certain "no".

The same twin explains a rule about removal. In **Removing a word deletes one copy**, dog
and owl store two copies of fingerprint 6 in bucket 4. Removing dog deletes one copy; owl is
still reported (correctly), and so is dog (wrongly), because the remaining 6 looks the same.
Removing cat leaves no 7 behind, and the next query for cat is a certain "no". A word must
only be removed if it was added: removing a twin that never was would delete someone else's
fingerprint and cause a false negative.

## Cost

| | Time | Space |
|---|---|---|
| Query, remove | two buckets: O(1) | f bits per fingerprint |
| Add | O(1) expected, up to the kick limit | |

The false positive rate is about 2b / 2^f for buckets of b slots and f-bit fingerprints: a
query compares against at most 2b fingerprints, each matching by chance with probability
1 / 2^f. With b = 4 and f = 12 that is about 0.2%. Buckets of four slots let the table be
filled to about 95% before inserts start to fail. At that load the filter is smaller than a
Bloom filter when the false positive rate must be below about 0.4%, and below about 3% if each
bucket is also stored in sorted, compressed form, as the original paper does.

## Pitfalls

- **A full filter.** In **Five words for four slots**, the fifth word, bee, finds both
  buckets full and the kicks go back and forth between the only two buckets. After eight
  moves fingerprint 6 still has nowhere to go. Dropping it would make a word that was added
  answer "definitely not", so it is kept in a **stash** of one entry, which queries also
  check. With the stash in use the filter is full and refuses the next add. Real filters do
  the same and are then rebuilt larger.
- **An offset of 0.** If `i2` could equal `i1`, a word would have one bucket, not two. Here
  the offset is never 0; implementations that use a plain hash of the fingerprint accept that
  this happens now and then.
- **The number of buckets must be a power of two,** so that xor with the offset always gives
  a bucket that exists.
- **Adding the same word many times.** Each add stores another copy, and more than 2b copies
  of one fingerprint cannot fit in its two buckets.

## In practice

The cuckoo filter was introduced by Fan, Andersen, Kaminsky and Mitzenmacher in 2014. It is
used where a Bloom filter would be but deletions are needed, for example to track cached
items that come and go. Real implementations use buckets of four slots, fingerprints of 8 to
16 bits, and up to 500 kicks before declaring the filter full. Close relatives include the
quotient filter and the newer XOR and ribbon filters, which are smaller still but are built
once from a fixed set of keys.
