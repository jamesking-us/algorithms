// MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
// copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
// copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
// wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
// bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
// any moment a line has either one writer or any number of readers.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedSymbolQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

public final class MesiCoherence {
    private MesiCoherence() {}

    private static final int READ = 0, READ_EXCLUSIVE = 1, INVALIDATE = 2, WRITE_BACK = 3; // bus messages, as counted
    private static final List<String> MESSAGES = List.of("read", "read-excl", "invalidate", "write-back");

    private static String markOf(char state) {
        switch (state) {
            case 'M':
                return "path";
            case 'E':
                return "done";
            case 'S':
                return "tree";
            default:
                return "rejected";
        }
    }

    private static String lineName(int line) {
        return String.valueOf((char) ('A' + line));
    }

    private static String wordsOf(int[] data) {
        StringBuilder text = new StringBuilder();
        for (int k = 0; k < data.length; k++) {
            if (k > 0) {
                text.append(',');
            }
            text.append(data[k]);
        }
        return text.toString();
    }

    /** One line of a core's cache: which memory line it holds, in what state, and the words. */
    private static final class Line {
        int number = -1; // the memory line held, -1 if none
        char state = 'I';
        int[] data;

        Line(int words) {
            data = new int[words];
        }
    }

    /** The memory, the cores' caches and the bus that joins them. */
    private static final class Bus {
        private final Tracer t;
        private final int slots;
        private final int[][] memory;
        private final Line[][] caches;
        private final TracedGrid table;
        private final TracedGrid messages;
        private final int[] count = {0, 0, 0, 0};
        private final Set<String> explained = new HashSet<>();

        Bus(int cores, int slots, int lines, int words, Tracer t) {
            this.t = t;
            this.slots = slots;
            memory = new int[lines][words];
            caches = new Line[cores][slots];
            for (Line[] cache : caches) {
                for (int s = 0; s < slots; s++) {
                    cache[s] = new Line(words);
                }
            }
            List<String> rows = new ArrayList<>();
            for (int c = 0; c < cores; c++) {
                rows.add("core " + c);
            }
            rows.add("memory");
            List<String> columns = new ArrayList<>();
            for (int line = 0; line < lines; line++) {
                columns.add(lineName(line));
            }
            table = t.table("caches", rows, columns);
            messages = t.table("bus messages", MESSAGES, List.of("sent"));
            for (int message = 0; message < MESSAGES.size(); message++) {
                messages.set(message, 0, 0);
            }
            for (int line = 0; line < lines; line++) {
                showMemory(line);
            }
        }

        private Line slot(int core, int line) {
            return caches[core][line % slots];
        }

        /** A note the first time each situation arises. */
        private void explain(String key, String text) {
            if (explained.add(key)) {
                t.note(text);
            }
        }

        private void send(int message) {
            count[message]++;
            messages.set(message, 0, count[message]);
        }

        private void showMemory(int line) {
            table.setText(caches.length, line, wordsOf(memory[line]));
        }

        /** Draw a core's copy of a line: its state, and its words if they can be used. */
        private void show(int core, Line entry) {
            String text = entry.state == 'I' ? "I" : entry.state + " " + wordsOf(entry.data);
            table.setText(core, entry.number, text);
            table.mark(core, entry.number, markOf(entry.state));
        }

        private void setState(int core, Line entry, char state) {
            entry.state = state;
            show(core, entry);
        }

        /** A modified copy goes back to memory, which is up to date again. */
        private void writeBack(Line entry) {
            send(WRITE_BACK);
            memory[entry.number] = entry.data.clone();
            showMemory(entry.number);
        }

        /** The slot of a core's cache where a line goes, emptied if it holds another line. */
        private Line makeRoom(int core, int line) {
            Line entry = slot(core, line);
            if (entry.number != line && entry.number >= 0) {
                String name = lineName(entry.number);
                if (entry.state == 'M') {
                    explain("evict", "Core " + core + " needs the slot that holds line " + name
                            + ", which it has modified: it writes " + name + " back to memory before dropping it");
                    writeBack(entry);
                }
                table.clear(core, entry.number);
                table.mark(core, entry.number, "idle");
                entry.number = -1;
                entry.state = 'I';
            }
            return entry;
        }

