## The idea

A backup program wants to store each piece of data once. Cut every file into chunks, keep
each chunk under the hash of its content, and a chunk that is already in the store costs
nothing. The obvious way to cut is every so many bytes. It fails on the most common edit of
all. Insert one byte near the start of a file and every later chunk boundary lands one byte
further along in the data. Every chunk is new, although almost nothing changed.

**Content-defined chunking** lets the data decide where the cuts go. Slide a small window
along the bytes and hash what is in it. Wherever the hash has a chosen pattern, here its
low bits all zero, end the chunk. Because the decision looks only at the last few bytes, an
insertion moves the cuts along with the bytes that cause them. The chunk around the edit is
new. The chunks after it are the same bytes as before, with the same hashes.

Two limits keep the sizes sensible. A chunk is never ended before it has `min_size` bytes,
and is always ended at `max_size`, pattern or no pattern. Only the last chunk can be
shorter, because the data runs out.

On screen each strip is the data with a bar after every chunk. The upper pair is cut every
four bytes, before and after the edit; the lower pair is cut by content. `window hash` is
the rolling hash, and the highlighted `window` is the bytes it covers. Just after a cut the
highlight shows only the bytes of the new chunk, although the hash still covers the last
three bytes; no cut is decided before the chunk has three bytes, and by then the two agree.
Then every chunk of the new version is looked up in the store built from the old one, and
marked as already stored or as new.

The rolling hash, the cut rule, the size limits and the store are the real mechanism. The
scale is not: the window is 3 bytes and the pattern is two zero bits, so chunks are a few
bytes long, where real systems use a window of dozens of bytes and chunks of kilobytes. The
store's hash is 32 bits, shown as four hex digits.

## Why it works

The hash of a window depends on those bytes only. Once the window has moved past an edit,
it sees exactly what it saw in the old version, makes the same decisions, and produces the
same chunks. The hash is kept up to date in constant time as the window slides: take out
the byte that leaves, multiply by the base, add the byte that enters. That is the rolling
hash of [Rabin–Karp](../../strings/rabin-karp/), used here to choose positions, not to find
a pattern.

- **insert-at-front**: one byte goes in at the start. Cut every four bytes, all 7 chunks
  of the new version are unknown to the store. Cut by content, only the first chunk is new:
  4 of 27 bytes.
- **original-only**: the two ways of cutting, side by side, on unedited data. The
  content-defined chunks vary from 3 to 7 bytes, with 1 byte left over at the end. Several
  cuts fall after a space, which is an accident of this hash and this sentence; others fall
  inside a word. The chunk `be ` occurs twice, and a store keeps it once.
- **edit-in-the-middle**: a comma goes in after the second word. The one fixed-size chunk
  before the edit survives and the six after it are new. By content, the chunk with the
  comma and the chunk after it are new, 7 of 27 bytes, and the rest are found.
- **no-cut-point**: a stretch of hex digits in which the hash never shows the pattern. The
  largest size takes over there, and those cuts are counted from the previous one, so an
  inserted byte shifts them just as it shifts fixed-size cuts. The damage lasts until the
  next cut the content defines: 3 of 5 chunks are new, 17 of 26 bytes.

## Cost

Cutting is one pass with constant work for each byte, O(n) in all, and needs only the
window in memory. With a pattern of k zero bits, a position is a cut point with probability
1 in 2^k, so the expected chunk is about 2^k bytes longer than the smallest size. The store
does one hash and one lookup for each chunk and keeps one entry for each distinct chunk.
Smaller chunks find more duplicates and need a larger index.

## Pitfalls

- **A forced cut is a fixed-size cut.** Wherever the largest size ends a chunk, the
  boundary depends on position again, as **no-cut-point** shows. Data with long uniform
  runs, such as a block of zeros, behaves this way throughout.
- **The smallest size ties each cut to the one before.** A cut point is ignored if it comes
  too soon after the last cut, so where a chunk ends depends a little on where it began.
  After an edit the cuts can take a chunk or two to fall back into step.
- **Compress and encrypt after chunking.** Both turn a one-byte edit into a change of
  everything that follows, and then no chunk matches.
- **The index is the real cost.** A store of billions of small chunks needs a hash for each
  one within reach, and looking chunks up can cost more than the space they save.
- **These numbers are for one sentence.** "4 of 27 bytes" is what this toy does with these
  inputs. It is not a measurement of any backup system.
- **A short hash is not safe for a store.** If two different chunks share a hash, the
  second is taken for the first and lost. Real stores use a cryptographic hash.

## In practice

`rsync` made the rolling checksum famous: the receiver hashes fixed blocks of its old file,
and the sender slides a window over the new file to find those blocks at any offset. The
low-bandwidth file system of Muthitacharoen, Chen and Mazières applied the rolling hash to
choosing the cut points themselves, with Rabin fingerprints, and deduplicating backup
programs have worked this way since. Later schemes such as FastCDC use a cheaper hash and
adjust the pattern as a chunk grows, to pull sizes towards the average. The same cutting is
used to distribute large files and to share data between versions of disk and container
images. For coding agents it is plumbing worth knowing: a snapshot of a workspace taken
after every step, or a large repository copied into a fresh sandbox, is affordable only
because nearly all of its chunks are already there.
