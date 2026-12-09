// Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
// it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
// its runs are merged into the level below, keeping only the newest version of each key. A lookup
// searches the memtable, then the runs from newest to oldest, and stops at the first match.
package topics.systems;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Objects;

public final class LsmTree {
    private static final int FILES = 5; // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
    private static final int LEVELS = 3; // level 2 is the bottom

    /** A key and its value; a null value is a tombstone, which records that the key was deleted. */
    private record Entry(int key, Integer value) {}

    private final Tracer t;
    private final int capacity; // entries the memtable holds before it is flushed
    private final int l0Runs; // runs level 0 may hold before it is merged into level 1
    private final int l1Size; // entries level 1 may hold before it is merged into level 2
    private final TracedBuckets tables;
    private final List<List<Entry>> entries = new ArrayList<>(); // what each table holds, in the order shown
    private final List<List<Integer>> levels = new ArrayList<>(); // the tables of each level, newest first
    private final List<Integer> unused = new ArrayList<>();

    public LsmTree(Tracer t, int capacity, int l0Runs, int l1Size) {
        this.t = t;
        this.capacity = capacity;
        this.l0Runs = l0Runs;
        this.l1Size = l1Size;
        List<String> names = new ArrayList<>(List.of("mem"));
        for (int k = 1; k <= FILES; k++) {
            names.add("sst " + k);
            unused.add(k);
        }
        this.tables = t.buckets("tables", 1 + FILES, names);
        for (int table = 0; table <= FILES; table++) {
            entries.add(new ArrayList<>());
        }
        for (int level = 0; level < LEVELS; level++) {
            levels.add(new ArrayList<>());
        }
    }

    /** Put a key, or with a null value delete it, by writing to the memtable. */
    public void write(int key, Integer value) {
        List<Entry> memtable = entries.get(0);
        for (int i = 0; i < memtable.size(); i++) {
            if (tables.key(0, i) == key) {
                if (value != null && memtable.get(i).value() != null) {
                    tables.setValue(0, i, value);
                    memtable.set(i, new Entry(key, value));
                    return;
                }
                tables.remove(0, i); // a tombstone replaces a value, or a value a tombstone
                memtable.remove(i);
                break;
            }
        }
        add(0, new Entry(key, value));
        if (memtable.size() == capacity) {
            flush();
        }
    }

    private void add(int table, Entry entry) {
        if (entry.value() != null) {
            tables.put(table, entry.key(), (int) entry.value());
        } else {
            tables.put(table, entry.key(), entry.key() + ": del");
        }
        entries.get(table).add(entry);
    }

    private Entry take(int table, int i) {
        tables.remove(table, i);
        return entries.get(table).remove(i);
    }

    /** Write the full memtable out, in key order, as the newest run of level 0. */
    private void flush() {
        t.note("The memtable is full: write it out in key order as a new run in level 0");
        if (levels.get(0).size() == l0Runs) {
            t.note("Level 0 already holds " + l0Runs + " runs: first merge them into level 1");
            compact(0);
        }
        int run = unused.remove(0);
        List<Entry> memtable = entries.get(0);
        while (!memtable.isEmpty()) {
            int smallest = 0;
            for (int i = 1; i < memtable.size(); i++) {
                if (memtable.get(i).key() < memtable.get(smallest).key()) {
                    smallest = i;
                }
            }
            Entry entry = take(0, smallest);
            add(run, entry);
        }
        levels.get(0).add(0, run);
        showLevels();
    }

    /** Merge every run of {@code level} with the run of the level below into one new run there. */
    private void compact(int level) {
        List<Integer> inputs = new ArrayList<>(levels.get(level)); // newest first
        inputs.addAll(levels.get(level + 1));
        boolean bottom = true;
        for (int deeper = level + 2; deeper < LEVELS; deeper++) {
            bottom = bottom && levels.get(deeper).isEmpty();
        }
        int out = unused.remove(0);
        t.enter("compact", "level", level);
        merge(inputs, out, bottom);
        t.exit();
        unused.addAll(inputs);
        Collections.sort(unused);
        levels.set(level, new ArrayList<>());
        levels.set(level + 1, new ArrayList<>(List.of(out)));
        showLevels();
        int size = entries.get(out).size();
        if (level + 1 == 1 && size > l1Size) {
            t.note("Level 1 holds " + size + " entries, more than " + l1Size + ": merge it into level 2");
            compact(1);
        }
    }

