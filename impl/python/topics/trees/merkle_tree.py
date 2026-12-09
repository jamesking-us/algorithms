"""A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them."""

from algoviz import TracedNode, Tracer

OFFSET = 2166136261  # where the 32-bit FNV-1a hash starts
PRIME = 16777619  # what it multiplies by after every byte
LEAF = 0  # the first byte hashed for a block
INNER = 1  # the first byte hashed for a pair of hashes
HEX = "0123456789abcdef"


def mix(state: int, byte: int) -> int:
    """One step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57."""
    return ((state ^ byte) * PRIME) & 0xFFFFFFFF


def fold(state: int) -> int:
    """Fold a 32-bit state into the 16 bits that this tree stores and shows."""
    return (state >> 16) ^ (state & 0xFFFF)


def hash_block(block: str) -> int:
    """The hash of a data block: a string of ASCII characters."""
    state = mix(OFFSET, LEAF)
    for letter in block:
        state = mix(state, ord(letter))
    return fold(state)


def hash_pair(left: int, right: int) -> int:
    """The hash of two hashes, in this order."""
    state = mix(OFFSET, INNER)
    state = mix(state, left >> 8)
    state = mix(state, left & 0xFF)
    state = mix(state, right >> 8)
    state = mix(state, right & 0xFF)
    return fold(state)


def hex4(value: int) -> str:
    """A 16-bit hash as four hexadecimal digits."""
    return HEX[(value >> 12) & 15] + HEX[(value >> 8) & 15] + HEX[(value >> 4) & 15] + HEX[value & 15]


class MerkleTree:
    """A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.

    A node over n > 1 blocks puts the largest power of two below n on its left and the rest
    on its right. A block left over at the end of a level is therefore not paired with a
    copy of itself: it moves up unchanged until it has a partner.
    """

    def __init__(self, t: Tracer, id: str, blocks: list[str]) -> None:
        self.t = t
        self.nodes = t.nodes(id, layout="tree")
        self.leaves: list[TracedNode] = []  # the leaf of each block, by block number
        self.parents: list[TracedNode | None] = []  # by node id
        self.sizes: list[int] = []  # how many blocks lie under each node, by node id
        self.marked: list[TracedNode] = []  # nodes still marked by the last operation
        self.compared = 0  # how many pairs of nodes the last comparison of two trees looked at
        self.root = self.build(blocks, 0, len(blocks))
        self.nodes.pointer("root", self.root)

    def build(self, blocks: list[str], first: int, count: int) -> TracedNode:
        """Build the subtree over `count` blocks starting at block `first`. Returns its top node."""
        if count == 1:
            leaf = self.create(hash_block(blocks[first]), 1)
            leaf.note(blocks[first])
            self.leaves.append(leaf)
            return leaf
        half = 1
        while half * 2 < count:
            half *= 2
        left = self.build(blocks, first, half)
        right = self.build(blocks, first + half, count - half)
        if count - half < half:
            self.t.note(f"The left side takes {half} of these {count} blocks and the right side the other {count - half}: "
                        "the shorter subtree is paired as it is, not padded with copies")
        left_hash = left.value
        right_hash = right.value
        top = self.create(hash_pair(left_hash, right_hash), count)
        top.right = right
        top.left = left
        self.parents[left.id] = top
        self.parents[right.id] = top
        return top

    def prove(self, index: int) -> list[tuple[TracedNode, bool]]:
        """The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.

        Each step also says whether the sibling is on the left. The proof holds one hash for
        each level, however many blocks there are.
        """
        self.clear_marks()
        self.t.note(f"Prove that block {index} is in the tree: collect the sibling of every node on the way up")
        proof: list[tuple[TracedNode, bool]] = []
        shown = ""
        node = self.leaves[index]
        self.mark(node, "target")
        while node is not self.root:
            above = self.parents[node.id]
            on_left = above.right is node
            sibling = above.left if on_left else above.right
            self.mark(sibling, "frontier")
            proof.append((sibling, on_left))
            shown += (", " if shown else "") + ("left " if on_left else "right ") + hex4(sibling.peek())
            self.t.set("proof", shown)
            node = above
            self.mark(node, "path")
        return proof

    def verify(self, index: int, block: str, proof: list[tuple[TracedNode, bool]]) -> bool:
        """Does `block` with this proof lead to the root?

        The answer comes from the block, the proof hashes and the root hash only. `index` is
        used just to show the verdict on the leaf that the proof was made for.
        """
        self.t.note(f'Verify "{block}": hash it, then combine with each proof hash in turn')
        current = hash_block(block)
        self.t.set("hash", hex4(current))
        for sibling, on_left in proof:
            other = sibling.value
            current = hash_pair(other, current) if on_left else hash_pair(current, other)
            self.t.set("hash", hex4(current))
        expected = self.root.value
        accepted = current == expected
        if accepted:
            self.t.note(f'{hex4(current)} is the root: "{block}" is the block that was hashed into the tree')
            self.mark(self.leaves[index], "done")
        else:
            self.t.note(f'{hex4(current)} is not the root {hex4(expected)}: "{block}" is not what was hashed into the tree')
            self.mark(self.leaves[index], "rejected")
        return accepted

    def differences(self, other: "MerkleTree") -> list[int]:
        """The numbers of the blocks in which a tree over equally many blocks differs from this one."""
        self.clear_marks()
        self.t.note("Compare the two trees from the roots down: equal hashes mean equal blocks below")
        found: list[int] = []
        self.compared = 0
        self.compare(self.root, other.root, 0, found)
        return found

    def compare(self, mine: TracedNode, theirs: TracedNode, first: int, found: list[int]) -> None:
        """Compare two nodes in the same place in the two trees, over the blocks from `first` on."""
        my_hash = mine.value
        their_hash = theirs.value
        self.compared += 1
        self.t.set("compared", self.compared)
        if my_hash == their_hash:
            # Everything below is the same: there is nothing to look for here.
            self.mark(mine, "rejected")
            theirs.mark("rejected")
            return
        left = mine.left
        if left is None:
            self.mark(mine, "target")
            theirs.mark("target")
            found.append(first)
            self.t.note(f"Block {first} differs")
            return
        self.mark(mine, "path")
        theirs.mark("path")
        self.compare(left, theirs.left, first, found)
        self.compare(mine.right, theirs.right, first + self.sizes[left.id], found)

    def create(self, value: int, size: int) -> TracedNode:
        """A new node that holds a hash and stands over `size` blocks."""
        self.parents.append(None)
        self.sizes.append(size)
        return self.nodes.create(value, hex4(value))

    def mark(self, node: TracedNode, state: str) -> None:
        """Mark a node until the next operation clears it."""
        node.mark(state)
        if node not in self.marked:
            self.marked.append(node)

    def clear_marks(self) -> None:
        """Remove the marks the last operation left."""
        for node in self.marked:
            node.mark("idle")
        self.marked.clear()


def run(input: dict, t: Tracer) -> None:
    blocks = input["blocks"]
    tree = MerkleTree(t, "tree", blocks)
    t.set("root", hex4(tree.root.peek()))
    proved = 0  # the block that the last proof was made for
    proof: list[tuple[TracedNode, bool]] = []
    for operation in input["operations"]:
        if operation[0] == "prove":
            proved = operation[1]
            proof = tree.prove(proved)
        elif operation[0] == "verify":
            tree.verify(proved, operation[1], proof)
    # A second tree over as many blocks, to be compared with the first.
    copy = input["copy"]
    if len(copy) == len(blocks):
        other = MerkleTree(t, "copy", copy)
        tree.differences(other)
