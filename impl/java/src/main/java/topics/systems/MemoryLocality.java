// The same values added up twice: once from an array, once from a linked list. Both walks visit every value
// once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
// a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
// several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
// need a fetch for every node. How many depends on where the nodes are, which the input decides.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

public final class MemoryLocality {
    private MemoryLocality() {}

    private static final int VALUE = 0, NEXT = 1; // the first two words of a node; any others are never read here
    private static final int END = -1; // the next address of the last node
    private static final int WORDS = 0, USED = 1; // columns of the cache table

    /** One word of memory, and how to show it. */
    private record Word(int value, String text) {}

    /** The words the walks can read, and a fully associative cache of {@code capacity} lines of {@code line} words. */
    private static final class Memory {
        private final Tracer t;
        private final TreeMap<Integer, Word> contents; // address -> the word
        private final int line;
        private final List<Integer> numbers = new ArrayList<>(); // the lines that hold anything
        private final TracedGrid grid;
        private final TracedGrid table;
        private final Set<Integer> touched = new HashSet<>(); // addresses that already have a mark
        private final Set<String> explained = new HashSet<>();
        private final int[] held; // the line in each slot, -1 while it is empty
        private final int[] used; // the read that last used each slot
        private int reads = 0;
        private int hits = 0;
        private int misses = 0;

        Memory(TreeMap<Integer, Word> contents, int line, int capacity, Tracer t) {
            this.t = t;
            this.contents = contents;
            this.line = line;
            List<String> spans = new ArrayList<>();
            for (int address : contents.keySet()) {
                if (!numbers.contains(address / line)) {
                    numbers.add(address / line);
                    spans.add(span(address / line));
                }
            }
            this.grid = t.table("memory", spans, numbered("+", line));
            for (Map.Entry<Integer, Word> entry : contents.entrySet()) {
                int address = entry.getKey();
                grid.setText(numbers.indexOf(address / line), address % line, entry.getValue().text());
            }
            this.table = t.table("cache", numbered("slot ", capacity), List.of("words", "last use"));
            this.held = new int[capacity];
            this.used = new int[capacity];
            Arrays.fill(held, -1);
            Arrays.fill(used, -1);
        }

        private static List<String> numbered(String before, int count) {
            List<String> names = new ArrayList<>();
            for (int k = 0; k < count; k++) {
                names.add(before + k);
            }
            return names;
        }

        private static int indexOf(int[] items, int wanted) {
            for (int k = 0; k < items.length; k++) {
                if (items[k] == wanted) {
                    return k;
                }
            }
            return -1;
        }

        private String span(int number) {
            return (number * line) + "-" + (number * line + line - 1);
        }

        /** Begin a walk with an empty cache and the counters at zero. */
        void start() {
            for (int slot = 0; slot < held.length; slot++) {
                if (held[slot] != -1) {
                    held[slot] = -1;
                    used[slot] = -1;
                    table.clear(slot, WORDS);
                    table.clear(slot, USED);
                    table.mark(slot, WORDS, "idle");
                }
            }
            reads = 0;
            hits = 0;
            misses = 0;
            t.set("reads", 0);
            t.set("hits", 0);
            t.set("misses", 0);
        }

        /** Say something the first time it happens. */
        private void explain(String topic, String text) {
            if (explained.add(topic)) {
                t.note(text);
            }
        }

        /** Read one word, through the cache. */
        int read(int address) {
            int number = address / line;
            int row = numbers.indexOf(number);
            grid.get(row, address % line);
            reads++;
            t.set("reads", reads);
            touched.add(address);
            int slot = indexOf(held, number);
            String state;
            if (slot >= 0) {
                state = "done";
                hits++;
                t.set("hits", hits);
                grid.mark(row, address % line, state);
                explain("hit", "Word " + address + " is already in the cache: a hit, with no trip to memory");
            } else {
                state = "frontier";
                misses++;
                t.set("misses", misses);
                grid.mark(row, address % line, state);
                explain("miss", "Word " + address + " is not in the cache: a miss. Memory answers with the whole line, "
                        + "words " + span(number));
                slot = fetch(number, row);
            }
            used[slot] = reads;
            table.set(slot, USED, reads);
            table.mark(slot, WORDS, state);
            return contents.get(address).value();
        }

