// Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class NaiveBayes {
    private NaiveBayes() {}

    /**
     * Where the counts live. Row 0 of the table counts the examples of each class; feature f's value v
     * has the row {@code firstRow[f] + v}, counting the examples of each class that had it.
     *
     * @param firstRow the row of each feature's first value
     * @param choices how many different values each feature can take
     * @param smoothing added to every count, so that nothing unseen is impossible
     */
    public record Layout(List<Integer> firstRow, List<Integer> choices, int smoothing) {}

    /** Training is only counting: add one example to the table. */
    public static void learn(TracedGrid counts, Layout layout, List<Integer> example, int label) {
        counts.set(0, label, counts.value(0, label) + 1);
        for (int f = 0; f < example.size(); f++) {
            int row = layout.firstRow().get(f) + example.get(f);
            counts.set(row, label, counts.value(row, label) + 1);
        }
    }

    /**
     * log P(class) plus log P(value | class) for each of the query's values. Null if one of them is zero.
     *
     * <p>Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
     */
    public static Double logScore(TracedGrid counts, Tracer t, Layout layout, List<Integer> query, int c, String name) {
        int examples = 0;
        for (int k = 0; k < counts.cols(); k++) {
            examples += counts.value(0, k);
        }
        int inClass = counts.get(0, c);
        if (inClass == 0) {
            return null;
        }
        double score = Fmath.log((double) inClass / examples); // the prior: how common the class is
        t.set(name, score);
        for (int f = 0; f < query.size(); f++) {
            int seen = counts.get(layout.firstRow().get(f) + query.get(f), c);
            if (seen + layout.smoothing() == 0) {
                return null;
            }
            double likelihood = (double) (seen + layout.smoothing()) / (inClass + layout.smoothing() * layout.choices().get(f));
            t.set("likelihood", likelihood);
            score += Fmath.log(likelihood);
            t.set(name, score);
        }
        return score;
    }

    /** Turn log scores into probabilities that add up to 1. All zero if every class was ruled out. */
    public static List<Double> probabilities(List<Double> scores) {
        Double top = null;
        for (Double score : scores) {
            if (score != null && (top == null || score > top)) {
                top = score;
            }
        }
        // Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
        List<Double> weights = new ArrayList<>();
        double total = 0.0;
        for (Double score : scores) {
            double weight = score == null || top == null ? 0.0 : Fmath.exp(score - top);
            weights.add(weight);
            total += weight;
        }
        List<Double> shares = new ArrayList<>();
        for (double weight : weights) {
            shares.add(total > 0.0 ? weight / total : 0.0);
        }
        return shares;
    }

    /** The class with the highest score, the earlier of two equal ones, or -1 if every class is ruled out. */
    public static int classify(TracedGrid counts, Tracer t, Layout layout, List<Integer> query, List<String> classes) {
        List<Double> scores = new ArrayList<>();
        int best = -1;
        for (int c = 0; c < classes.size(); c++) {
            Double score = logScore(counts, t, layout, query, c, "log score for " + classes.get(c));
            if (score == null) {
                t.set("log score for " + classes.get(c), "ruled out by a zero");
            } else if (best < 0 || score > scores.get(best)) {
                best = c;
            }
            scores.add(score);
        }
        List<Double> shares = probabilities(scores);
        for (int c = 0; c < classes.size(); c++) {
            t.set("P(" + classes.get(c) + ")", shares.get(c));
        }
        return best;
    }

    private static List<String> strings(Json list) {
        List<String> words = new ArrayList<>();
        for (Json word : list.asList()) {
            words.add(word.asString());
        }
        return words;
    }

    /** The position of each word among the values its feature can take. */
    private static List<Integer> encode(List<List<String>> values, List<String> words) {
        List<Integer> codes = new ArrayList<>();
        for (int f = 0; f < values.size(); f++) {
            codes.add(values.get(f).indexOf(words.get(f)));
        }
        return codes;
    }

    public static void run(Json input, Tracer t) {
        List<String> classes = strings(input.get("classes"));
        List<List<String>> values = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>(List.of("all"));
        Layout layout = new Layout(new ArrayList<>(), new ArrayList<>(), input.get("smoothing").asInt());
        for (Json feature : input.get("features").asList()) {
            List<String> choices = strings(feature.get("values"));
            values.add(choices);
            layout.firstRow().add(rowLabels.size());
            layout.choices().add(choices.size());
            rowLabels.addAll(choices);
        }
        TracedGrid counts = t.table("counts", rowLabels, classes);
        t.set("smoothing", layout.smoothing());

        t.note("Count the examples: how often does each value occur with each class?");
        int number = 0;
        for (Json item : input.get("examples").asList()) {
            List<String> words = strings(item);
            List<Integer> example = encode(values, words);
            int label = classes.indexOf(words.get(values.size()));
            number++;
            t.note("Example " + number + " (" + classes.get(label) + "): " + String.join(", ", words.subList(0, values.size())));
            learn(counts, layout, example, label);
        }
        // Write down the combinations that never occurred: the zeros are what smoothing is for.
        for (int row = 0; row < counts.rows(); row++) {
            for (int c = 0; c < counts.cols(); c++) {
                if (counts.value(row, c) == 0) {
                    counts.set(row, c, 0);
                }
            }
        }

        int answered = -1;
        for (Json item : input.get("queries").asList()) {
            List<String> words = strings(item);
            List<Integer> query = encode(values, words);
            if (answered >= 0) {
                counts.mark(0, answered, "idle");
            }
            t.note("Classify: " + String.join(", ", words));
            answered = classify(counts, t, layout, query, classes);
            t.set("answer", answered >= 0 ? classes.get(answered) : "none");
            if (answered >= 0) {
                counts.mark(0, answered, "done");
            }
        }
    }
}
