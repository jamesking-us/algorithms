// A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time.
package topics.languagemodels;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class NGramLanguageModel {
    private NGramLanguageModel() {}

    public static final String END = "END"; // the token that closes every sentence of the corpus, and stops generation when it is chosen

    /** The tokens of a text. Here a token is a word: a stretch between spaces. */
    public static List<String> splitTokens(String text) {
        List<String> tokens = new ArrayList<>();
        for (String token : text.split(" ")) {
            if (!token.isEmpty()) {
                tokens.add(token);
            }
        }
        return tokens;
    }

    /** Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END. */
    public static void countBigrams(List<String> sentence, List<String> vocabulary, TracedGrid counts) {
        List<String> tokens = new ArrayList<>(sentence);
        tokens.add(END);
        for (int i = 0; i + 1 < tokens.size(); i++) {
            int row = vocabulary.indexOf(tokens.get(i));
            int col = vocabulary.indexOf(tokens.get(i + 1));
            counts.set(row, col, counts.value(row, col) + 1);
        }
    }

    /** Divide every count by the total of its row: row a becomes the chance of each token coming after a. */
    public static void normalise(TracedGrid counts, TracedGrid probabilities) {
        for (int row = 0; row < counts.rows(); row++) {
            int total = 0;
            for (int col = 0; col < counts.cols(); col++) {
                total += counts.value(row, col);
            }
            for (int col = 0; col < counts.cols(); col++) {
                if (counts.value(row, col) > 0) {
                    probabilities.setReal(row, col, (double) counts.value(row, col) / total);
                }
            }
        }
    }

    /** Greedy choice: the token with the largest probability in the row; the earliest of several equal. */
    public static int mostLikely(TracedGrid probabilities, int row) {
        int best = -1;
        double bestP = 0.0;
        for (int col = 0; col < probabilities.cols(); col++) {
            if (probabilities.realValue(row, col) == 0.0) {
                continue; // never seen after this token
            }
            double p = probabilities.getReal(row, col);
            if (p > bestP) {
                best = col;
                bestP = p;
            }
        }
        return best;
    }

    /** Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`. */
    public static int sample(TracedGrid probabilities, int row, double draw) {
        int chosen = -1;
        double cumulative = 0.0;
        for (int col = 0; col < probabilities.cols(); col++) {
            if (probabilities.realValue(row, col) == 0.0) {
                continue;
            }
            cumulative += probabilities.getReal(row, col);
            chosen = col;
            if (draw < cumulative) {
                break;
            }
        }
        return chosen;
    }

    /**
     * Extend the prompt one token at a time until END is chosen or `maxTokens` tokens have been written.
     *
     * <p>Each choice looks at one row of the table, the row of the last token: that token is the whole
     * context window of a bigram model.
     */
    public static List<String> generate(List<String> prompt, List<String> vocabulary, TracedGrid probabilities,
            TracedGrid output, int maxTokens, boolean greedy, Prng prng, Tracer t) {
        List<String> text = new ArrayList<>(prompt);
        for (int i = 0; i < text.size(); i++) {
            output.setText(0, i, text.get(i));
            output.mark(0, i, "visited");
        }
        for (int made = 0; made < maxTokens; made++) {
            int last = text.size() - 1;
            int row = vocabulary.indexOf(text.get(last));
            if (row < 0 || row >= probabilities.rows()) {
                output.mark(0, last, "rejected");
                t.note("The corpus never used " + text.get(last) + ": the model has no counts to go on and stops");
                return text;
            }
            output.mark(0, last, "active");
            int col;
            if (greedy) {
                col = mostLikely(probabilities, row);
            } else {
                double draw = prng.nextDouble();
                t.set("draw", draw);
                col = sample(probabilities, row, draw);
            }
            probabilities.mark(row, col, "path");
            output.mark(0, last, last < prompt.size() ? "visited" : "idle");
            text.add(vocabulary.get(col));
            output.setText(0, last + 1, vocabulary.get(col));
            t.set("tokens written", made + 1);
            if (vocabulary.get(col).equals(END)) {
                output.mark(0, last + 1, "done");
                return text;
            }
        }
        t.note("The limit of " + maxTokens + " output tokens is reached: the text is cut off without an end token");
        return text;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Prompt");
        t.legend("active", "Context: the last token");
        t.legend("path", "Chosen");
        t.legend("done", "End token");
        t.legend("rejected", "Unknown token");
        List<List<String>> sentences = new ArrayList<>();
        for (Json sentence : input.get("corpus").asList()) {
            sentences.add(splitTokens(sentence.asString()));
        }
        List<String> vocabulary = new ArrayList<>(); // every token of the corpus in the order first met, then END
        for (List<String> sentence : sentences) {
            for (String token : sentence) {
                if (!vocabulary.contains(token)) {
                    vocabulary.add(token);
                }
            }
        }
        List<String> words = new ArrayList<>(vocabulary);
        vocabulary.add(END);
        List<String> prompt = splitTokens(input.get("prompt").asString());
        int maxTokens = input.get("max_tokens").asInt();

        TracedGrid counts = t.table("counts", words, vocabulary);
        for (int s = 0; s < sentences.size(); s++) {
            t.note("Sentence " + (s + 1) + ": " + String.join(" ", sentences.get(s)));
            countBigrams(sentences.get(s), vocabulary, counts);
        }
        TracedGrid probabilities = t.table("probabilities", words, vocabulary);
        normalise(counts, probabilities);

        List<String> places = new ArrayList<>();
        for (int i = 0; i < prompt.size() + maxTokens; i++) {
            places.add(String.valueOf(i + 1));
        }
        TracedGrid output = t.table("output", List.of("token"), places);
        t.set("max output tokens", maxTokens);
        generate(prompt, vocabulary, probabilities, output, maxTokens, input.get("mode").asString().equals("greedy"),
                new Prng(input.get("seed").asLong()), t);
    }
}
