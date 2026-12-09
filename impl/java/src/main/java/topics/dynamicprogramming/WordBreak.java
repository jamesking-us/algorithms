// Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Optional;

public final class WordBreak {
    private WordBreak() {}

    /** Return dictionary words that, written one after another, spell s, or nothing if no words do. */
    public static Optional<List<String>> solve(String s, List<String> words, Tracer t) {
        int n = s.length();
        TracedText text = t.text("text", s);
        // Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
        List<String> rowLabels = new ArrayList<>();
        rowLabels.add("split");
        rowLabels.addAll(words);
        List<String> colLabels = new ArrayList<>();
        colLabels.add("");
        for (char ch : s.toCharArray()) {
            colLabels.add(String.valueOf(ch));
        }
        TracedGrid dp = t.table("dp", rowLabels, colLabels);
        dp.set(0, 0, 1); // the empty prefix needs no words

        for (int end = 1; end <= n; end++) {
            int splits = 0;
            for (int k = 0; k < words.size(); k++) {
                String word = words.get(k);
                int begin = end - word.length();
                if (begin < 0) {
                    continue; // the word is longer than the prefix
                }
                text.range("word", begin, end - 1);
                if (s.startsWith(word, begin)) {
                    int before = dp.get(0, begin); // can the text before this word be split?
                    dp.set(k + 1, end, before);
                    if (before == 1) {
                        splits = 1;
                    }
                }
            }
            dp.set(0, end, splits);
        }
        text.range("word", 1, 0);

        if (dp.value(0, n) == 0) {
            t.note("No split into dictionary words covers the whole text");
            return Optional.empty();
        }

        // Walk back from the end: a 1 in a word's row says that word can end the split there.
        List<String> sentence = new ArrayList<>();
        int end = n;
        dp.mark(0, end, "path");
        while (end > 0) {
            int k = 0;
            while (dp.value(k + 1, end) != 1) {
                k++;
            }
            dp.mark(k + 1, end, "path");
            int begin = end - words.get(k).length();
            text.range("word", begin, end - 1);
            sentence.add(words.get(k));
            end = begin;
            dp.mark(0, end, "path");
        }
        text.range("word", 1, 0);
        Collections.reverse(sentence);
        t.set("words", String.join(" ", sentence));
        return Optional.of(sentence);
    }

    public static void run(Json input, Tracer t) {
        List<String> words = new ArrayList<>();
        for (Json word : input.get("words").asList()) {
            words.add(word.asString());
        }
        solve(input.get("text").asString(), words, t);
    }
}
