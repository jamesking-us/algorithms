// Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
// a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
// size limit. A token here is a whitespace-separated word.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TextChunking {
    private TextChunking() {}

    private static final int ENDS = 0, FACT = 1; // the two rows above the chunks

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

    /**
     * Chunks of {@code size} tokens, each starting {@code size - overlap} tokens after the one before.
     *
     * <p>A chunk is returned as its first and last token. The last chunk may be shorter.
     */
    public static List<int[]> fixedChunks(TracedGrid table, int count, int size, int overlap) {
        List<int[]> chunks = new ArrayList<>();
        int step = size - overlap;
        int start = 0;
        while (start < count) {
            int end = Math.min(start + size, count) - 1;
            int row = table.addRow("fixed " + (chunks.size() + 1));
            for (int k = start; k <= end; k++) {
                table.set(row, k, k - start + 1); // the chunk takes one more token
            }
            chunks.add(new int[] {start, end});
            if (end == count - 1) {
                break;
            }
            start += step;
        }
        return chunks;
    }

    /**
     * The best token to end a chunk on, among tokens start..reach.
     *
     * <p>That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
     * failing that, {@code reach} itself, which cuts a sentence in two.
     */
    public static int lastBreak(List<Boolean> sentenceEnd, List<Boolean> paragraphEnd, int start, int reach) {
        if (reach == sentenceEnd.size() - 1) {
            return reach; // the rest of the document fits
        }
        for (int k = reach; k >= start; k--) {
            if (paragraphEnd.get(k)) {
                return k;
            }
        }
        for (int k = reach; k >= start; k--) {
            if (sentenceEnd.get(k)) {
                return k;
            }
        }
        return reach;
    }

    /** Chunks of at most {@code limit} tokens that end at a paragraph or sentence end wherever one is in reach. */
    public static List<int[]> boundaryChunks(TracedGrid table, List<Boolean> sentenceEnd, List<Boolean> paragraphEnd, int limit) {
        List<int[]> chunks = new ArrayList<>();
        int count = sentenceEnd.size();
        int start = 0;
        while (start < count) {
            int reach = Math.min(start + limit, count) - 1;
            int row = table.addRow("boundary " + (chunks.size() + 1));
            for (int k = start; k <= reach; k++) {
                table.set(row, k, k - start + 1); // take as many tokens as the limit allows
            }
            int end = lastBreak(sentenceEnd, paragraphEnd, start, reach);
            for (int k = reach; k > end; k--) {
                table.clear(row, k); // then give back the tokens after the break
            }
            chunks.add(new int[] {start, end});
            start = end + 1;
        }
        return chunks;
    }

    /** The first and last token of the first place the phrase's words occur in a row, or (-1, -1). */
    public static int[] findPhrase(List<String> words, List<String> phrase) {
        for (int first = 0; first + phrase.size() <= words.size(); first++) {
            int matched = 0;
            while (matched < phrase.size() && words.get(first + matched).equals(phrase.get(matched))) {
                matched++;
            }
            if (matched == phrase.size() && matched > 0) {
                return new int[] {first, first + matched - 1};
            }
        }
        return new int[] {-1, -1};
    }

    /** The first chunk that contains tokens first..last entirely, or -1 if every chunk misses some. */
    public static int holder(List<int[]> chunks, int first, int last) {
        for (int c = 0; c < chunks.size(); c++) {
            if (chunks.get(c)[0] <= first && last <= chunks.get(c)[1]) {
                return c;
            }
        }
        return -1;
    }

    /** Say which chunks hold the fact, whole or in part. The chunks' rows start at row {@code top}. */
    private static void report(Tracer t, TracedGrid table, String method, int top, List<int[]> chunks, int[] fact) {
        if (fact[0] < 0) {
            return;
        }
        int held = table.cols() - 1;
        for (int c = 0; c < chunks.size(); c++) {
            int first = chunks.get(c)[0];
            int last = chunks.get(c)[1];
            if (first <= fact[0] && fact[1] <= last) {
                table.setText(top + c, held, "all");
                table.mark(top + c, held, "done");
            } else if (first <= fact[1] && fact[0] <= last) {
                table.setText(top + c, held, "part");
                table.mark(top + c, held, "rejected");
            }
        }
        int whole = holder(chunks, fact[0], fact[1]);
        if (whole >= 0) {
            t.note("The chunk " + method + " " + (whole + 1) + " holds the whole fact");
        } else {
            t.note("The fact is cut: no " + method + " chunk holds all of it");
        }
    }

    public static void run(Json input, Tracer t) {
        List<String> words = new ArrayList<>();
        List<Boolean> paragraphEnd = new ArrayList<>();
        for (Json paragraph : input.get("paragraphs").asList()) {
            for (String word : splitWords(paragraph.asString())) {
                words.add(word);
                paragraphEnd.add(false);
            }
            if (!words.isEmpty()) {
                paragraphEnd.set(paragraphEnd.size() - 1, true);
            }
        }
        List<Boolean> sentenceEnd = new ArrayList<>();
        for (String word : words) {
            sentenceEnd.add(".!?".indexOf(word.charAt(word.length() - 1)) >= 0);
        }
        int[] fact = findPhrase(words, splitWords(input.get("fact").asString()));

        List<String> columns = new ArrayList<>(words);
        columns.add("fact held");
        TracedGrid table = t.table("chunks", List.of("ends", "fact"), columns);
        t.legend("target", "The fact");
        t.legend("done", "Holds the whole fact");
        t.legend("rejected", "Holds part of the fact");
        t.set("tokens", words.size());
        for (int k = 0; k < words.size(); k++) {
            if (paragraphEnd.get(k)) {
                table.setText(ENDS, k, "P");
            } else if (sentenceEnd.get(k)) {
                table.setText(ENDS, k, "S");
            }
        }
        if (fact[0] >= 0) {
            for (int k = fact[0]; k <= fact[1]; k++) {
                table.mark(FACT, k, "target");
            }
        }

        int size = input.get("size").asInt();
        int overlap = input.get("overlap").asInt();
        t.set("size", size);
        t.set("overlap", overlap);
        List<int[]> chunks = fixedChunks(table, words.size(), size, overlap);
        report(t, table, "fixed", 2, chunks, fact);

        int limit = input.get("limit").asInt();
        t.set("limit", limit);
        int top = table.rows();
        chunks = boundaryChunks(table, sentenceEnd, paragraphEnd, limit);
        report(t, table, "boundary", top, chunks, fact);
    }
}
