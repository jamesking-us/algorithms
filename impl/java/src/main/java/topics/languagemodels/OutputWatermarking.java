// Watermarking generated text with a green list: before each token is chosen, a hash of the token
// before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
// scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
// more of them than chance would give means the text carries the watermark.
//
// The "model" is a scripted table of scores, one column per step: no language model runs here.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class OutputWatermarking {
    private static final long FNV_OFFSET = 2166136261L;
    private static final long FNV_PRIME = 16777619L;

    private static final int TOKEN = 0, GREENS = 1; // the rows of the text table

    private OutputWatermarking() {}

    /** What the detector found: the number of green tokens and its z-score. */
    public record Verdict(int greens, double z) {}

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** The 32-bit FNV-1a hash of the characters of the text. */
    public static long fnv1a(String text) {
        long h = FNV_OFFSET;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * FNV_PRIME) & 0xFFFFFFFFL;
        }
        return h;
    }

    /** Is the token on the green list that follows the previous one? The hash decides, so anyone with the key can tell. */
    public static boolean isGreen(String key, String previous, String token, int greenPercent) {
        return fnv1a(key + " " + previous + " " + token) % 100 < greenPercent;
    }

    /** Newton's method: replace a guess r by the mean of r and x / r, again and again. */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        for (int i = 0; i < 40; i++) {
            r = (r + x / r) / 2.0;
        }
        return r;
    }

    /** How many standard deviations the green count lies above what unmarked text would give. */
    public static double zScore(int greens, int count, int greenPercent) {
        double share = greenPercent / 100.0;
        double expected = count * share;
        double deviation = squareRoot(count * share * (1.0 - share));
        return (greens - expected) / deviation;
    }

    /** Pick the top-scoring token at every step. With a bias, green tokens score that much more. */
    public static List<String> generate(TracedGrid scores, List<String> vocabulary, String key, String start,
            int bias, int greenPercent, TracedGrid shown, Tracer t) {
        List<String> text = new ArrayList<>();
        String previous = start;
        int changed = 0;
        for (int step = 0; step < scores.cols(); step++) {
            int best = -1;
            int bestScore = 0;
            int plain = 0;
            for (int v = 0; v < vocabulary.size(); v++) {
                int score = scores.value(v, step);
                if (score > scores.value(plain, step)) {
                    plain = v;
                }
                if (bias > 0 && isGreen(key, previous, vocabulary.get(v), greenPercent)) {
                    scores.mark(v, step, "visited");
                    score += bias;
                }
                if (best == -1 || score > bestScore) {
                    best = v;
                    bestScore = score;
                }
            }
            if (bias == 0) {
                scores.mark(best, step, "path");
            } else if (isGreen(key, previous, vocabulary.get(best), greenPercent)) {
                scores.mark(best, step, "done");
            } else {
                scores.mark(best, step, "rejected");
            }
            if (best != plain) {
                changed++;
                t.set("choices changed by the watermark", changed);
            }
            previous = vocabulary.get(best);
            text.add(previous);
            shown.setText(TOKEN, step, previous);
        }
        return text;
    }

    /** Count the green tokens of a text and score the count. Needs the key and the text, not the model. */
    public static Verdict detect(List<String> text, String key, String start, int greenPercent, double threshold,
            TracedGrid shown, TracedPlot chart, Tracer t) {
        chart.add("threshold", 1, threshold);
        chart.add("threshold", Math.max(text.size(), 2), threshold);
        int greens = 0;
        double z = 0.0;
        String previous = start;
        for (int i = 0; i < text.size(); i++) {
            boolean green = isGreen(key, previous, text.get(i), greenPercent);
            if (green) {
                greens++;
            }
            shown.set(GREENS, i, greens);
            shown.mark(GREENS, i, green ? "done" : "rejected");
            z = zScore(greens, i + 1, greenPercent);
            chart.add("z-score", i + 1, z);
            previous = text.get(i);
        }
        t.set("green tokens", greens);
        t.set("z-score", decimal(z));
        return new Verdict(greens, z);
    }

    private static List<String> labels(Json grid, String key) {
        List<String> labels = new ArrayList<>();
        for (Json label : grid.get(key).asList()) {
            labels.add(label.asString());
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "On the green list");
        t.legend("done", "Green token");
        t.legend("rejected", "Red token");
        t.legend("path", "Chosen, no watermark");
        t.legend("frontier", "Swapped afterwards");
        TracedGrid scores = t.grid("scores", input.get("scores"));
        List<String> vocabulary = labels(input.get("scores"), "row_labels");
        String key = input.get("key").asString();
        String start = input.get("start").asString();
        int bias = input.get("bias").asInt();
        int greenPercent = input.get("green_percent").asInt();
        double threshold = input.get("threshold").asDouble();
        List<String> steps = labels(input.get("scores"), "col_labels");
        TracedGrid shown = t.table("text", List.of("token", "greens so far"), steps);
        TracedPlot chart = t.plot("detector", List.of("z-score", "threshold"), "tokens read", "z-score");
        t.set("bias", bias);

        List<String> text = generate(scores, vocabulary, key, start, bias, greenPercent, shown, t);

        // Somebody rewrites a few words before the text reaches the detector.
        for (Json edit : input.get("edits").asList()) {
            int at = edit.get(0).asInt();
            String word = edit.get(1).asString();
            text.set(at, word);
            shown.setText(TOKEN, at, word);
            shown.mark(TOKEN, at, "frontier");
        }

        Verdict verdict = detect(text, key, start, greenPercent, threshold, shown, chart, t);
        int count = text.size();
        double most = zScore(count, count, greenPercent);
        String found = verdict.greens() + " of " + count + " tokens are green: z = " + decimal(verdict.z());
        if (verdict.z() >= threshold) {
            t.note(found + ", at or above " + decimal(threshold) + ". Watermark detected");
        } else if (most < threshold) {
            t.note(found + ". Too short to tell: even " + count + " green tokens out of " + count
                    + " would only give z = " + decimal(most));
        } else {
            t.note(found + ", below " + decimal(threshold) + ". No watermark detected");
        }
    }
}
