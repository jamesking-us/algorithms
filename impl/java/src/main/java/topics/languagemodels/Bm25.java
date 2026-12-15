// BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
// collection and the more often it occurs in the document, with less gain from each repeat, and
// occurrences in a long document count for less. A token here is a whitespace-separated word.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A small collection ready to be searched: for each document its length and how often each
 * query word occurs in it, in the table {@code counts}, and the scores as they are worked out.
 */
public final class Bm25 {
    private final Tracer t;
    private final List<String> documents;
    private final List<String> words;
    private final double k1;
    private final double b;
    private final TracedGrid counts;
    private final TracedGrid scores;
    private double averageLength = 1.0;
    private final List<Double> idf = new ArrayList<>();

    public Bm25(Tracer t, List<String> documents, List<String> words, double k1, double b) {
        this.t = t;
        this.documents = documents;
        this.words = words;
        this.k1 = k1;
        this.b = b;
        List<String> countRows = new ArrayList<>();
        List<String> scoreRows = new ArrayList<>();
        for (int d = 0; d < documents.size(); d++) {
            countRows.add("D" + (d + 1) + ": " + documents.get(d));
            scoreRows.add("D" + (d + 1));
        }
        countRows.add("documents with the word");
        countRows.add("idf");
        List<String> countColumns = new ArrayList<>(words);
        countColumns.add("length");
        List<String> scoreColumns = new ArrayList<>(words);
        scoreColumns.add("score");
        scoreColumns.add("rank");
        this.counts = t.table("counts", countRows, countColumns);
        this.scores = t.table("scores", scoreRows, scoreColumns);
    }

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

    /** The whitespace-separated words of a text. */
    public static List<String> splitWords(String text) {
        List<String> found = new ArrayList<>();
        StringBuilder word = new StringBuilder();
        for (char ch : text.toCharArray()) {
            if (ch != ' ') {
                word.append(ch);
            } else if (word.length() > 0) {
                found.add(word.toString());
                word.setLength(0);
            }
        }
        if (word.length() > 0) {
            found.add(word.toString());
        }
        return found;
    }

    /** The different words of a list, in order of first appearance. */
    public static List<String> distinct(List<String> words) {
        List<String> found = new ArrayList<>();
        for (String word : words) {
            if (!found.contains(word)) {
                found.add(word);
            }
        }
        return found;
    }

    /** How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all. */
    public static double inverseDocumentFrequency(int documents, int containing) {
        return Fmath.log(1.0 + (documents - containing + 0.5) / (containing + 0.5));
    }

    /** One query word's part of one document's score. */
    public static double termScore(double idf, int frequency, int length, double averageLength, double k1, double b) {
        if (frequency == 0) {
            return 0.0;
        }
        double crowding = 1.0 - b + b * length / averageLength; // 1 for a document of average length
        return idf * frequency * (k1 + 1.0) / (frequency + k1 * crowding);
    }

    /** Count the document's tokens and how often each query word occurs among them. */
    public void countDocument(int d) {
        List<String> tokens = splitWords(documents.get(d));
        for (int j = 0; j < words.size(); j++) {
            int frequency = 0;
            for (String token : tokens) {
                if (token.equals(words.get(j))) {
                    frequency++;
                }
            }
            counts.set(d, j, frequency);
        }
        counts.set(d, words.size(), tokens.size());
    }

    /** Work out the average document length and each query word's inverse document frequency. */
    public void weighWords() {
        int total = 0;
        for (int d = 0; d < documents.size(); d++) {
            total += counts.value(d, words.size());
        }
        if (total > 0) {
            averageLength = (double) total / documents.size();
        }
        t.set("average length", decimal(averageLength));
        for (int j = 0; j < words.size(); j++) {
            int containing = 0;
            for (int d = 0; d < documents.size(); d++) {
                if (counts.get(d, j) > 0) {
                    containing++;
                }
            }
            counts.set(documents.size(), j, containing);
            idf.add(inverseDocumentFrequency(documents.size(), containing));
            counts.setReal(documents.size() + 1, j, idf.get(j));
        }
    }

    /** The document's BM25 score: the sum of every query word's part. */
    public double score(int d) {
        int length = counts.get(d, words.size());
        double total = 0.0;
        for (int j = 0; j < words.size(); j++) {
            int frequency = counts.get(d, j);
            double part = termScore(idf.get(j), frequency, length, averageLength, k1, b);
            scores.setReal(d, j, part);
            total += part;
        }
        scores.setReal(d, words.size(), total);
        return total;
    }

    /** The documents from highest score to lowest. Equal scores keep their original order. */
    public static List<Integer> ranking(List<Double> scores) {
        List<Integer> order = new ArrayList<>();
        for (int d = 0; d < scores.size(); d++) {
            int place = order.size();
            while (place > 0 && scores.get(d) > scores.get(order.get(place - 1))) {
                place--;
            }
            order.add(place, d);
        }
        return order;
    }

    public static void run(Json input, Tracer t) {
        List<String> documents = new ArrayList<>();
        for (Json document : input.get("documents").asList()) {
            documents.add(document.asString());
        }
        String query = input.get("query").asString();
        List<String> words = distinct(splitWords(query));
        double k1 = input.get("k1").asDouble();
        double b = input.get("b").asDouble();
        t.legend("path", "Best match");
        t.set("query", query);
        t.set("k1", decimal(k1));
        t.set("b", decimal(b));
        Bm25 index = new Bm25(t, documents, words, k1, b);
        for (int d = 0; d < documents.size(); d++) {
            index.countDocument(d);
        }
        index.weighWords();
        List<Double> scores = new ArrayList<>();
        for (int d = 0; d < documents.size(); d++) {
            scores.add(index.score(d));
        }
        List<Integer> order = ranking(scores);
        for (int rank = 0; rank < order.size(); rank++) {
            index.scores.set(order.get(rank), words.size() + 1, rank + 1);
        }
        if (!order.isEmpty()) {
            index.scores.mark(order.get(0), words.size(), "path");
            index.scores.mark(order.get(0), words.size() + 1, "path");
            t.set("best", "D" + (order.get(0) + 1));
        }
    }
}
