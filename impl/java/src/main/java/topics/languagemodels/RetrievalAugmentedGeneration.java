// Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
// a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
// a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RetrievalAugmentedGeneration {
    private RetrievalAugmentedGeneration() {}

    private static final int OVERLAP = 0, RANK = 1, TOKENS = 2, PROMPT = 3;
    private static final int PIECE_TOKENS = 0, TOTAL = 1;
    private static final int SOURCE = 0, CORRECT = 1;
    private static final List<String> STOPWORDS = List.of("a", "an", "the", "is", "are", "do", "does", "i", "my", "you",
            "your", "to", "of", "in", "on", "for", "and", "how", "what", "when", "can", "it", "be", "get");
    private static final String NO_ANSWER = "I do not know.";

    /** The words of a text in lower case, with punctuation taken off. */
    public static List<String> words(String text) {
        List<String> found = new ArrayList<>();
        StringBuilder word = new StringBuilder();
        for (char ch : text.toCharArray()) {
            if (ch >= 'A' && ch <= 'Z') {
                word.append((char) (ch + 32));
            } else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
                word.append(ch);
            } else if (ch == ' ' && word.length() > 0) {
                found.add(word.toString());
                word.setLength(0);
            }
        }
        if (word.length() > 0) {
            found.add(word.toString());
        }
        return found;
    }

    /** How many whitespace-separated words the text has. */
    public static int tokenCount(String text) {
        int count = 0;
        boolean inside = false;
        for (char ch : text.toCharArray()) {
            if (ch != ' ' && !inside) {
                count++;
            }
            inside = ch != ' ';
        }
        return count;
    }

    /** One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark. */
    public static List<String> splitIntoChunks(List<String> documents) {
        List<String> chunks = new ArrayList<>();
        for (String document : documents) {
            StringBuilder sentence = new StringBuilder();
            for (char ch : document.toCharArray()) {
                if (ch == ' ' && sentence.length() == 0) {
                    continue;
                }
                sentence.append(ch);
                if (ch == '.' || ch == '?' || ch == '!') {
                    chunks.add(sentence.toString());
                    sentence.setLength(0);
                }
            }
            if (sentence.length() > 0) {
                chunks.add(sentence.toString());
            }
        }
        return chunks;
    }

    /** How many different words of the question, stopwords aside, occur in the text. */
    public static int overlap(List<String> question, String text) {
        List<String> textWords = words(text);
        List<String> counted = new ArrayList<>();
        for (String word : question) {
            if (!STOPWORDS.contains(word) && !counted.contains(word) && textWords.contains(word)) {
                counted.add(word);
            }
        }
        return counted.size();
    }

    /** Do the words of the phrase occur in the text, in a row? */
    public static boolean contains(String text, String phrase) {
        List<String> haystack = words(text);
        List<String> needle = words(phrase);
        if (needle.isEmpty()) {
            return false;
        }
        for (int start = 0; start + needle.size() <= haystack.size(); start++) {
            if (haystack.subList(start, start + needle.size()).equals(needle)) {
                return true;
            }
        }
        return false;
    }

    /** The k chunks that share most words with the question, best first. Chunks that share none are left out. */
    public static List<Integer> retrieve(TracedGrid table, List<String> question, List<String> chunks, int k) {
        List<Integer> scores = new ArrayList<>();
        List<Integer> ranked = new ArrayList<>();
        for (int c = 0; c < chunks.size(); c++) {
            scores.add(overlap(question, chunks.get(c)));
            table.set(c, OVERLAP, scores.get(c));
            if (scores.get(c) == 0) {
                continue;
            }
            int place = ranked.size();
            while (place > 0 && scores.get(c) > scores.get(ranked.get(place - 1))) {
                place--;
            }
            if (place < k) {
                ranked.add(place, c);
                if (ranked.size() > k) {
                    ranked.remove(ranked.size() - 1);
                }
            }
        }
        for (int position = 0; position < ranked.size(); position++) {
            table.set(ranked.get(position), RANK, position + 1);
            table.mark(ranked.get(position), RANK, "frontier");
        }
        return ranked;
    }

    /**
     * Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.
     *
     * <p>The instructions and the question always go in, so their tokens are set aside first. A chunk
     * goes in whole or not at all. Returns the chunks that went in.
     */
    public static List<Integer> assemble(Tracer t, TracedGrid table, TracedGrid prompt, String instructions, String question,
            List<String> chunks, List<Integer> ranked, int budget) {
        int used = tokenCount(instructions);
        int row = prompt.addRow("instructions");
        prompt.set(row, PIECE_TOKENS, used);
        prompt.set(row, TOTAL, used);
        int room = budget - used - tokenCount(question);
        t.set("room for chunks", room);
        List<Integer> included = new ArrayList<>();
        for (int c : ranked) {
            int cost = tokenCount(chunks.get(c));
            table.set(c, TOKENS, cost);
            if (cost > room) {
                table.setText(c, PROMPT, "out");
                table.mark(c, PROMPT, "rejected");
                continue;
            }
            room -= cost;
            used += cost;
            included.add(c);
            table.setText(c, PROMPT, "in");
            table.mark(c, PROMPT, "done");
            row = prompt.addRow("C" + (c + 1));
            prompt.set(row, PIECE_TOKENS, cost);
            prompt.set(row, TOTAL, used);
            t.set("room for chunks", room);
        }
        used += tokenCount(question);
        row = prompt.addRow("question");
        prompt.set(row, PIECE_TOKENS, tokenCount(question));
        prompt.set(row, TOTAL, used);
        return included;
    }

    /**
     * The stand-in for a language model. It knows nothing of its own: it picks the context sentence
     * that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any.
     */
    public static int scriptedModel(List<String> context, String question) {
        List<String> asked = words(question);
        int best = -1;
        int bestScore = 0;
        for (int i = 0; i < context.size(); i++) {
            int score = overlap(asked, context.get(i));
            if (score > bestScore) {
                best = i;
                bestScore = score;
            }
        }
        return best;
    }

    public static void run(Json input, Tracer t) {
        String question = input.get("question").asString();
        String expected = input.get("expected").asString();
        List<String> documents = new ArrayList<>();
        for (Json document : input.get("documents").asList()) {
            documents.add(document.asString());
        }
        List<String> chunks = splitIntoChunks(documents);
        t.legend("target", "Holds the answer");
        t.legend("frontier", "Retrieved");
        t.legend("done", "In the prompt");
        t.legend("rejected", "Left out: no room");
        t.legend("path", "Copied as the reply");
        List<String> rows = new ArrayList<>();
        for (int c = 0; c < chunks.size(); c++) {
            rows.add("C" + (c + 1) + ": " + chunks.get(c));
        }
        TracedGrid table = t.table("chunks", rows, List.of("overlap", "rank", "tokens", "prompt"));
        TracedGrid prompt = t.table("prompt", List.of(), List.of("tokens", "total"));
        int k = input.get("k").asInt();
        int budget = input.get("budget").asInt();
        t.set("question", question);
        t.set("k", k);
        t.set("token budget", budget);

        // Only the checker knows where the answer is; retrieval and the stand-in do not.
        int needed = -1;
        for (int c = 0; c < chunks.size(); c++) {
            if (needed < 0 && contains(chunks.get(c), expected)) {
                needed = c;
                table.mark(c, OVERLAP, "target");
            }
        }

        List<Integer> ranked = retrieve(table, words(question), chunks, k);
        List<Integer> included =
                assemble(t, table, prompt, input.get("instructions").asString(), question, chunks, ranked, budget);

        List<String> context = new ArrayList<>();
        for (int c : included) {
            context.add(chunks.get(c));
        }
        int choice = scriptedModel(context, question);
        String reply = choice < 0 ? NO_ANSWER : chunks.get(included.get(choice));
        TracedGrid answer = t.table("reply", List.of(), List.of("source", "correct"));
        int row = answer.addRow(reply);
        if (choice >= 0) {
            answer.setText(row, SOURCE, "C" + (included.get(choice) + 1));
            table.mark(included.get(choice), PROMPT, "path");
        } else {
            answer.setText(row, SOURCE, "-");
        }
        boolean correct = choice >= 0 && contains(reply, expected);
        answer.setText(row, CORRECT, correct ? "yes" : "no");
        if (correct) {
            answer.mark(row, CORRECT, "target");
        }

        String name = "C" + (needed + 1);
        if (correct) {
            t.note("Grounded: the reply is copied from C" + (included.get(choice) + 1) + ", which is in the prompt and holds the fact");
        } else if (needed < 0) {
            t.note("No chunk of the corpus holds the fact, so nothing retrieved could ground the reply");
        } else if (!ranked.contains(needed)) {
            t.note(name + " holds the fact but was not retrieved, so the reply has nothing to ground it");
        } else if (!included.contains(needed)) {
            t.note(name + " was retrieved but did not fit the token budget, so the reply has nothing to ground it");
        } else {
            t.note(name + " was in the prompt, but the stand-in copied another sentence that matches the question at least as well");
        }
    }
}
