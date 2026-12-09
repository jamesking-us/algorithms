// Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//
// Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
// and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
// the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
// the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
// company are pulled towards the same context vectors, so their embeddings move together.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Word2vec {
    private Word2vec() {}

    /** An embedding and a context vector, each two numbers, for every word of the vocabulary. */
    static final class Embeddings {
        final double[][] vectors;
        final double[][] contexts;

        Embeddings(int words, Prng prng) {
            // Small random starting vectors: identical vectors would get identical updates for ever.
            vectors = new double[words][];
            contexts = new double[words][];
            for (int w = 0; w < words; w++) {
                double x = prng.nextDouble() - 0.5;
                double y = prng.nextDouble() - 0.5;
                vectors[w] = new double[] {x, y};
            }
            for (int w = 0; w < words; w++) {
                double x = prng.nextDouble() - 0.5;
                double y = prng.nextDouble() - 0.5;
                contexts[w] = new double[] {x, y};
            }
        }

        /** sigmoid(u_context . v_word): the model's belief that {@code context} appears near {@code word}. */
        double score(int word, int context) {
            double[] v = vectors[word];
            double[] u = contexts[context];
            return Fmath.sigmoid(u[0] * v[0] + u[1] * v[1]);
        }

        /**
         * One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.
         *
         * <p>Moves the context vector now and adds the embedding's share to {@code step}. Returns the pair's loss.
         */
        double update(int word, int context, double label, double rate, double[] step) {
            double p = score(word, context);
            double error = p - label; // the slope of the cross-entropy with respect to u . v
            double[] v = vectors[word];
            double[] u = contexts[context];
            step[0] -= rate * error * u[0];
            step[1] -= rate * error * u[1];
            u[0] -= rate * error * v[0];
            u[1] -= rate * error * v[1];
            if (label == 1.0) {
                return -Fmath.log(Math.max(p, 1e-12));
            }
            return -Fmath.log(Math.max(1.0 - p, 1e-12));
        }
    }

    /** Every (centre, neighbour) pair within {@code window} places of each other in the same sentence, in reading order. */
    static List<int[]> pairs(List<List<Integer>> sentences, int window) {
        List<int[]> result = new ArrayList<>();
        for (List<Integer> sentence : sentences) {
            for (int i = 0; i < sentence.size(); i++) {
                for (int j = i - window; j <= i + window; j++) {
                    if (j != i && j >= 0 && j < sentence.size()) {
                        result.add(new int[] {sentence.get(i), sentence.get(j)});
                    }
                }
            }
        }
        return result;
    }

    /** One pass over every pair. Returns the average loss per pair. */
    static double epoch(Embeddings model, List<int[]> training, List<Integer> corpus, int negatives, double rate,
            TracedPlane plane, List<Integer> points, Prng prng) {
        double total = 0.0;
        for (int[] pair : training) {
            int word = pair[0];
            int context = pair[1];
            plane.pair(points.get(word), points.get(context));
            double[] step = {0.0, 0.0};
            total += model.update(word, context, 1.0, rate, step);
            for (int n = 0; n < negatives; n++) {
                // A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
                int sample = corpus.get(prng.nextInt(corpus.size()));
                if (sample != context) {
                    total += model.update(word, sample, 0.0, rate, step);
                }
            }
            double[] v = model.vectors[word];
            v[0] += step[0];
            v[1] += step[1];
            plane.move(points.get(word), v[0], v[1]);
        }
        return total / training.size();
    }

    public static void run(Json input, Tracer t) {
        List<String> vocabulary = new ArrayList<>();
        List<List<Integer>> sentences = new ArrayList<>();
        for (Json text : input.get("sentences").asList()) {
            List<Integer> sentence = new ArrayList<>();
            for (String token : text.asString().split(" ", -1)) {
                if (!vocabulary.contains(token)) {
                    vocabulary.add(token);
                }
                sentence.add(vocabulary.indexOf(token));
            }
            sentences.add(sentence);
        }
        List<Integer> corpus = new ArrayList<>();
        for (List<Integer> sentence : sentences) {
            corpus.addAll(sentence);
        }
        List<int[]> training = pairs(sentences, input.get("window").asInt());
        Prng prng = new Prng(input.get("seed").asLong());
        Embeddings model = new Embeddings(vocabulary.size(), prng);

        TracedPlane plane = t.plane("embeddings", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (int w = 0; w < vocabulary.size(); w++) {
            int point = plane.add(model.vectors[w][0], model.vectors[w][1], vocabulary.get(w), "dot");
            plane.group(point, input.get("groups").get(w).asInt());
            points.add(point);
        }
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "loss per pair");
        t.set("pairs", training.size());
        int negatives = input.get("negatives").asInt();
        double rate = input.get("rate").asDouble();
        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        for (int e = 1; e <= epochs; e++) {
            double loss = epoch(model, training, corpus, negatives, rate, plane, points, prng);
            if (e == 1) {
                t.note("Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs");
                t.pause(); // training goes on, but its steps are no longer recorded
            }
            if (e % every == 0 || e == epochs) {
                t.resume();
                t.set("epoch", e);
                for (int w = 0; w < vocabulary.size(); w++) {
                    plane.move(points.get(w), model.vectors[w][0], model.vectors[w][1]);
                }
                chart.add("loss", e, loss);
                t.pause();
            }
        }
        t.resume();
    }
}