    /**
     * A k-way merge of sorted runs, newest first. For a key in several runs only the newest
     * version is kept. At the bottom level nothing older remains, so tombstones go too.
     */
    private void merge(List<Integer> inputs, int out, boolean bottom) {
        while (inputs.stream().anyMatch(run -> !entries.get(run).isEmpty())) {
            List<Integer> heads = new ArrayList<>();
            int best = -1;
            for (int j = 0; j < inputs.size(); j++) {
                int run = inputs.get(j);
                if (entries.get(run).isEmpty()) {
                    heads.add(null);
                    continue;
                }
                int key = tables.key(run, 0);
                heads.add(key);
                if (best < 0 || key < heads.get(best)) {
                    best = j; // on a tie the earlier, newer run wins
                }
            }
            Entry entry = take(inputs.get(best), 0);
            for (int j = best + 1; j < inputs.size(); j++) {
                if (Objects.equals(heads.get(j), entry.key())) {
                    take(inputs.get(j), 0); // an older version of the same key: superseded
                }
            }
            if (entry.value() != null || !bottom) {
                add(out, entry);
            } else {
                t.note("The tombstone for " + entry.key() + " has nothing older below it left to hide: drop it");
            }
        }
    }

    /** The newest value of a key, or null if it was deleted or never written. */
    public Integer get(int key) {
        t.set("looking up", key);
        t.set("runs searched", 0);
        List<Entry> memtable = entries.get(0);
        for (int i = 0; i < memtable.size(); i++) {
            if (tables.key(0, i) == key) {
                return answer(key, memtable.get(i).value(), "memtable");
            }
        }
        int searched = 0;
        for (int level = 0; level < LEVELS; level++) {
            for (int run : levels.get(level)) {
                tables.probe(run);
                searched++;
                t.set("runs searched", searched);
                int lo = 0;
                int hi = entries.get(run).size() - 1;
                while (lo <= hi) {
                    int mid = (lo + hi) / 2;
                    int found = tables.key(run, mid);
                    if (found == key) {
                        return answer(key, entries.get(run).get(mid).value(), "sst " + run);
                    }
                    if (found < key) {
                        lo = mid + 1;
                    } else {
                        hi = mid - 1;
                    }
                }
            }
        }
        t.set("result", "not found");
        return null;
    }

    /** The first match is the newest version: report it and search no further. */
    private Integer answer(int key, Integer value, String where) {
        if (value == null) {
            t.set("result", "deleted, in " + where);
            t.note("A tombstone for " + key + " in " + where + ": the key is deleted, whatever older runs hold");
        } else {
            t.set("result", value + ", in " + where);
        }
        return value;
    }

    /** Which tables make up each level, newest first: what a lookup reads to know where to search. */
    public void showLevels() {
        List<String> shown = new ArrayList<>();
        for (int level = 0; level < LEVELS; level++) {
            List<String> runs = new ArrayList<>();
            for (int run : levels.get(level)) {
                runs.add("sst " + run);
            }
            shown.add("L" + level + ": " + (runs.isEmpty() ? "-" : String.join(", ", runs)));
        }
        t.set("levels", String.join("  ", shown));
    }

    public static void run(Json input, Tracer t) {
        LsmTree tree = new LsmTree(t, input.get("memtable").asInt(), input.get("level0_runs").asInt(),
                input.get("level1_size").asInt());
        tree.showLevels();
        for (Json step : input.get("operations").asList()) {
            String kind = step.get(0).asString();
            int key = step.get(1).asInt();
            switch (kind) {
                case "put" -> tree.write(key, step.get(2).asInt());
                case "delete" -> tree.write(key, null);
                case "get" -> tree.get(key);
                default -> throw new IllegalArgumentException("unknown operation: " + kind);
            }
        }
    }
}
