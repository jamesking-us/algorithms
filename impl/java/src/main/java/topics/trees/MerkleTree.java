// A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.
 *
 * <p>A node over n > 1 blocks puts the largest power of two below n on its left and the rest
 * on its right. A block left over at the end of a level is therefore not paired with a
 * copy of itself: it moves up unchanged until it has a partner.
 */
public final class MerkleTree {
    private static final long OFFSET = 2166136261L;  // where the 32-bit FNV-1a hash starts
    private static final long PRIME = 16777619L;  // what it multiplies by after every byte
    private static final long LEAF = 0;  // the first byte hashed for a block
    private static final long INNER = 1;  // the first byte hashed for a pair of hashes
    private static final String HEX = "0123456789abcdef";

    /** One step of an inclusion proof: a sibling, and whether it is on the left. */
    public record Step(TracedNode sibling, boolean onLeft) {}

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<TracedNode> leaves = new ArrayList<>();  // the leaf of each block, by block number
    private final List<TracedNode> parents = new ArrayList<>();  // by node id
    private final List<Integer> sizes = new ArrayList<>();  // how many blocks lie under each node, by node id
    private final List<TracedNode> marked = new ArrayList<>();  // nodes still marked by the last operation
    private int compared;  // how many pairs of nodes the last comparison of two trees looked at
    private final TracedNode root;

    public MerkleTree(Tracer t, String id, List<String> blocks) {
        this.t = t;
        nodes = t.nodes(id, "tree");
        root = build(blocks, 0, blocks.size());
        nodes.pointer("root", root);
    }

    public TracedNode root() {
        return root;
    }

    /** One step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57. */
    private static long mix(long state, long value) {
        return ((state ^ value) * PRIME) & 0xFFFFFFFFL;
    }

    /** Fold a 32-bit state into the 16 bits that this tree stores and shows. */
    private static int fold(long state) {
        return (int) ((state >> 16) ^ (state & 0xFFFF));
    }

    /** The hash of a data block: a string of ASCII characters. */
    public static int hashBlock(String block) {
        long state = mix(OFFSET, LEAF);
        for (int i = 0; i < block.length(); i++) {
            state = mix(state, block.charAt(i));
        }
        return fold(state);
    }

    /** The hash of two hashes, in this order. */
    public static int hashPair(int left, int right) {
        long state = mix(OFFSET, INNER);
        state = mix(state, left >> 8);
        state = mix(state, left & 0xFF);
        state = mix(state, right >> 8);
        state = mix(state, right & 0xFF);
        return fold(state);
    }

    /** A 16-bit hash as four hexadecimal digits. */
    public static String hex4(int value) {
        return "" + HEX.charAt((value >> 12) & 15) + HEX.charAt((value >> 8) & 15) + HEX.charAt((value >> 4) & 15)
                + HEX.charAt(value & 15);
    }

    /** Build the subtree over `count` blocks starting at block `first`. Returns its top node. */
    private TracedNode build(List<String> blocks, int first, int count) {
        if (count == 1) {
            TracedNode leaf = create(hashBlock(blocks.get(first)), 1);
            leaf.note(blocks.get(first));
            leaves.add(leaf);
            return leaf;
        }
        int half = 1;
        while (half * 2 < count) {
            half *= 2;
        }
        TracedNode left = build(blocks, first, half);
        TracedNode right = build(blocks, first + half, count - half);
        if (count - half < half) {
            t.note("The left side takes " + half + " of these " + count + " blocks and the right side the other "
                    + (count - half) + ": the shorter subtree is paired as it is, not padded with copies");
        }
        int leftHash = left.value();
        int rightHash = right.value();
        TracedNode top = create(hashPair(leftHash, rightHash), count);
        top.setRight(right);
        top.setLeft(left);
        parents.set(left.id(), top);
        parents.set(right.id(), top);
        return top;
    }

