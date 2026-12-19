// Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
// level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
// and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
// filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
// and shares everything else, so an older version stays valid for as long as its root is kept.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A map from short strings to integers, with every saved version still readable. */
public final class HashArrayMappedTrie {
    private static final int BITS = 2; // hash bits used per level
    private static final int FAN = 4; // slots per node: two bits choose one of four
    private static final int LEVELS = 4; // the 8-bit hash is used up after four levels
    private static final int BRANCH = 0, LEAF = 1, CLASH = 2; // the kinds of node

    /** The 32-bit FNV-1a hash of an ASCII string. */
    public static long fnv1a(String text) {
        long h = 2166136261L;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = h * 16777619L % 4294967296L;
        }
        return h;
    }

    /** The low eight bits of the hash: short, so that a path can be read and full collisions are easy to find. */
    public static int shortHash(String key) {
        return (int) (fnv1a(key) % 256);
    }

    /** The two bits of the hash that choose a slot at this level: the lowest pair at the root. */
    public static int slotOf(int h, int level) {
        return (h >> (BITS * level)) % FAN;
    }

    /** How many bits are 1. */
    public static int popcount(int bits) {
        int count = 0;
        int rest = bits;
        while (rest > 0) {
            count += rest % 2;
            rest /= 2;
        }
        return count;
    }

    /** The bitmap as four digits, slot 0 on the left, in the order the children are drawn. */
    public static String bitmapText(int bitmap) {
        StringBuilder text = new StringBuilder();
        for (int slot = 0; slot < FAN; slot++) {
            text.append((bitmap >> slot & 1) != 0 ? '1' : '0');
        }
        return text.toString();
    }

    /** The slots a hash chooses, level by level. */
    public static String slotsText(int h) {
        StringBuilder text = new StringBuilder();
        for (int level = 0; level < LEVELS; level++) {
            if (level > 0) {
                text.append('-');
            }
            text.append(slotOf(h, level));
        }
        return text.toString();
    }

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Integer> kind = new ArrayList<>(); // by node number
    private final List<Integer> bitmap = new ArrayList<>();
    private final List<String> key = new ArrayList<>();
    private List<TracedNode> marked = new ArrayList<>();
    private final List<TracedNode> saved = new ArrayList<>(); // the roots of the versions that are kept
    private TracedNode root;

    public HashArrayMappedTrie(Tracer t) {
        this.t = t;
        this.nodes = t.nodes("trie", "tree");
        this.root = branch(0, new ArrayList<>());
        nodes.pointer("root", root);
    }

    private TracedNode enrol(TracedNode node, int nodeKind, int nodeBitmap, String nodeKey) {
        kind.add(nodeKind);
        bitmap.add(nodeBitmap);
        key.add(nodeKey);
        mark(node, "frontier");
        return node;
    }

    /** A new node with a child for each 1 in the bitmap, in slot order. */
    private TracedNode branch(int bits, List<TracedNode> children) {
        TracedNode node = nodes.create(bits, bitmapText(bits));
        node.setChildren(children);
        return enrol(node, BRANCH, bits, "");
    }

    private TracedNode leaf(String name, int value) {
        TracedNode node = nodes.create(value, name);
        node.note(String.valueOf(value));
        return enrol(node, LEAF, 0, name);
    }

    /** A node for keys whose whole hashes are equal: a plain list, searched key by key. */
    private TracedNode clash(List<TracedNode> entries) {
        TracedNode node = nodes.create(0, "same");
        node.setChildren(entries);
        return enrol(node, CLASH, 0, "");
    }

    /** Make a new version in which the key maps to the value. The old root is untouched. */
    public void insert(String name, int value) {
        clearMarks();
        TracedNode old = root;
        int firstNew = kind.size(); // nodes numbered from here on are made by this insert
        root = put(old, name, value, shortHash(name), 0);
        nodes.pointer("root", root);
        release(old);
        if (saved.contains(old)) {
            for (TracedNode copy : new ArrayList<>(marked)) {
                for (TracedNode child : copy.children()) {
                    if (child.id() < firstNew) {
                        mark(child, "tree"); // the old version has this subtree too
                    }
                }
            }
        }
    }

    /** A copy of the branch {@code node}, which is at {@code level}, with the key added or replaced below it. */
    private TracedNode put(TracedNode node, String name, int value, int h, int level) {
        int bits = bitmap.get(node.id());
        int bit = 1 << slotOf(h, level);
        int index = popcount(bits & (bit - 1)); // the filled slots before this one
        List<TracedNode> children = new ArrayList<>(node.children());
        if ((bits & bit) == 0) {
            children.add(index, leaf(name, value));
            return branch(bits | bit, children);
        }
        TracedNode child = children.get(index);
        if (kind.get(child.id()) == BRANCH) {
            children.set(index, put(child, name, value, h, level + 1));
        } else if (kind.get(child.id()) == LEAF) {
            TracedNode added = leaf(name, value);
            children.set(index, key.get(child.id()).equals(name) ? added : split(child, added, level + 1));
        } else {
            List<TracedNode> entries = new ArrayList<>();
            for (TracedNode entry : child.children()) {
                if (!key.get(entry.id()).equals(name)) {
                    entries.add(entry);
                }
            }
            entries.add(leaf(name, value));
            children.set(index, clash(entries));
        }
        return branch(bits, children);
    }

    /** A subtree for two leaves whose hashes agree on every level above {@code level}: branch until they part. */
    private TracedNode split(TracedNode old, TracedNode fresh, int level) {
        if (level == LEVELS) {
            return clash(List.of(old, fresh));
        }
        int a = slotOf(shortHash(key.get(old.id())), level);
        int b = slotOf(shortHash(key.get(fresh.id())), level);
        if (a == b) {
            TracedNode below = split(old, fresh, level + 1);
            return branch(1 << a, List.of(below));
        }
        return branch((1 << a) | (1 << b), a < b ? List.of(old, fresh) : List.of(fresh, old));
    }

    /** Keep the current version. Returns its number, counting from 1. */
    public int save() {
        saved.add(root);
        nodes.pointer("v" + saved.size(), root);
        return saved.size();
    }

    private static void reach(TracedNode node, boolean[] live) {
        if (!live[node.id()]) {
            live[node.id()] = true;
            for (TracedNode child : node.children()) {
                reach(child, live);
            }
        }
    }

    /** Free the nodes of a replaced root that no kept version and no newer root can reach. */
    private void release(TracedNode old) {
        boolean[] live = new boolean[kind.size()];
        reach(root, live);
        for (TracedNode kept : saved) {
            reach(kept, live);
        }
        sweep(old, live);
    }

    private void sweep(TracedNode node, boolean[] live) {
        if (!live[node.id()]) {
            live[node.id()] = true; // freed: not to be visited again
            nodes.free(node);
            for (TracedNode child : node.children()) {
                sweep(child, live);
            }
        }
    }

    /** The value of the key in a saved version, or in the current one (version 0). Null if it has none. */
    public Integer get(String name, int version) {
        clearMarks();
        int h = shortHash(name);
        TracedNode node = version == 0 ? root : saved.get(version - 1);
        int level = 0;
        while (kind.get(node.id()) == BRANCH) {
            nodes.pointer("cur", node);
            int slot = slotOf(h, level);
            int bits = bitmap.get(node.id());
            int bit = 1 << slot;
            if ((bits & bit) == 0) {
                mark(node, "target");
                t.note("Slot " + slot + " of bitmap " + bitmapText(bits) + " is 0: no key whose hash goes this way is stored");
                nodes.drop("cur");
                return null;
            }
            int index = popcount(bits & (bit - 1));
            t.note("Slot " + slot + " of bitmap " + bitmapText(bits) + " is 1, with " + index
                    + " filled before it: follow child " + index);
            node = node.childAt(index);
            level++;
        }
        nodes.pointer("cur", node);
        List<TracedNode> entries = kind.get(node.id()) == LEAF ? List.of(node) : node.children();
        Integer found = null;
        for (TracedNode entry : entries) {
            if (found == null && key.get(entry.id()).equals(name)) {
                mark(entry, "path");
                found = entry.value();
            }
        }
        if (found == null) {
            mark(node, "target");
            t.note("The hash leads here, but the key stored here is not \"" + name + "\"");
        }
        nodes.drop("cur");
        return found;
    }

    private void mark(TracedNode node, String state) {
        node.mark(state);
        marked.add(node);
    }

    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("idle");
        }
        marked = new ArrayList<>();
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "New node");
        t.legend("tree", "Shared with the saved version");
        t.legend("path", "Found");
        t.legend("target", "Miss decided here");
        HashArrayMappedTrie hamt = new HashArrayMappedTrie(t);
        for (Json operation : input.get("operations").asList()) {
            String what = operation.get(0).asString();
            if (what.equals("insert")) {
                String name = operation.get(1).asString();
                int value = operation.get(2).asInt();
                t.note("Insert \"" + name + "\" = " + value + ". Its hash chooses slots " + slotsText(shortHash(name))
                        + ", one per level");
                hamt.insert(name, value);
            } else if (what.equals("save")) {
                int version = hamt.save();
                t.note("Keep this version as v" + version + ": from now on its nodes may be shared but never changed or freed");
            } else if (what.equals("get")) {
                String name = operation.get(1).asString();
                int version = operation.size() > 2 ? operation.get(2).asInt() : 0;
                String where = version > 0 ? "v" + version : "the current version";
                t.note("Look up \"" + name + "\" in " + where + ". Its hash chooses slots " + slotsText(shortHash(name)));
                Integer value = hamt.get(name, version);
                t.set("\"" + name + "\" in " + where, value == null ? "none" : value);
            }
        }
    }
}
