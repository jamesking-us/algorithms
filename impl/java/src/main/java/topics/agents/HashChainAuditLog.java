// Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
// that stored hash together with its content. Changing an old record changes its hash, which breaks the
// link from the next record, so checking the chain from the start finds the first record that cannot be
// trusted. The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class HashChainAuditLog {
    private HashChainAuditLog() {}

    private static final int PREVIOUS = 0; // the columns of the log
    private static final int CONTENT = 1;
    private static final int HASH = 2;
    private static final long GENESIS = 0; // what the first record stores as its previous hash
    private static final int[] COLUMNS = {PREVIOUS, CONTENT, HASH};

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

    /** Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table. */
    public static long fold16(long h) {
        return (h >> 16) ^ (h % 65536);
    }

    /** A 16-bit hash as four hexadecimal digits. */
    public static String hex4(long h) {
        String digits = "0123456789abcdef";
        StringBuilder out = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            out.append(digits.charAt((int) ((h >> shift) % 16)));
        }
        return out.toString();
    }

    /** A record's hash covers the previous record's hash and its own content. */
    public static long recordHash(long previous, String content) {
        return fold16(fnv1a(hex4(previous) + "|" + content));
    }

    public static final class AuditLog {
        private final TracedGrid table; // grows a row per record
        private final List<Long> previous = new ArrayList<>(); // what each row stores, column by column
        private final List<String> content = new ArrayList<>();
        private final List<Long> hash = new ArrayList<>();

        public AuditLog(Tracer t) {
            this.table = t.table("log", List.of(), List.of("previous hash", "record", "hash"));
        }

        public int size() {
            return hash.size();
        }

        public long head() {
            return hash.get(hash.size() - 1);
        }

        public TracedGrid table() {
            return table;
        }

        /** Add a record that points back at the current last record. Return the new head hash. */
        public long append(String text) {
            long before = hash.isEmpty() ? GENESIS : hash.get(hash.size() - 1);
            long h = recordHash(before, text);
            int row = table.addRow(String.valueOf(hash.size() + 1));
            table.setText(row, PREVIOUS, hex4(before));
            table.setText(row, CONTENT, text);
            table.setText(row, HASH, hex4(h));
            previous.add(before);
            content.add(text);
            hash.add(h);
            return h;
        }

        /**
         * Someone with write access changes the content of one record, and then recomputes the hashes of
         * `rehash` records from there on, to cover the change.
         */
        public void tamper(int row, String text, int rehash) {
            content.set(row, text);
            table.setText(row, CONTENT, text);
            table.mark(row, CONTENT, "pivot");
            for (int r = row; r < Math.min(row + rehash, hash.size()); r++) {
                if (r > row) {
                    previous.set(r, hash.get(r - 1));
                    table.setText(r, PREVIOUS, hex4(previous.get(r)));
                    table.mark(r, PREVIOUS, "pivot");
                }
                hash.set(r, recordHash(previous.get(r), content.get(r)));
                table.setText(r, HASH, hex4(hash.get(r)));
                table.mark(r, HASH, "pivot");
            }
        }

        /**
         * Walk the chain from the first record. Return the row of the first record that cannot be trusted,
         * or the number of records if the chain is whole.
         */
        public int verify(Tracer t) {
            long expected = GENESIS; // the hash the next record must point back to
            for (int row = 0; row < hash.size(); row++) {
                table.mark(row, PREVIOUS, "active");
                long pointsAt = previous.get(row);
                if (pointsAt != expected) {
                    t.note("Record " + (row + 1) + " points back at " + hex4(pointsAt) + ", but record " + row
                            + " now hashes to " + hex4(expected) + ": record " + row + " was changed after record "
                            + (row + 1) + " was written");
                    return distrust(row - 1);
                }
                table.mark(row, HASH, "active");
                long computed = recordHash(pointsAt, content.get(row));
                long stored = hash.get(row);
                if (computed != stored) {
                    t.note("Record " + (row + 1) + " hashes to " + hex4(computed) + ", not the " + hex4(stored)
                            + " stored with it: its content was changed");
                    return distrust(row);
                }
                for (int column : COLUMNS) {
                    table.mark(row, column, "done");
                }
                expected = stored;
            }
            return hash.size();
        }

        /** Nothing from the first bad record on can be trusted. */
        private int distrust(int first) {
            for (int row = first; row < hash.size(); row++) {
                for (int column : COLUMNS) {
                    table.mark(row, column, "rejected");
                }
            }
            return first;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Verified");
        t.legend("rejected", "Not trusted");
        t.legend("pivot", "Changed");
        AuditLog log = new AuditLog(t);
        long head = GENESIS;
        for (Json content : input.get("records").asList()) {
            head = log.append(content.asString());
        }
        t.set("head hash, kept elsewhere", hex4(head));
        int records = log.size();
        int changed = records; // the row that was changed, if any
        if (input.has("tamper")) {
            Json change = input.get("tamper");
            changed = change.get("row").asInt();
            log.tamper(changed, change.get("content").asString(), change.get("rehash").asInt());
        }
        int good = log.verify(t);
        if (good < records && good > changed) {
            t.note("The chain breaks at record " + (good + 1) + ", but the change was made in record " + (changed + 1)
                    + ": recomputing the hashes after it moved the break later and did not remove it");
        } else if (good == 0) {
            t.note("The first record was changed, so none of the " + records + " records can be trusted");
        } else if (good < records) {
            t.note("Records 1 to " + good + " are intact; records " + (good + 1) + " to " + records
                    + " cannot be trusted");
        } else if (log.head() != head) {
            t.set("head hash now", hex4(log.head()));
            log.table().mark(records - 1, HASH, "rejected");
            t.note("Every link checks out, but the last hash is " + hex4(log.head()) + ", not the " + hex4(head)
                    + " kept elsewhere: the chain was rewritten from the change to the end");
        } else {
            t.note("All " + records + " records verify, and the last hash matches the copy kept elsewhere");
        }
    }
}
