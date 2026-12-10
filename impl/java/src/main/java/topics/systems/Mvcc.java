// Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
// a new version, stamped with the commit time from which it is valid; the version it replaces is
// stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
// picking for each key the version whose lifetime contains that moment, so readers never wait for
// writers. Of two concurrent transactions that write the same key, the first to commit wins and the
// other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Mvcc {
    private Mvcc() {}

    private static final int KEY = 0, VALUE = 1, BEGIN = 2, END = 3; // the columns of the versions table; an empty end means "still current"
    private static final int SNAPSHOT = 0, COMMIT = 1, WRITES = 2; // the columns of the transactions table; WRITES + k - 1 holds key k
    public static final int WAITING = 0, ACTIVE = 1, COMMITTED = 2, ABORTED = 3; // what a transaction is doing

    private static String join(List<Integer> numbers) {
        List<String> parts = new ArrayList<>();
        for (int number : numbers) {
            parts.add(String.valueOf(number));
        }
        return String.join(", ", parts);
    }

    public static final class Database {
        private final Tracer t;
        private final int keys; // keys are numbered from 1
        private final TracedGrid versions;
        private final TracedGrid txns;
        private final boolean[] used;
        private final int[] status;
        private final int[] snapshot;
        private final boolean[][] writes; // which keys each has written
        private int clock = 0; // the time of the last commit

        public Database(Tracer t, int[] initial, int slots, int transactions) {
            this.t = t;
            this.keys = initial.length;
            List<String> slotLabels = new ArrayList<>();
            for (int s = 1; s <= slots; s++) {
                slotLabels.add("slot " + s);
            }
            versions = t.table("versions", slotLabels, List.of("key", "value", "begin", "end"));
            List<String> txnLabels = new ArrayList<>();
            for (int n = 1; n <= transactions; n++) {
                txnLabels.add("T" + n);
            }
            List<String> columns = new ArrayList<>(List.of("snapshot", "commit"));
            for (int k = 1; k <= keys; k++) {
                columns.add("key " + k);
            }
            txns = t.table("transactions", txnLabels, columns);
            used = new boolean[slots];
            status = new int[transactions];
            snapshot = new int[transactions];
            writes = new boolean[transactions][keys];
            t.set("clock", clock);
            for (int k = 0; k < keys; k++) { // the initial data was committed at time 0
                addVersion(k + 1, initial[k], 0);
            }
        }

        public int status(int txn) {
            return status[txn];
        }

        /** Put a new version in the first free slot. It has no end: it is current. */
        private void addVersion(int key, int value, int begin) {
            int slot = 0;
            while (used[slot]) {
                slot++;
            }
            used[slot] = true;
            versions.set(slot, KEY, key);
            versions.set(slot, VALUE, value);
            versions.set(slot, BEGIN, begin);
        }

        /** The snapshot is the time of the last commit: the transaction sees everything committed by then. */
        public void begin(int txn) {
            status[txn] = ACTIVE;
            snapshot[txn] = clock;
            txns.set(txn, SNAPSHOT, clock);
            txns.mark(txn, SNAPSHOT, "frontier");
        }

        /** The value of key as of the transaction's snapshot, or of its own write if it has made one. */
        public int read(int txn, int key) {
            String name = "T" + (txn + 1);
            if (writes[txn][key - 1]) {
                int own = txns.get(txn, WRITES + key - 1);
                t.note(name + " reads key " + key + " = " + own + ": its own write, which no one else can see yet");
                return own;
            }
            int snap = snapshot[txn];
            for (int slot = 0; slot < used.length; slot++) {
                if (!used[slot] || versions.get(slot, KEY) != key) {
                    continue;
                }
                int begin = versions.get(slot, BEGIN);
                int end = versions.get(slot, END); // 0 if empty: no end yet
                if (begin <= snap && (end == 0 || snap < end)) {
                    int value = versions.get(slot, VALUE);
                    versions.mark(slot, VALUE, "target");
                    String lifetime = end > 0 ? "[" + begin + ", " + end + ")" : "from " + begin + " on";
                    t.note(name + " reads key " + key + " = " + value + ": the version in slot " + (slot + 1) + ", valid "
                            + lifetime + ", contains its snapshot time " + snap);
                    versions.mark(slot, VALUE, "idle");
                    return value;
                }
            }
            throw new IllegalStateException("every key has a version visible to every snapshot");
        }

        /** Keep the write with the transaction until it commits; no one else can see it. */
        public void write(int txn, int key, int value) {
            writes[txn][key - 1] = true;
            txns.set(txn, WRITES + key - 1, value);
        }

        /** The slot of the key's newest committed version, the one with no end. */
        private int current(int key) {
            for (int slot = 0; slot < used.length; slot++) {
                if (!used[slot] || versions.get(slot, KEY) != key) {
                    continue;
                }
                if (versions.get(slot, END) == 0) {
                    return slot;
                }
            }
            throw new IllegalStateException("every key has a current version");
        }

        /**
         * First committer wins: if another transaction has committed a newer version of a key this one
         * wrote since its snapshot, abort. Otherwise end each old version and add the new one, all stamped
         * with a new commit time. Return whether it committed.
         */
        public boolean commit(int txn) {
            String name = "T" + (txn + 1);
            int snap = snapshot[txn];
            for (int k = 0; k < keys; k++) {
                if (!writes[txn][k]) {
                    continue;
                }
                int newest = current(k + 1);
                int begin = versions.get(newest, BEGIN);
                if (begin > snap) {
                    t.note("Key " + (k + 1) + " has a version committed at " + begin + ", after " + name + "'s snapshot at "
                            + snap + ": a concurrent transaction wrote it first, so " + name + " aborts");
                    finish(txn, ABORTED);
                    return false;
                }
            }
            boolean wrote = false;
            for (int k = 0; k < keys; k++) {
                wrote = wrote || writes[txn][k];
            }
            if (wrote) {
                clock++;
                t.set("clock", clock);
                txns.set(txn, COMMIT, clock);
                t.note(name + " commits at time " + clock + ": each key it wrote gets a new version from " + clock
                        + " on, and the version it replaces ends at " + clock);
                for (int k = 0; k < keys; k++) {
                    if (writes[txn][k]) {
                        int value = txns.get(txn, WRITES + k);
                        int old = current(k + 1);
                        versions.set(old, END, clock);
                        addVersion(k + 1, value, clock);
                    }
                }
            }
            finish(txn, COMMITTED);
            return true;
        }

        private void finish(int txn, int outcome) {
            status[txn] = outcome;
            for (int k = 0; k < keys; k++) {
                if (writes[txn][k]) {
                    txns.clear(txn, WRITES + k);
                }
            }
            txns.mark(txn, SNAPSHOT, outcome == COMMITTED ? "done" : "rejected");
        }

        /**
         * Free every old version that no running transaction can see. Later transactions see only current
         * versions, so an ended version is garbage unless a running snapshot falls in its lifetime. Return
         * the slots freed, numbered from 1.
         */
        public List<Integer> vacuum() {
            List<Integer> running = new ArrayList<>();
            for (int n = 0; n < status.length; n++) {
                if (status[n] == ACTIVE) {
                    running.add(n);
                }
            }
            List<Integer> freed = new ArrayList<>();
            for (int slot = 0; slot < used.length; slot++) {
                if (!used[slot]) {
                    continue;
                }
                int end = versions.get(slot, END);
                if (end == 0) {
                    continue; // current
                }
                int begin = versions.get(slot, BEGIN);
                boolean visible = false;
                for (int n : running) {
                    if (begin <= snapshot[n] && snapshot[n] < end) {
                        visible = true;
                    }
                }
                if (visible) {
                    continue; // someone may still read it
                }
                for (int column : new int[] {KEY, VALUE, BEGIN, END}) {
                    versions.clear(slot, column);
                }
                used[slot] = false;
                freed.add(slot + 1);
            }
            List<Integer> snapshots = new ArrayList<>();
            for (int n : running) {
                snapshots.add(snapshot[n]);
            }
            String plural = running.size() > 1 ? "s" : "";
            String seen = running.isEmpty() ? "no transaction running" : "snapshot" + plural + " " + join(snapshots) + " in use";
            if (freed.size() == 1) {
                t.note("Vacuum, with " + seen + ": slot " + freed.get(0) + " held a version no one can see, and is free again");
            } else if (!freed.isEmpty()) {
                t.note("Vacuum, with " + seen + ": slots " + join(freed) + " held versions no one can see, and are free again");
            } else {
                t.note("Vacuum, with " + seen + ": every old version may still be read, so nothing is freed");
            }
            return freed;
        }
    }

    /**
     * Run the schedule and return the database. A step is ["begin", T], ["read", T, key], ["write", T, key,
     * value], ["commit", T] or ["vacuum"]; transactions and keys are numbered from 1. The value of every
     * read is added to reads, in order.
     */
    public static Database mvcc(Tracer t, int[] initial, int slots, int transactions, List<Json> schedule,
            List<Integer> reads) {
        Database db = new Database(t, initial, slots, transactions);
        for (Json step : schedule) {
            String kind = step.get(0).asString();
            if (kind.equals("vacuum")) {
                db.vacuum();
                continue;
            }
            int txn = step.get(1).asInt() - 1;
            switch (kind) {
                case "begin" -> db.begin(txn);
                case "read" -> reads.add(db.read(txn, step.get(2).asInt()));
                case "write" -> db.write(txn, step.get(2).asInt(), step.get(3).asInt());
                default -> db.commit(txn);
            }
        }
        return db;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Running");
        t.legend("done", "Committed");
        t.legend("rejected", "Aborted");
        t.legend("target", "Read");
        mvcc(t, input.get("initial").asIntArray(), input.get("slots").asInt(), input.get("transactions").asInt(),
                input.get("schedule").asList(), new ArrayList<>());
    }
}
