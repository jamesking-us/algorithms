// Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
// only when the page was the sole target of its pointers does the directory double.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A set of non-negative integers kept in pages of {@code capacity} keys each.
 *
 * <p>The directory has 2^depth slots. Slot s points to the page holding every key whose last
 * {@code depth} bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
 * agree with it in their last d bits. The hash of a key is the key itself, so the bits that
 * choose a slot are plain to see.
 */
public final class ExtendibleHashing {
    /** The directory never grows past 2^4 = 16 slots. */
    public static final int MAX_DEPTH = 4;
    private static final String PAGE_NAMES = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    private final Tracer t;
    private final int capacity;
    private int depth = 1; // the global depth: the directory has 2^depth slots
    private final int[] local; // the local depth of every page
    private int used = 2; // pages A and B to start with; the rest are free
    private final TracedBuckets directory;
    private final TracedBuckets pages;

    public ExtendibleHashing(Tracer t, int capacity, int pages) {
        this.t = t;
        this.capacity = capacity;
        this.local = new int[pages];
        local[0] = 1;
        local[1] = 1;
        this.directory = t.buckets("directory", 2);
        List<String> names = new ArrayList<>();
        for (int page = 0; page < pages; page++) {
            names.add(name(page));
        }
        this.pages = t.buckets("pages", pages, names);
        for (int slot = 0; slot < 2; slot++) {
            directory.put(slot, slot, 1, name(slot));
        }
        t.set("global depth", depth);
    }

    private static String name(int page) {
        return String.valueOf(PAGE_NAMES.charAt(page));
    }

    /** The value in base 2, padded with zeros to at least {@code width} digits. */
    static String binary(int value, int width) {
        StringBuilder digits = new StringBuilder();
        while (value > 0 || digits.length() < width) {
            digits.insert(0, value % 2);
            value /= 2;
        }
        return digits.length() > 0 ? digits.toString() : "0";
    }

    /** The directory slot of a key: its last {@code depth} bits. */
    public int slotOf(int key) {
        return key % (1 << depth);
    }

    /** Follow the key's directory slot to its page. */
    private int locate(int key) {
        int slot = slotOf(key);
        String bits = depth == 1 ? "bit" : "bits";
        t.set("hash", key + " = " + binary(key, depth) + ", last " + depth + " " + bits + " " + binary(slot, depth)
                + " -> slot " + slot);
        directory.probe(slot);
        int page = directory.peekKey(slot, 0);
        pages.probe(page);
        return page;
    }

    /** Compare the key with every key in the page. */
    private boolean findIn(int page, int key) {
        for (int i = 0; i < pages.size(page); i++) {
            if (pages.key(page, i) == key) {
                return true;
            }
        }
        return false;
    }

    public boolean contains(int key) {
        return findIn(locate(key), key);
    }

    /** Add a key. Returns false if it was already there or there was no room to split. */
    public boolean add(int key) {
        while (true) {
            int page = locate(key);
            if (findIn(page, key)) {
                return false;
            }
            if (pages.size(page) < capacity) {
                pages.put(page, key);
                return true;
            }
            if (!split(page)) {
                return false;
            }
        }
    }

    /** Twice as many slots: slot s + 2^depth points where slot s does. */
    private void doubleDirectory() {
        int old = 1 << depth;
        int[] targets = new int[old];
        for (int slot = 0; slot < old; slot++) {
            targets[slot] = directory.peekKey(slot, 0);
        }
        depth++;
        t.note("The page's local depth equals the global depth: double the directory to " + 2 * old + " slots");
        directory.resize(2 * old);
        for (int slot = 0; slot < 2 * old; slot++) {
            int page = targets[slot % old];
            directory.put(slot, page, local[page], name(page));
        }
        t.set("global depth", depth);
    }

    /** Split a full page in two by one more bit of its keys. Returns false if there is no room. */
    private boolean split(int page) {
        if (local[page] == depth) {
            if (depth == MAX_DEPTH) {
                t.note("Page " + name(page) + " is full and the directory may not grow past " + (1 << MAX_DEPTH) + " slots");
                return false;
            }
            doubleDirectory();
        } else {
            t.note("Page " + name(page) + " has local depth " + local[page] + ", less than the global depth " + depth
                    + ": it splits without the directory growing");
        }
        if (used == pages.count()) {
            t.note("Page " + name(page) + " is full and there is no free page to split it into");
            return false;
        }
        int fresh = used++;
        int bit = local[page]; // the bit that now tells the two pages apart
        local[page] = bit + 1;
        local[fresh] = bit + 1;
        t.note("Split page " + name(page) + ": keys with bit " + bit + " set move to page " + name(fresh)
                + ", and both have local depth " + (bit + 1));
        int i = 0;
        while (i < pages.size(page)) {
            int moving = pages.key(page, i);
            if ((moving >> bit) % 2 == 1) {
                pages.remove(page, i);
                pages.put(fresh, moving);
            } else {
                i++;
            }
        }
        // Of the slots that pointed to the old page, those with the new bit set now point to the new one.
        for (int slot = 0; slot < 1 << depth; slot++) {
            if (directory.peekKey(slot, 0) == page) {
                if ((slot >> bit) % 2 == 1) {
                    directory.remove(slot, 0);
                    directory.put(slot, fresh, bit + 1, name(fresh));
                } else {
                    directory.setValue(slot, 0, bit + 1);
                }
            }
        }
        return true;
    }

    public static void run(Json input, Tracer t) {
        ExtendibleHashing table = new ExtendibleHashing(t, input.get("capacity").asInt(), input.get("pages").asInt());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "add" -> table.add(key);
                case "contains" -> table.contains(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