        /** Bring a line into the slot least recently used. Returns the slot. */
        private int fetch(int number, int row) {
            int slot = 0;
            for (int s = 1; s < used.length; s++) {
                if (used[s] < used[slot]) {
                    slot = s; // an empty slot has never been used, so it goes first
                }
            }
            if (held[slot] != -1) {
                explain("full", "The cache is full: words " + span(held[slot]) + ", the least recently used, "
                        + "make room for " + span(number));
            }
            held[slot] = number;
            table.setText(slot, WORDS, span(number));
            for (int k = 0; k < line; k++) {
                if (touched.add(number * line + k)) {
                    grid.mark(row, k, "visited");
                }
            }
            return slot;
        }
    }

    /** Element i is at start + i, so the address needs no reading. */
    private static int sumArray(Memory memory, int start, int size, TracedPlot chart, Tracer t) {
        int total = 0;
        t.set("sum", total);
        for (int i = 0; i < size; i++) {
            t.set("address", start + i);
            total += memory.read(start + i);
            t.set("sum", total);
            chart.add("array", i + 1, memory.misses);
        }
        return total;
    }

    /** Each node must be read to learn where the next one is. */
    private static int sumList(Memory memory, int head, TracedPlot chart, Tracer t) {
        int total = 0;
        t.set("sum", total);
        int visited = 0;
        int node = head;
        while (node != END) {
            t.set("address", node);
            total += memory.read(node + VALUE);
            t.set("sum", total);
            node = memory.read(node + NEXT);
            visited++;
            chart.add("linked list", visited, memory.misses);
        }
        return total;
    }

    /** The array from address 0, and node k of the list at address nodes[k]. */
    private static TreeMap<Integer, Word> layOut(int[] values, int[] nodes, int nodeWords) {
        TreeMap<Integer, Word> contents = new TreeMap<>();
        for (int k = 0; k < values.length; k++) {
            Word word = new Word(values[k], Integer.toString(values[k]));
            int after = k + 1 < nodes.length ? nodes[k + 1] : END;
            contents.put(k, word);
            contents.put(nodes[k] + VALUE, word);
            contents.put(nodes[k] + NEXT, new Word(after, after == END ? "end" : "→" + after));
            for (int extra = 2; extra < nodeWords; extra++) {
                contents.put(nodes[k] + extra, new Word(0, "other"));
            }
        }
        return contents;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Hit");
        t.legend("frontier", "Miss");
        t.legend("visited", "Came with the line");
        int[] values = input.get("values").asIntArray();
        int[] nodes = input.get("nodes").asIntArray();
        int nodeWords = input.get("node_words").asInt();
        int line = input.get("line").asInt();
        int size = values.length;
        Memory memory = new Memory(layOut(values, nodes, nodeWords), line, input.get("lines").asInt(), t);
        TracedPlot chart = t.plot("misses so far", List.of("array", "linked list"), "elements visited", "misses");
        chart.add("array", 0, 0);
        chart.add("linked list", 0, 0);
        memory.start();
        t.note("Each row of memory is one line: " + line + " words that are fetched together, named by their addresses. "
                + "First the array: " + size + " values side by side from address 0");
        int arraySum = sumArray(memory, 0, size, chart, t);
        int arrayReads = memory.reads;
        int arrayMisses = memory.misses;
        memory.start();
        String unread = nodeWords > 2 ? ", and the walk does not need the rest" : "";
        t.note("Now the linked list, with the cache empty again: the same " + size + " values in nodes of " + nodeWords
                + " words. The first word is the value, the second is the address of the next node" + unread
                + ". The first node is at " + nodes[0]);
        int listSum = sumList(memory, nodes[0], chart, t);
        t.note("Array: sum " + arraySum + ", reads " + arrayReads + ", misses " + arrayMisses + ". Linked list: sum "
                + listSum + ", reads " + memory.reads + ", misses " + memory.misses);
    }
}
