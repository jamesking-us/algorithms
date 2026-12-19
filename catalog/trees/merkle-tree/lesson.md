## The idea

You hold one short value that you trust, and someone you do not trust hands you a piece of
a large file. Is the piece genuine? A hash of the whole file would answer that only after
you had the whole file. A list of the hashes of all the pieces would work, but the list
grows with the file and would itself have to be trusted.

A Merkle tree gets both: one short value that stands for everything, and a short check for
a single piece.

- Cut the data into **blocks** and hash each one. These hashes are the leaves.
- Hash the leaves two at a time: each pair gives one hash, their parent.
- Repeat with the parents until one hash is left: the **root**.

Every node is the hash of what is below it, so the root depends on every block and on the
order they are in. Change one letter anywhere and the root changes.

On screen a node shows its hash as four hexadecimal digits, and a leaf has its block
written beside it. In **Eight blocks** the tree is built from left to right: two leaves,
their parent, the next two leaves, their parent, the parent of those two, and so on. Each
time a parent is made, its two children are read first.

The hash here is a toy, so that it fits in a node: 32-bit FNV-1a, folded to 16 bits, with
every step written out in each of the eight languages. A real tree uses a cryptographic
hash such as SHA-256, with 256 bits.

## Why it works

**An inclusion proof.** To prove that "fox" is block 5, the owner of the tree walks from
its leaf up to the root and hands over the **sibling** at each level: the other child of
the same parent. In **Eight blocks** these are `86da` on the left, `bc47` on the right and
`b06d` on the left, the three nodes marked as discovered. That is the whole proof.

The verifier has the block, the proof and the root, and nothing else. It hashes "fox" and
gets `a5fd`. It combines that with `86da` and gets `c49f`, then with `bc47` and gets
`739a`, then with `b06d` and gets `f152`. The variable `hash` shows each step. `f152` is
the root, so the block is accepted. The verifier never saw the other seven blocks, yet
every one of them is accounted for: each sibling hash stands for a whole subtree.

**Why that is convincing.** To get a different block accepted, a cheat would have to
produce the same hash from different input at some level of the path. For a cryptographic
hash nobody knows how to do that. **A changed block** hands the verifier "cow" with the
proof that was made for "cat": the hashes come out as `48c7`, `9251`, `0484`, `e857`. Not
one of them is the hash in the tree at that place, and the last is not the root.

Each step of the proof says on which side the sibling goes, and hashing two values in the
other order gives a different result. So a proof fixes where the block is, not only that
it is somewhere.

**Finding a difference.** Two computers each hold a copy of the same data and want to know
whether the copies agree, and if not, where. Each builds the tree. If the roots are equal,
the copies are equal, and one comparison settled it. If they differ, compare the two
children: a pair with equal hashes has equal blocks below it and is ruled out without
looking further; a pair that differs is opened. **Two trees, one different block** finds
the changed block 6 after comparing 7 pairs of hashes. Three subtrees, holding seven of
the eight blocks, were ruled out by one comparison each.

**An odd one out.** With a number of blocks that is not a power of two, some level has a
node without a partner. This tree **promotes** it: the node moves up unchanged until it
has a partner. It is not paired with a copy of itself. Put as a rule: a node over n blocks
takes the largest power of two below n on its left and the rest on its right. In **Five
blocks** the left side takes four, and "eel" hangs directly under the root beside the hash
of the other four. Its proof is a single hash. The proof for "bee" has three, and the last
of them is the leaf of "eel" itself, standing in for a subtree.

## Cost

For n blocks:

| | Hashes |
|---|---|
| Build | n for the blocks and n − 1 for the pairs |
| Size of a proof | at most ⌈log₂ n⌉ |
| Verify a proof | one for the block and one for each proof hash |
| Compare two trees that differ in d blocks | 1 if d = 0; about 2 · d · log₂ n otherwise |
| Change one block | the log₂ n hashes on its path |

The tree takes O(n) space: 2n − 1 hashes. A proof for one block out of a million is 20
hashes. With SHA-256 that is 640 bytes, whatever the size of the blocks.

## Pitfalls

- **Hashing leaves and pairs the same way.** If a block and a pair of hashes go through
  the same function, the two child hashes of an inner node, written one after the other,
  can be passed off as a block. Here a block is hashed after a 0 byte and a pair after a
  1 byte, so the two can never be confused.
- **Duplicating the odd node.** Pairing a lone node with a copy of itself looks harmless,
  but then the lists a, b, c and a, b, c, c have the same root. Bitcoin's tree does this
  and had to add a check against it. Promoting avoids the problem.
- **Forgetting the side.** A proof that lists only hashes cannot be verified: the verifier
  must know whether each one goes on the left or the right, from a flag or from the block
  number.
- **Trusting the root that came with the proof.** The root must reach the verifier some
  other way. A proof and a root from the same stranger prove nothing.
- **Proving absence.** A proof shows that a block is in the tree. Showing that something
  is not in it needs more: sorted leaves, or a tree with a fixed place for every possible
  key.
- **Comparing trees over shifted data.** The comparison assumes both copies have the same
  number of blocks in the same places. One block inserted at the front moves every other
  block, and every leaf differs. Real systems cut the data by key range or by content.
- **A short hash.** With 16 bits there are 65,536 possible hashes, and two blocks with the
  same one turn up after a few hundred tries. That is fine for a picture and useless
  against an attacker.

## In practice

Git names every file, directory and commit by the hash of its contents, and a directory's
contents include the hashes of what is in it: one commit hash stands for the whole tree of
files. A Bitcoin block header holds the Merkle root of its transactions, which lets a
light client check that a payment is in a block from a proof of a few hundred bytes.
Certificate Transparency logs publish a root and give inclusion proofs for certificates;
their tree uses the same split rule as the one here.

The comparison of two trees is how Dynamo-style databases such as Cassandra repair
replicas: they exchange hashes from the root down and send only the ranges that differ.
File systems such as ZFS and Btrfs keep the checksum of every block in the block that
points to it, so that a read is verified against the root on the way down. BitTorrent and
IPFS check each piece they receive from a stranger in the same way.
