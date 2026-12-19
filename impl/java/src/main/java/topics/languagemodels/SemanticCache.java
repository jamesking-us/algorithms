// Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
// it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
// embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
// embedding is a plain count of the question's words, and the model is a lookup table: each scripted
// request carries the answer a call would return at that moment. The cache logic is the real mechanism.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SemanticCache {
    private SemanticCache() {}

    private static final int NEVER = -1; // an entry with no time to live does not expire

    /** How many calls reached the model, how many were saved, and how many of those served a wrong answer. */
    public record Served(int calls, int saved, int wrong) {}

    /** The words of a text, separated by spaces. */
    public static List<String> splitWords(String text) {
        List<String> words = new ArrayList<>();
        StringBuilder word = new StringBuilder();
        for (int i = 0; i < text.length(); i++) {
            char ch = text.charAt(i);
            if (ch == ' ') {
                if (word.length() > 0) {
                    words.add(word.toString());
                }
                word.setLength(0);
            } else {
                word.append(ch);
            }
        }
        if (word.length() > 0) {
            words.add(word.toString());
        }
        return words;
    }

    /**
     * A bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in
     * the question. A stand-in for a model's embedding, which would also place different words with the
     * same meaning close together.
     */
    public static List<Integer> embed(String question, List<String> vocabulary) {
        List<Integer> vector = new ArrayList<>();
        for (int k = 0; k < vocabulary.size(); k++) {
            vector.add(0);
        }
        for (String word : splitWords(question)) {
            if (!vocabulary.contains(word)) {
                vocabulary.add(word);
                vector.add(0);
            }
            int at = vocabulary.indexOf(word);
            vector.set(at, vector.get(at) + 1);
        }
        return vector;
    }

    /** The dot product. A vector made when fewer words were known is shorter: its missing entries are 0. */
    public static long dot(List<Integer> a, List<Integer> b) {
        long total = 0;
        for (int k = 0; k < Math.min(a.size(), b.size()); k++) {
            total += (long) a.get(k) * b.get(k);
        }
        return total;
    }

    /**
     * The cosine of the angle between two count vectors as a whole percentage, rounded down: the
     * largest p with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding
     * differences.
     */
    public static int similarity(List<Integer> a, List<Integer> b) {
        long product = dot(a, b);
        long lengths = dot(a, a) * dot(b, b);
        if (lengths == 0) {
            return 0;
        }
        int percent = 0;
        while (percent < 100 && (percent + 1) * (percent + 1) * lengths <= 10000 * product * product) {
            percent++;
        }
        return percent;
    }

    /**
     * Is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines
     * by cross-multiplying, so that nothing is rounded. The question's own length is on both sides.
     * Both vectors share a word with the question, so neither is empty.
     */
    public static boolean closer(List<Integer> question, List<Integer> a, List<Integer> b) {
        long dotA = dot(question, a);
        long dotB = dot(question, b);
        return dotA * dotA * dot(b, b) > dotB * dotB * dot(a, a);
    }

    /**
     * Stored questions with their vectors and answers. Entry k was stored by request k + 1 and has
     * column k of the table.
     */
    public static final class Cache {
        private final int threshold;
        private final int ttl;
        private final TracedGrid table;
        final List<Integer> columns = new ArrayList<>(); // the table column of each entry
        final List<List<Integer>> vectors = new ArrayList<>();
        final List<String> answers = new ArrayList<>();
        private final List<Integer> expires = new ArrayList<>();

        public Cache(int threshold, int ttl, TracedGrid table) {
            this.threshold = threshold;
            this.ttl = ttl;
            this.table = table;
        }

        /**
         * Compare the question with every live entry. Return the entry that is most similar, if its
         * similarity reaches the threshold, else -1. Of two equally similar the older wins.
         */
        public int lookup(int row, List<Integer> vector, int now) {
            int best = -1;
            for (int k = 0; k < vectors.size(); k++) {
                if (expires.get(k) != NEVER && expires.get(k) <= now) {
                    table.setText(row, columns.get(k), "old");
                    table.mark(row, columns.get(k), "frontier");
                    continue;
                }
                table.set(row, columns.get(k), similarity(vector, vectors.get(k)));
                if (dot(vector, vectors.get(k)) == 0) {
                    continue; // no word in common: never a match, whatever the threshold
                }
                if (best < 0 || closer(vector, vectors.get(k), vectors.get(best))) {
                    best = k;
                }
            }
            if (best >= 0 && similarity(vector, vectors.get(best)) >= threshold) {
                return best;
            }
            return -1;
        }

        public void store(int column, List<Integer> vector, String answer, int now) {
            columns.add(column);
            vectors.add(vector);
            answers.add(answer);
            expires.add(ttl > 0 ? now + ttl : NEVER);
        }
    }

    /** Answer every request, from the cache where it allows. */
    private static Served serve(Json requests, int threshold, int ttl, TracedGrid table, Tracer t) {
        Cache cache = new Cache(threshold, ttl, table);
        List<String> vocabulary = new ArrayList<>();
        int served = requests.size(); // the column that says where each answer came from
        int calls = 0;
        int saved = 0;
        int wrong = 0;
        for (int i = 0; i < served; i++) {
            String question = requests.get(i).get("question").asString();
            String fresh = requests.get(i).get("answer").asString(); // what the model stand-in says if it is called now
            int now = requests.get(i).get("at").asInt();
            t.set("minute", now);
            List<Integer> vector = embed(question, vocabulary);
            int hit = cache.lookup(i, vector, now);
            if (hit < 0) {
                calls++;
                cache.store(i, vector, fresh, now);
                table.setText(i, served, "call");
                table.mark(i, served, "active");
                t.set("model calls", calls);
                continue;
            }
            saved++;
            int column = cache.columns.get(hit);
            table.setText(i, served, "#" + (column + 1));
            t.set("calls saved", saved);
            if (cache.answers.get(hit).equals(fresh)) {
                table.mark(i, column, "done");
                table.mark(i, served, "done");
                if (saved == 1) {
                    t.note("\"" + question + "\" is " + similarity(vector, cache.vectors.get(hit))
                            + "% similar to stored question " + (column + 1) + ", at or above the threshold of " + threshold
                            + "%: its answer is served and the model is not called");
                }
            } else {
                wrong++;
                table.mark(i, column, "target");
                table.mark(i, served, "target");
                t.set("wrong answers served", wrong);
                t.note("\"" + question + "\" is served the answer stored for question " + (column + 1) + ", \""
                        + cache.answers.get(hit) + "\". A call would have said \"" + fresh + "\"");
            }
        }
        return new Served(calls, saved, wrong);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Model called, answer stored");
        t.legend("done", "Served from the cache");
        t.legend("target", "Wrong answer served from the cache");
        t.legend("frontier", "Expired entry");
        Json requests = input.get("requests");
        int threshold = input.get("threshold").asInt();
        int ttl = input.get("ttl").asInt();
        int count = requests.size();
        List<String> rows = new ArrayList<>();
        List<String> cols = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            rows.add((i + 1) + " " + requests.get(i).get("question").asString());
            cols.add(Integer.toString(i + 1));
        }
        cols.add("answer from");
        TracedGrid table = t.table("similarity", rows, cols);
        t.note("Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, "
                + "if that request reached the model and its answer was stored");
        t.set("threshold (%)", threshold);
        if (ttl > 0) {
            t.set("time to live (minutes)", ttl);
        }
        t.set("model calls", 0);
        t.set("calls saved", 0);
        t.set("wrong answers served", 0);
        Served s = serve(requests, threshold, ttl, table, t);
        if (s.saved() == 0) {
            t.note("Nothing reaches " + threshold + "%: all " + s.calls() + " requests go to the model and the cache "
                    + "saves nothing");
        } else {
            t.note(s.calls() + " of " + count + " requests reached the model and " + s.saved()
                    + " were answered from the cache, " + s.wrong() + " of them wrongly");
        }
    }
}
