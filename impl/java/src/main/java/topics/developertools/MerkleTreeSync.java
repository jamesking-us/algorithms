// Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
// that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
// hash of one file, and every node above is the hash of its two children. Compare the roots; where two
// hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
// down to the children, until it reaches the files that differ.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MerkleTreeSync {
    private MerkleTreeSync() {}

    /**
     * 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. Java has no
     * unsigned 32-bit type, so the hash is held in a long.
     */
    public static long fnv1a(String text) {
        long h = 2166136261L;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * 16777619L) % 4294967296L;
        }
        return h;
    }

    /** Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it. */
    public static int fold16(long h) {
        return (int) ((h >> 16) ^ (h % 65536));
    }

    /** A 16-bit hash as four hexadecimal digits. */
    public static String hex4(int h) {
        String digits = "0123456789abcdef";
        StringBuilder out = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            out.append(digits.charAt((h >> shift) % 16));
        }
        return out.toString();
    }

    /**
     * A hash tree over the slots of a fixed list of file names. The shape depends only on the number of
     * names, so two machines that agree on the names build trees whose nodes correspond one to one. Nodes
     * are numbered in the order they are finished: children before their parent, the root last.
     */
    public static final class HashTree {
        private final List<Integer> hash = new ArrayList<>();
        private final List<Integer> left = new ArrayList<>(); // the children of each node, or -1 for a leaf
        private final List<Integer> right = new ArrayList<>();
        private final List<Integer> file = new ArrayList<>(); // the first file under each node: for a leaf, its own
        private final int root;

        public HashTree(List<String> names, List<String> contents) {
            this.root = build(names, contents, 0, names.size());
        }

        public int root() {
            return root;
        }

        public int size() {
            return hash.size();
        }

        public int hash(int node) {
            return hash.get(node);
        }

        public int left(int node) {
            return left.get(node);
        }

        public int right(int node) {
            return right.get(node);
        }

        public int file(int node) {
            return file.get(node);
        }

        /** Build the subtree over `count` files starting at file `first`. Return its top node. */
        private int build(List<String> names, List<String> contents, int first, int count) {
            if (count == 1) {
                // A leaf hashes the name with the content; a file that is absent has empty content.
                return add(fold16(fnv1a(names.get(first) + "=" + contents.get(first))), -1, -1, first);
            }
            int half = (count + 1) / 2;
            int l = build(names, contents, first, half);
            int r = build(names, contents, first + half, count - half);
            return add(fold16(fnv1a(hex4(hash.get(l)) + hex4(hash.get(r)))), l, r, first);
        }

        private int add(int h, int l, int r, int f) {
            hash.add(h);
            left.add(l);
            right.add(r);
            file.add(f);
            return hash.size() - 1;
        }
    }

    /** Draw a tree: one traced node per tree node, showing its hash, with the file name under a leaf. */
    public static List<TracedNode> draw(HashTree tree, List<String> names, TracedNodes nodes) {
        List<TracedNode> picture = new ArrayList<>();
        for (int k = 0; k < tree.size(); k++) {
            TracedNode node = nodes.create(tree.hash(k), hex4(tree.hash(k)));
            if (tree.left(k) < 0) {
                node.note(names.get(tree.file(k)));
            } else {
                node.setLeft(picture.get(tree.left(k)));
                node.setRight(picture.get(tree.right(k)));
            }
            picture.add(node);
        }
        return picture;
    }

    public static final class Sync {
        private final HashTree ours;
        private final HashTree theirs;
        private final List<TracedNode> picture;
        private final Tracer t;
        private int compared = 0; // how many hashes have been asked for and compared
        private final List<Integer> differing = new ArrayList<>(); // the files found to differ

        public Sync(HashTree ours, HashTree theirs, List<TracedNode> picture, Tracer t) {
            this.ours = ours;
            this.theirs = theirs;
            this.picture = picture;
            this.t = t;
        }

        public int compared() {
            return compared;
        }

        public List<Integer> differing() {
            return differing;
        }

        /** Compare one node of our tree with the same node of theirs, and go down only if they differ. */
        public void compare(int node) {
            int mine = picture.get(node).value();
            int yours = theirs.hash(node); // in a real sync this is one request to the other machine
            compared++;
            t.set("their hash", hex4(yours));
            t.set("hashes compared", compared);
            if (mine == yours) {
                picture.get(node).mark("done"); // everything below is the same: skip it
            } else if (ours.left(node) < 0) {
                picture.get(node).mark("target");
                differing.add(ours.file(node));
            } else {
                picture.get(node).mark("path");
                compare(ours.left(node));
                compare(ours.right(node));
            }
        }
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Same hash: skip everything below");
        t.legend("path", "Hashes differ: look below");
        t.legend("target", "This file differs");
        List<String> names = strings(input.get("names"));
        List<String> ourFiles = strings(input.get("ours"));
        List<String> theirFiles = strings(input.get("theirs"));
        HashTree ours = new HashTree(names, ourFiles);
        HashTree theirs = new HashTree(names, theirFiles);
        List<TracedNode> picture = draw(ours, names, t.nodes("our tree", "tree"));
        Sync sync = new Sync(ours, theirs, picture, t);
        sync.compare(ours.root());
        int files = names.size();
        if (sync.differing().isEmpty()) {
            t.note("The roots are equal, so all " + files + " files are: one comparison instead of " + files);
            return;
        }
        List<String> found = new ArrayList<>();
        for (int file : sync.differing()) {
            if (ourFiles.get(file).isEmpty()) {
                t.note("File " + names.get(file) + " exists only on their side: fetch it");
            } else if (theirFiles.get(file).isEmpty()) {
                t.note("File " + names.get(file) + " exists only on our side: send it");
            }
            found.add(names.get(file));
        }
        t.note(sync.compared() + " hashes compared to find " + found.size() + " of " + files
                + " files that differ (" + String.join(", ", found) + "). Comparing the hash of every file takes "
                + files);
    }
}