        /**
         * Every other cache sees the message about a line: a modified copy is written back; for a read the copies
         * become shared, for a read-exclusive or an invalidate they become invalid. Returns whether any other
         * cache held a copy.
         */
        private boolean snoop(int core, int line, boolean exclusive) {
            String name = lineName(line);
            boolean shared = false;
            for (int other = 0; other < caches.length; other++) {
                Line entry = slot(other, line);
                if (other == core || entry.number != line || entry.state == 'I') {
                    continue;
                }
                shared = true;
                if (entry.state == 'M') {
                    explain("flush", "Core " + other + " holds " + name
                            + " modified, so memory is stale: it writes the line back as it answers core " + core);
                    writeBack(entry);
                }
                if (exclusive) {
                    setState(other, entry, 'I');
                } else if (entry.state != 'S') {
                    setState(other, entry, 'S');
                }
            }
            return shared;
        }

        void read(int core, int address, int words) {
            int line = address / words;
            String name = lineName(line);
            Line entry = slot(core, line);
            if (entry.number == line && entry.state != 'I') {
                t.set("bus", "nothing: core " + core + " has " + name + " (" + entry.state + ")");
                return;
            }
            entry = makeRoom(core, line);
            t.set("bus", "core " + core + ": read " + name);
            send(READ);
            boolean shared = snoop(core, line, false);
            entry.number = line;
            entry.data = memory[line].clone();
            setState(core, entry, shared ? 'S' : 'E');
            if (!shared) {
                explain("exclusive", "No other cache has " + name + ": core " + core
                        + " gets it Exclusive, and may later write it without asking anyone");
            } else {
                explain("shared", "Another cache has " + name
                        + " too: both copies are Shared, and either core must ask before writing");
            }
        }

        void write(int core, int address, int words, int value) {
            int line = address / words;
            int word = address % words;
            String name = lineName(line);
            Line entry = slot(core, line);
            if (entry.number == line && (entry.state == 'M' || entry.state == 'E')) {
                if (entry.state == 'E') {
                    explain("silent", "Core " + core + " holds " + name
                            + " Exclusive: it writes without a bus message, and the line becomes Modified");
                }
                t.set("bus", "nothing: core " + core + " owns " + name);
            } else if (entry.number == line && entry.state == 'S') {
                t.set("bus", "core " + core + ": invalidate " + name);
                send(INVALIDATE);
                snoop(core, line, true);
                explain("invalidate", "Core " + core + " has " + name
                        + " Shared: before writing it tells the other caches to drop their copies");
            } else {
                entry = makeRoom(core, line);
                t.set("bus", "core " + core + ": read-exclusive " + name);
                send(READ_EXCLUSIVE);
                snoop(core, line, true);
                entry.number = line;
                entry.data = memory[line].clone();
                explain("rfo", "Core " + core + " does not have " + name
                        + ": it reads it for ownership, which invalidates every other copy in the same message");
            }
            entry.data[word] = value;
            setState(core, entry, 'M');
        }
    }

    /** An operation as it is shown in the program queue, such as "c1 write A0=5". */
    private static String describe(Json op, int words) {
        int address = op.get(2).asInt();
        String where = lineName(address / words) + (address % words);
        if (op.get(1).asString().equals("read")) {
            return "c" + op.get(0).asInt() + " read " + where;
        }
        return "c" + op.get(0).asInt() + " write " + where + "=" + op.get(3).asInt();
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Modified");
        t.legend("done", "Exclusive");
        t.legend("tree", "Shared");
        t.legend("rejected", "Invalid");
        int words = input.get("words").asInt();
        Bus bus = new Bus(input.get("cores").asInt(), input.get("slots").asInt(), input.get("lines").asInt(), words, t);
        TracedSymbolQueue program = t.symbolQueue("program");
        List<Json> ops = input.get("ops").asList();
        for (Json op : ops) {
            program.push(describe(op, words));
        }
        for (Json op : ops) {
            program.pop();
            if (op.get(1).asString().equals("read")) {
                bus.read(op.get(0).asInt(), op.get(2).asInt(), words);
            } else {
                bus.write(op.get(0).asInt(), op.get(2).asInt(), words, op.get(3).asInt());
            }
        }
        t.set("bus", null);
        int total = bus.count[0] + bus.count[1] + bus.count[2] + bus.count[3];
        t.note("Bus messages: " + total + " for " + ops.size() + " operations, " + bus.count[WRITE_BACK]
                + " of them write-backs to memory");
    }
}
