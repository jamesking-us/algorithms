// Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
// 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
// since the record was last used), importance and relevance, recalls the k best, and marks them as used
// now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
// query's keywords a record has: a stand-in for the similarity of two embeddings.
package topics.agents;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class AgentMemory {
    private AgentMemory() {}

    private static final int LAST_USED = 0, RECENCY = 1, IMPORTANCE = 2, RELEVANCE = 3, TOTAL = 4; // the columns of the table

    /** 100 for a record used just now, falling by a factor of e every `decay` time units. */
    public static int recency(int age, int decay) {
        return (int) (100.0 * Fmath.exp(-(double) age / decay) + 0.5);
    }

    /** A stand-in for embedding similarity: the percentage of the query's keywords the record has. */
    public static int keywordOverlap(List<String> query, List<String> keywords) {
        if (query.isEmpty()) {
            return 0;
        }
        int shared = 0;
        for (String word : query) {
            if (keywords.contains(word)) {
                shared++;
            }
        }
        return 100 * shared / query.size();
    }

    public static final class MemoryStore {
        private final TracedGrid table;
        private final Tracer t;
        private final int[] weights; // of recency, importance and relevance
        private final int decay;
        private final int capacity;
        final List<String> texts = new ArrayList<>();
        private final List<Integer> lastUsed = new ArrayList<>();
        private final List<Integer> importance = new ArrayList<>();
        private final List<List<String>> keywords = new ArrayList<>();
        private final List<Boolean> live = new ArrayList<>(); // false once a record has been evicted
        private int count; // live records
        private List<Integer> recalled = new ArrayList<>(); // the records the last query recalled

        public MemoryStore(TracedGrid table, Tracer t, int[] weights, int decay, int capacity) {
            this.table = table;
            this.t = t;
            this.weights = weights;
            this.decay = decay;
            this.capacity = capacity;
        }

        /** Fill in the three components of a record's score for this moment and query; return the total. */
        private int score(int record, int now, List<String> query) {
            int recent = recency(now - lastUsed.get(record), decay);
            int relevant = keywordOverlap(query, keywords.get(record));
            int total = weights[0] * recent + weights[1] * 10 * importance.get(record) + weights[2] * relevant;
            table.set(record, RECENCY, recent);
            table.set(record, RELEVANCE, relevant);
            table.set(record, TOTAL, total);
            return total;
        }

        /**
         * Add a record, first evicting the lowest-scoring one if the store is full. Return the number of
         * the evicted record, or -1.
         */
        public int store(int now, String text, int importance, List<String> keywords) {
            clearMarks();
            int evicted = -1;
            if (count == capacity) {
                int lowest = 0;
                for (int record = 0; record < texts.size(); record++) {
                    if (!live.get(record)) {
                        continue;
                    }
                    int total = score(record, now, List.of()); // nothing is being asked: relevance counts for nothing
                    if (evicted < 0 || total < lowest) {
                        evicted = record;
                        lowest = total;
                    }
                }
                live.set(evicted, false);
                count--;
                for (int column = 0; column <= TOTAL; column++) {
                    table.mark(evicted, column, "rejected");
                }
                t.note("The store is full: \"" + texts.get(evicted) + "\" has the lowest score (" + lowest
                        + ") and is evicted");
            }
            int row = table.addRow(text);
            texts.add(text);
            lastUsed.add(now);
            this.importance.add(importance);
            this.keywords.add(keywords);
            live.add(true);
            count++;
            table.set(row, LAST_USED, now);
            table.set(row, IMPORTANCE, 10 * importance);
            return evicted;
        }

        /**
         * Score every record, return the k best (highest total first, the older record on a tie), and
         * mark them as used now.
         */
        public List<Integer> recall(int now, List<String> query, int k) {
            clearMarks();
            int[] totals = new int[texts.size()];
            for (int record = 0; record < texts.size(); record++) {
                if (live.get(record)) {
                    totals[record] = score(record, now, query);
                }
            }
            List<Integer> chosen = new ArrayList<>();
            while (chosen.size() < k && chosen.size() < count) {
                int best = -1;
                for (int record = 0; record < texts.size(); record++) {
                    if (live.get(record) && !chosen.contains(record) && (best < 0 || totals[record] > totals[best])) {
                        best = record;
                    }
                }
                chosen.add(best);
                table.mark(best, TOTAL, "done");
            }
            for (int record : chosen) { // recalling a memory refreshes it
                lastUsed.set(record, now);
                table.set(record, LAST_USED, now);
            }
            recalled = chosen;
            return chosen;
        }

        private void clearMarks() {
            for (int record : recalled) {
                if (live.get(record)) {
                    table.mark(record, TOTAL, "idle");
                }
            }
            recalled = new ArrayList<>();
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
        t.legend("done", "Recalled");
        t.legend("rejected", "Evicted");
        TracedGrid table =
                t.table("memory", List.of(), List.of("last used", "recency", "importance", "relevance", "total"));
        int[] weights = input.get("weights").asIntArray();
        MemoryStore store = new MemoryStore(table, t, weights, input.get("decay").asInt(), input.get("capacity").asInt());
        int k = input.get("k").asInt();
        t.set("weights", "recency x" + weights[0] + ", importance x" + weights[1] + ", relevance x" + weights[2]);
        for (Json event : input.get("events").asList()) {
            int now = event.get("time").asInt();
            List<String> keywords = strings(event.get("keywords"));
            t.set("time", now);
            if (event.get("kind").asString().equals("store")) {
                store.store(now, event.get("text").asString(), event.get("importance").asInt(), keywords);
                continue;
            }
            t.set("query", String.join(" ", keywords));
            List<Integer> recalled = store.recall(now, keywords, k);
            List<String> names = new ArrayList<>();
            for (int record : recalled) {
                names.add("\"" + store.texts.get(record) + "\"");
            }
            t.note("Query \"" + event.get("text").asString() + "\" at time " + now + " recalls: "
                    + (recalled.isEmpty() ? "nothing" : String.join(", ", names)));
        }
    }
}