    /**
     * The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.
     *
     * <p>Each step also says whether the sibling is on the left. The proof holds one hash for
     * each level, however many blocks there are.
     */
    public List<Step> prove(int index) {
        clearMarks();
        t.note("Prove that block " + index + " is in the tree: collect the sibling of every node on the way up");
        List<Step> proof = new ArrayList<>();
        String shown = "";
        TracedNode node = leaves.get(index);
        mark(node, "target");
        while (node != root) {
            TracedNode above = parents.get(node.id());
            boolean onLeft = above.right() == node;
            TracedNode sibling = onLeft ? above.left() : above.right();
            mark(sibling, "frontier");
            proof.add(new Step(sibling, onLeft));
            shown += (shown.isEmpty() ? "" : ", ") + (onLeft ? "left " : "right ") + hex4(sibling.peek());
            t.set("proof", shown);
            node = above;
            mark(node, "path");
        }
        return proof;
    }

    /**
     * Does `block` with this proof lead to the root?
     *
     * <p>The answer comes from the block, the proof hashes and the root hash only. `index` is
     * used just to show the verdict on the leaf that the proof was made for.
     */
    public boolean verify(int index, String block, List<Step> proof) {
        t.note("Verify \"" + block + "\": hash it, then combine with each proof hash in turn");
        int current = hashBlock(block);
        t.set("hash", hex4(current));
        for (Step step : proof) {
            int other = step.sibling().value();
            current = step.onLeft() ? hashPair(other, current) : hashPair(current, other);
            t.set("hash", hex4(current));
        }
        int expected = root.value();
        boolean accepted = current == expected;
        if (accepted) {
            t.note(hex4(current) + " is the root: \"" + block + "\" is the block that was hashed into the tree");
            mark(leaves.get(index), "done");
        } else {
            t.note(hex4(current) + " is not the root " + hex4(expected) + ": \"" + block
                    + "\" is not what was hashed into the tree");
            mark(leaves.get(index), "rejected");
        }
        return accepted;
    }

    /** The numbers of the blocks in which a tree over equally many blocks differs from this one. */
    public List<Integer> differences(MerkleTree other) {
        clearMarks();
        t.note("Compare the two trees from the roots down: equal hashes mean equal blocks below");
        List<Integer> found = new ArrayList<>();
        compared = 0;
        compare(root, other.root, 0, found);
        return found;
    }

    /** Compare two nodes in the same place in the two trees, over the blocks from `first` on. */
    private void compare(TracedNode mine, TracedNode theirs, int first, List<Integer> found) {
        int myHash = mine.value();
        int theirHash = theirs.value();
        compared++;
        t.set("compared", compared);
        if (myHash == theirHash) {
            // Everything below is the same: there is nothing to look for here.
            mark(mine, "rejected");
            theirs.mark("rejected");
            return;
        }
        TracedNode left = mine.left();
        if (left == null) {
            mark(mine, "target");
            theirs.mark("target");
            found.add(first);
            t.note("Block " + first + " differs");
            return;
        }
        mark(mine, "path");
        theirs.mark("path");
        compare(left, theirs.left(), first, found);
        compare(mine.right(), theirs.right(), first + sizes.get(left.id()), found);
    }

    /** A new node that holds a hash and stands over `size` blocks. */
    private TracedNode create(int value, int size) {
        parents.add(null);
        sizes.add(size);
        return nodes.create(value, hex4(value));
    }

    /** Mark a node until the next operation clears it. */
    private void mark(TracedNode node, String state) {
        node.mark(state);
        if (!marked.contains(node)) {
            marked.add(node);
        }
    }

    /** Remove the marks the last operation left. */
    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("idle");
        }
        marked.clear();
    }

    private static List<String> strings(Json list) {
        List<String> values = new ArrayList<>();
        for (Json item : list.asList()) {
            values.add(item.asString());
        }
        return values;
    }

    public static void run(Json input, Tracer t) {
        List<String> blocks = strings(input.get("blocks"));
        MerkleTree tree = new MerkleTree(t, "tree", blocks);
        t.set("root", hex4(tree.root().peek()));
        int proved = 0;  // the block that the last proof was made for
        List<Step> proof = new ArrayList<>();
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("prove")) {
                proved = operation.get(1).asInt();
                proof = tree.prove(proved);
            } else if (name.equals("verify")) {
                tree.verify(proved, operation.get(1).asString(), proof);
            }
        }
        // A second tree over as many blocks, to be compared with the first.
        List<String> copy = strings(input.get("copy"));
        if (copy.size() == blocks.size()) {
            MerkleTree other = new MerkleTree(t, "copy", copy);
            tree.differences(other);
        }
    }
}
