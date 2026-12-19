// A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
// processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
// its set, and when they are all taken the line least recently used is replaced. The same addresses run
// through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
// every miss is classified: compulsory (the block was never read before), capacity (even the fully
// associative cache had evicted it) or conflict (only the set it maps to was too small).
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.TreeSet;

public final class CacheSimulator {
    private CacheSimulator() {}

    public static final int HITS = 0, COMPULSORY = 1, CAPACITY = 2, CONFLICT = 3; // columns of the misses table
    private static final String[] STATES = {"done", "frontier", "target", "rejected"}; // how each outcome is marked
    private static final int TAG = 0, WORDS = 1, USED = 2; // columns of the cache table

    /** The result of one access: whether it hit, the line that holds the block now, and the tag that line held. */
    public record Access(boolean hit, int line, int evicted) {}

    /**
     * {@code lines} lines of {@code block} words, grouped into sets of {@code ways} lines. A block may only go into
     * the set numbered (block number mod sets); within the set a miss replaces the line least recently used.
     */
    public static final class Cache {
        private final int ways;
        private final int sets;
        private final int block;
        private final int[] tag; // line w of set s is line s * ways + w; -1 while it holds nothing
        private final int[] used; // when each line was last used

        public Cache(int lines, int ways, int block) {
            this.ways = ways;
            this.sets = lines / ways;
            this.block = block;
            this.tag = new int[lines];
            this.used = new int[lines];
            Arrays.fill(tag, -1);
            Arrays.fill(used, -1);
        }

        public int tagOf(int address) {
            return address / block / sets;
        }

        public int setOf(int address) {
            return address / block % sets;
        }

        public int offsetOf(int address) {
            return address % block;
        }

        /** Read the word at {@code address} at time {@code now}. */
        public Access access(int address, int now) {
            int wanted = tagOf(address);
            int first = setOf(address) * ways;
            int victim = first;
            for (int line = first; line < first + ways; line++) {
                if (tag[line] == wanted) {
                    used[line] = now;
                    return new Access(true, line, -1);
                }
                if (used[line] < used[victim]) {
                    victim = line; // an empty line has never been used, so it goes first
                }
            }
            int evicted = tag[victim];
            tag[victim] = wanted;
            used[victim] = now;
            return new Access(false, victim, evicted);
        }
    }

    private static List<String> lineNames(int lines, int ways) {
        int sets = lines / ways;
        List<String> names = new ArrayList<>();
        for (int s = 0; s < sets; s++) {
            for (int w = 0; w < ways; w++) {
                names.add(ways == 1 ? "set " + s : sets == 1 ? "way " + w : "set " + s + " way " + w);
            }
        }
        return names;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Hit");
        t.legend("frontier", "Compulsory miss");
        t.legend("target", "Capacity miss");
        t.legend("rejected", "Conflict miss");
        int block = input.get("block").asInt();
        int lines = input.get("lines").asInt();
        int shownWays = input.get("ways").asInt();
        int[] addresses = input.get("addresses").asIntArray();
        List<Integer> associativity = new ArrayList<>(List.of(1));
        while (associativity.get(associativity.size() - 1) < lines) {
            associativity.add(associativity.get(associativity.size() - 1) * 2);
        }
        int rows = associativity.size();
        List<String> names = new ArrayList<>();
        Cache[] caches = new Cache[rows];
        for (int k = 0; k < rows; k++) {
            int ways = associativity.get(k);
            names.add(ways == 1 ? "direct-mapped" : ways + "-way");
            caches[k] = new Cache(lines, ways, block);
        }
        int shown = associativity.indexOf(shownWays); // the cache drawn line by line
        List<Integer> blocks = new ArrayList<>(new TreeSet<>(Arrays.stream(addresses).map(a -> a / block).boxed().toList()));
        List<String> blockNames = new ArrayList<>(); // the blocks the program touches
        for (int number : blocks) {
            blockNames.add("block " + number);
        }
        List<String> offsets = new ArrayList<>();
        for (int k = 0; k < block; k++) {
            offsets.add("+" + k);
        }
        TracedGrid memory = t.table("memory", blockNames, offsets);
        for (int row = 0; row < blocks.size(); row++) {
            for (int k = 0; k < block; k++) {
                memory.set(row, k, blocks.get(row) * block + k);
            }
        }
        TracedGrid table = t.table("cache", lineNames(lines, shownWays), List.of("tag", "words", "last use"));
        TracedGrid counts = t.table("misses", names, List.of("hits", "compulsory", "capacity", "conflict"));
        int[][] tally = new int[rows][4];
        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < 4; column++) {
                counts.set(row, column, 0);
            }
        }
        Set<Integer> seen = new HashSet<>(); // blocks read at least once
        boolean[] explained = new boolean[4];
        for (int now = 0; now < addresses.length; now++) {
            int address = addresses[now];
            int tag = caches[shown].tagOf(address);
            int index = caches[shown].setOf(address);
            t.set("address", address + " = tag " + tag + ", set " + index + ", offset " + caches[shown].offsetOf(address));
            int number = address / block;
            boolean firstTime = seen.add(number);
            Access[] results = new Access[rows];
            for (int k = 0; k < rows; k++) {
                results[k] = caches[k].access(address, now);
            }
            boolean held = results[rows - 1].hit(); // did the fully associative cache, the last, still hold the block?
            int[] kinds = new int[rows];
            for (int row = 0; row < rows; row++) {
                int outcome;
                if (results[row].hit()) {
                    outcome = HITS;
                } else if (firstTime) {
                    outcome = COMPULSORY;
                } else if (!held) {
                    outcome = CAPACITY;
                } else {
                    outcome = CONFLICT;
                }
                kinds[row] = outcome;
                tally[row][outcome]++;
                counts.set(row, outcome, tally[row][outcome]);
            }
            Access result = results[shown];
            int kind = kinds[shown];
            if (!result.hit()) {
                table.set(result.line(), TAG, tag);
                table.setText(result.line(), WORDS, (number * block) + "-" + (number * block + block - 1));
            }
            table.set(result.line(), USED, now);
            table.mark(result.line(), TAG, STATES[kind]);
            memory.mark(blocks.indexOf(number), caches[shown].offsetOf(address), STATES[kind]);
            if (kind != HITS && !explained[kind]) {
                explained[kind] = true;
                if (kind == COMPULSORY) {
                    t.note("Block " + number + " has never been read: a compulsory miss brings in all " + block
                            + " words, " + (number * block) + " to " + (number * block + block - 1));
                } else if (kind == CAPACITY) {
                    t.note("Block " + number + " was read before and evicted: even a fully associative cache of " + lines
                            + " lines would have lost it. A capacity miss");
                } else {
                    t.note("Block " + number + " was pushed out of set " + index + " by other blocks that map to it, "
                            + "though a fully associative cache of the same size still holds it: a conflict miss. "
                            + "It replaces tag " + result.evicted());
                }
            }
        }
        List<String> summary = new ArrayList<>();
        for (int row = 0; row < rows; row++) {
            summary.add(names.get(row) + " " + tally[row][HITS]);
        }
        t.note("Hits out of " + addresses.length + ": " + String.join(", ", summary));
    }
}
