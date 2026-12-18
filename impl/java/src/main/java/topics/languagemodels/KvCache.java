// The key-value cache: a model writes one token at a time, and every new token attends to all the
// tokens before it through their keys and values. Without a cache each step computes the keys and
// values of the whole prefix again; with it, each step computes one new row and reuses the rest.
// A request that shares only the start of an earlier one keeps the rows up to the first difference.
//
// The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
// the cache is real, the text it writes means nothing.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class KvCache {
    // The columns of both tables; the colour of a row's token cell is the row's state.
    private static final int TOKEN = 0, K1 = 1, K2 = 2, V1 = 3, V2 = 4;
    private static final List<String> COLUMNS = List.of("token", "k1", "k2", "v1", "v2");

    private KvCache() {}

    /** A matrix times a vector. */
    public static int[] times(int[][] matrix, int[] vector) {
        int[] out = new int[matrix.length];
        for (int r = 0; r < matrix.length; r++) {
            for (int c = 0; c < vector.length; c++) {
                out[r] += matrix[r][c] * vector[c];
            }
        }
        return out;
    }

    /**
     * One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
     * the layers below, in which every position has already taken in the tokens before it.
     */
    public static final class Model {
        final List<String> tokens = new ArrayList<>();
        final int[][] embedding; // one vector per token
        final int[][] query;
        final int[][] key;
        final int[][] value;
        final int[][] unembedding; // one vector per token

        public Model(Json spec) {
            for (Json token : spec.get("vocabulary").asList()) {
                tokens.add(token.asString());
            }
            embedding = matrix(spec.get("embedding"));
            query = matrix(spec.get("query"));
            key = matrix(spec.get("key"));
            value = matrix(spec.get("value"));
            unembedding = matrix(spec.get("unembedding"));
        }

        private static int[][] matrix(Json rows) {
            int[][] m = new int[rows.size()][];
            for (int r = 0; r < m.length; r++) {
                m[r] = rows.get(r).asIntArray();
            }
            return m;
        }

        /** The input vector of a position: the one before it plus this token's embedding. */
        public int[] state(int[] before, String token) {
            int[] e = embedding[tokens.indexOf(token)];
            int[] state = e.clone();
            if (before != null) {
                for (int c = 0; c < e.length; c++) {
                    state[c] += before[c];
                }
            }
            return state;
        }

        /** Attend from the last position over every key, mix the values and pick the best-scoring token. */
        public String nextToken(int[] state, List<int[]> keys, List<int[]> values) {
            int[] q = times(query, state);
            int[] scores = new int[keys.size()];
            for (int j = 0; j < scores.length; j++) {
                scores[j] = q[0] * keys.get(j)[0] + q[1] * keys.get(j)[1];
            }
            int largest = scores[0];
            for (int score : scores) {
                largest = Math.max(largest, score);
            }
            double[] weights = new double[scores.length];
            for (int j = 0; j < scores.length; j++) {
                weights[j] = Fmath.exp(scores[j] - largest);
            }
            double total = 0.0;
            for (double w : weights) {
                total += w;
            }
            double[] mixed = {0.0, 0.0};
            for (int j = 0; j < values.size(); j++) {
                mixed[0] += weights[j] / total * values.get(j)[0];
                mixed[1] += weights[j] / total * values.get(j)[1];
            }
            int best = 0;
            double bestScore = 0.0;
            for (int i = 0; i < tokens.size(); i++) {
                double score = unembedding[i][0] * mixed[0] + unembedding[i][1] * mixed[1];
                if (i == 0 || score > bestScore) {
                    best = i;
                    bestScore = score;
                }
            }
            return tokens.get(best);
        }
    }

    /** Counts the key-value rows one way of generating computes: per step on the chart, and in all. */
    public static final class Meter {
        private final String name;
        private final TracedPlot chart;
        private final Tracer t;
        private int steps;
        private int total;

        public Meter(String name, TracedPlot chart, Tracer t) {
            this.name = name;
            this.chart = chart;
            this.t = t;
        }

        public int total() {
            return total;
        }

        public void step(int rows) {
            steps++;
            total += rows;
            chart.add(name, steps, rows);
            t.set("rows computed " + name, total);
        }
    }

    /** Show a freshly computed key and value. */
    private static void write(TracedGrid table, int row, int[] key, int[] value) {
        table.set(row, K1, key[0]);
        table.set(row, K2, key[1]);
        table.set(row, V1, value[0]);
        table.set(row, V2, value[1]);
    }

    /** Write count tokens after the prompt, running the model over the whole text again at every step. The table may be null. */
    public static List<String> generateUncached(Model model, List<String> prompt, int count, TracedGrid table, Meter meter) {
        List<String> text = new ArrayList<>(prompt);
        int marked = 0; // rows already coloured as computed: here every row is computed again at every step
        if (table != null) {
            for (String token : text) {
                int row = table.addRow(Integer.toString(table.rows() + 1));
                table.setText(row, TOKEN, token);
            }
        }
        for (int step = 0; step < count; step++) {
            int[] state = null;
            List<int[]> keys = new ArrayList<>();
            List<int[]> values = new ArrayList<>();
            for (int j = 0; j < text.size(); j++) {
                state = model.state(state, text.get(j));
                keys.add(times(model.key, state));
                values.add(times(model.value, state));
                if (table != null) {
                    write(table, j, keys.get(j), values.get(j));
                    if (j >= marked) {
                        table.mark(j, TOKEN, "frontier");
                        marked = j + 1;
                    }
                }
            }
            meter.step(text.size());
            String token = model.nextToken(state, keys, values);
            text.add(token);
            if (table != null) {
                int row = table.addRow(Integer.toString(table.rows() + 1));
                table.setText(row, TOKEN, token);
            }
        }
        return text;
    }

    /** The keys and values of the text so far, one row per token, kept between steps and between requests. */
    public static final class Cache {
        private final TracedGrid table;
        final List<String> text = new ArrayList<>(); // the tokens the rows belong to
        final List<int[]> states = new ArrayList<>(); // each position's input vector: what the layers below would cache
        final List<int[]> keys = new ArrayList<>();
        final List<int[]> values = new ArrayList<>();
        private final List<Integer> fresh = new ArrayList<>(); // the rows computed in the latest step
        private int filled; // how many rows of the table show a key and a value

        public Cache(TracedGrid table) {
            this.table = table;
        }

        /** The rows computed in the latest step are from now on rows that are reused. */
        public void settle() {
            for (int row : fresh) {
                table.mark(row, TOKEN, "done");
            }
            fresh.clear();
        }

        /**
         * Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
         * later row was computed from a token that is no longer there. Returns the number of rows kept.
         */
        public int keepPrefix(List<String> prompt) {
            int kept = 0;
            while (kept < prompt.size() && kept < text.size() && prompt.get(kept).equals(text.get(kept))) {
                kept++;
            }
            settle();
            for (int row = kept; row < table.rows(); row++) {
                boolean computed = row < filled;
                if (computed || row >= prompt.size()) { // a row with nothing computed that the prompt overwrites needs no mark
                    table.mark(row, TOKEN, "rejected");
                }
                if (computed) {
                    for (int c : new int[] {K1, K2, V1, V2}) {
                        table.clear(row, c);
                    }
                }
            }
            filled = Math.min(filled, kept);
            text.subList(kept, text.size()).clear();
            states.subList(kept, states.size()).clear();
            keys.subList(kept, keys.size()).clear();
            values.subList(kept, values.size()).clear();
            return kept;
        }

        /** Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet. */
        public void show(int row, String token) {
            if (row == table.rows()) {
                table.addRow(Integer.toString(row + 1));
            } else {
                table.mark(row, TOKEN, "idle");
            }
            table.setText(row, TOKEN, token);
        }

        /** Compute the key and value of one more token. Nothing already stored is touched. */
        public void append(Model model, String token) {
            int row = text.size();
            int[] state = model.state(row > 0 ? states.get(row - 1) : null, token);
            text.add(token);
            states.add(state);
            keys.add(times(model.key, state));
            values.add(times(model.value, state));
            write(table, row, keys.get(row), values.get(row));
            filled = row + 1;
            table.mark(row, TOKEN, "frontier");
            fresh.add(row);
        }
    }

    /** Write count tokens after the prompt, computing only the rows the cache does not hold. */
    public static List<String> generateCached(Model model, List<String> prompt, int count, Cache cache, Meter meter) {
        int kept = cache.keepPrefix(prompt);
        List<String> text = new ArrayList<>(prompt);
        for (int row = kept; row < text.size(); row++) {
            cache.show(row, text.get(row));
        }
        for (int step = 0; step < count; step++) {
            cache.settle();
            int computed = 0;
            while (cache.text.size() < text.size()) {
                cache.append(model, text.get(cache.text.size()));
                computed++;
            }
            meter.step(computed);
            String token = model.nextToken(cache.states.get(cache.states.size() - 1), cache.keys, cache.values);
            text.add(token);
            cache.show(text.size() - 1, token);
        }
        return text;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Computed in this step");
        t.legend("done", "Reused from the cache");
        t.legend("rejected", "Thrown away");
        Model model = new Model(input.get("model"));
        TracedPlot chart = t.plot("work per step", List.of("without cache", "with cache"), "step", "rows computed");
        TracedGrid recomputed = input.get("show_uncached").asBoolean() ? t.table("recomputed", List.of(), COLUMNS) : null;
        Cache cache = new Cache(t.table("cache", List.of(), COLUMNS));
        Meter plain = new Meter("without cache", chart, t);
        Meter cached = new Meter("with cache", chart, t);
        List<Json> requests = input.get("requests").asList();
        for (int r = 0; r < requests.size(); r++) {
            List<String> prompt = new ArrayList<>();
            for (String word : requests.get(r).get("prompt").asString().trim().split("\\s+")) {
                if (!word.isEmpty()) {
                    prompt.add(word);
                }
            }
            int count = requests.get(r).get("generate").asInt();
            if (requests.size() > 1) {
                t.set("request", r + 1);
            }
            // Only the first request's uncached run is drawn; later ones are run just to count their work.
            int plainBefore = plain.total();
            int cachedBefore = cached.total();
            List<String> expected = generateUncached(model, prompt, count, r == 0 ? recomputed : null, plain);
            List<String> text = generateCached(model, prompt, count, cache, cached);
            String same = text.equals(expected) ? "the same text" : "a different text";
            t.note("Request " + (r + 1) + ": \"" + String.join(" ", text.subList(prompt.size(), text.size())) + "\" after \""
                    + String.join(" ", prompt) + "\". With the cache: " + same + ", " + (cached.total() - cachedBefore)
                    + " rows computed instead of " + (plain.total() - plainBefore));
        }
    }
}
