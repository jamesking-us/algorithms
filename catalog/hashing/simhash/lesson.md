## The idea

An ordinary hash is designed so that changing one word of a document changes about half the bits
of its hash. **SimHash** does the opposite on purpose: similar documents get similar
fingerprints, so the number of bits in which two fingerprints differ, their **Hamming distance**,
estimates how different the documents are.

The recipe, with b-bit fingerprints (16 here):

1. Split the document into features, here its words, and give each a **weight**, here the number
   of times it appears. The word being read is highlighted in the document.
2. Hash each feature to b bits. The Variables panel shows the **hash** and the weight.
3. Keep one running total per bit, in the **totals** row of the table: for each feature, add its
   weight to every bit where its hash has a 1, and subtract it where the hash has a 0.
4. The fingerprint has a 1 wherever the total ended above zero, and a 0 elsewhere.

Each feature votes on every bit, and the fingerprint is the outcome of the vote. Finally the two
fingerprint rows are compared and the bits that **differ** are highlighted.

## Why it works

Changing one feature changes only one voter in each bit. A bit's outcome flips only if that
bit's vote was close, so most bits survive. In **Two documents one word apart**, "the dog ran in
the park" and "the dog ran in the yard" share five of their six words; the totals move a little,
and only 1 of 16 bits flips. In **Two unrelated documents**, the votes have nothing in common,
and the fingerprints differ in 8 of 16 bits, which is exactly what two random 16-bit strings
differ in on average.

**Two near-duplicates and a stranger** compares three documents. "a big red bus" and "a big red
van" differ in 1 bit, while "fresh bread every morning" is 11 and 10 bits from them. Sorting
documents by fingerprint distance groups the near-duplicates without comparing their text.

Weights make important features count more. In **A repeated word outvotes the rest**, "spam"
appears three times, so it casts 3 votes on every bit against at most 3 from the other words
together. The fingerprints of both documents are almost exactly spam's hash: where spam's bit is
0 the total cannot rise above 0, and where it is 1 the fingerprint only loses the bit if all
three other words vote against it and the total ties at 0, as in the second bit of A.

The theory comes from Charikar: if each feature's hash bits behave like random hyperplanes, the
probability that a fingerprint bit differs between two documents is θ/π, where θ is the angle
between their weighted feature vectors. The Hamming distance is then a sample estimate of that
angle, an estimate of cosine similarity in b bits.

## Cost

| Step | Cost |
|---|---|
| Fingerprint a document with n features | O(n × b) |
| Compare two fingerprints | O(b / word size), one XOR and a popcount |
| Space per document | b bits |

Building the fingerprint reads the document once. Comparing two documents afterwards no longer
depends on their length at all.

## Pitfalls

- **Treating a small distance as proof.** The distance is a noisy estimate; 16 bits is far too
  few for real use, as the 8-bit spread between unrelated documents here shows. Use 64 bits or
  more and choose a threshold from data.
- **Choosing features badly.** Single words ignore order, so "dog bites man" and "man bites dog"
  get the same fingerprint. Real systems use shingles, overlapping runs of words or characters.
- **Letting common words dominate.** Stop words such as "the" and "and" vote in every document
  and pull fingerprints together; weight features by something like TF-IDF instead of raw count.
- **A poor feature hash.** If hash bits are correlated, the bits of the fingerprint are too and
  the distance stops measuring similarity.
- **Comparing every pair.** n documents have n²/2 pairs. To find near-duplicates in bulk, split
  the fingerprint into blocks and index documents by each block: two fingerprints within k bits
  of each other must agree exactly on at least one of k + 1 blocks.

## In practice

Google's web crawler used 64-bit SimHash fingerprints to detect near-duplicate pages, treating
pages within 3 bits as duplicates and finding them among billions with the block-index trick
above (Manku, Jain and Das Sarma, 2007). SimHash is also used for deduplicating text before
training language models, for clustering similar log messages and for spotting near-identical
spam. Its sibling MinHash estimates Jaccard similarity between sets instead of cosine similarity
between weighted vectors and is preferred when features are unweighted sets.
