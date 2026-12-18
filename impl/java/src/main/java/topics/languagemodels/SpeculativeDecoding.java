// Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
// all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
// The text is exactly what the target would have written alone, in fewer target passes when the
// draft guesses well.
//
// Both models are scripted stand-ins: each is a table from the last few tokens to the next one.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SpeculativeDecoding {
    public static final String END = "<end>";
    public static final int TARGET_ORDER = 4; // the target looks at up to this many tokens back
    public static final int DRAFT_ORDER = 1; // the draft only at the last one

    private SpeculativeDecoding() {}

    /** What a run produced: the tokens written, and how many passes of each model it took. */
    public record Result(List<String> text, int targetPasses, int draftPasses) {}

    /** The next token after the context: the entry for its longest listed ending, at most order tokens long. */
    public static String scriptedModel(Json table, int order, List<String> context) {
        for (int length = Math.min(order, context.size()); length > 0; length--) {
            String key = String.join(" ", context.subList(context.size() - length, context.size()));
            if (table.has(key)) {
                return table.get(key).asString();
            }
        }
        return END;
    }

    /** What the target writes by itself: one pass per token. */
    public static List<String> plainDecoding(Json target, List<String> prompt, int limit) {
        List<String> text = new ArrayList<>(prompt);
        while (text.size() - prompt.size() < limit) {
            String token = scriptedModel(target, TARGET_ORDER, text);
            if (token.equals(END)) {
                break;
            }
            text.add(token);
        }
        return new ArrayList<>(text.subList(prompt.size(), text.size()));
    }

    /** The text followed by the first count guesses. */
    private static List<String> extended(List<String> text, List<String> guesses, int count) {
        List<String> context = new ArrayList<>(text);
        context.addAll(guesses.subList(0, count));
        return context;
    }

    /** Write up to limit tokens after the prompt. */
    public static Result speculativeDecoding(
            Json target, Json draft, List<String> prompt, int k, int limit, int targetCost, int draftCost,
            TracedGrid rounds, TracedGrid output, TracedPlot chart, Tracer t) {
        List<String> text = new ArrayList<>(prompt);
        int written = 0;
        int targetPasses = 0;
        int draftPasses = 0;
        int wasted = 0;
        boolean finished = false;
        while (written < limit && !finished) {
            // The draft model writes k tokens, one cheap pass each.
            List<String> guesses = new ArrayList<>();
            int row = rounds.addRow("draft " + (targetPasses + 1));
            while (guesses.size() < k) {
                String guess = scriptedModel(draft, DRAFT_ORDER, extended(text, guesses, guesses.size()));
                draftPasses++;
                if (guess.equals(END)) {
                    break; // the draft has nothing to propose; whether the text ends here is for the target to say
                }
                guesses.add(guess);
                rounds.setText(row, guesses.size() - 1, guess);
            }
            t.set("draft passes", draftPasses);

            // One target pass gives the target's own choice after the text and after each guess.
            List<String> choices = new ArrayList<>();
            for (int i = 0; i <= guesses.size(); i++) {
                choices.add(scriptedModel(target, TARGET_ORDER, extended(text, guesses, i)));
            }
            targetPasses++;
            t.set("target passes", targetPasses);
            int check = rounds.addRow("target " + targetPasses);
            int accepted = 0;
            while (accepted < guesses.size() && guesses.get(accepted).equals(choices.get(accepted))) {
                rounds.setText(check, accepted, choices.get(accepted));
                rounds.mark(row, accepted, "done");
                accepted++;
            }
            for (int i = accepted; i < guesses.size(); i++) {
                rounds.mark(row, i, "rejected");
            }
            wasted += guesses.size() - accepted;
            rounds.setText(check, accepted, choices.get(accepted));
            rounds.mark(check, accepted, "target");

            // Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
            for (int i = 0; i <= accepted; i++) {
                String token = i < accepted ? guesses.get(i) : choices.get(accepted);
                if (token.equals(END) || written == limit) {
                    finished = true;
                    break;
                }
                text.add(token);
                output.setText(0, written, token);
                output.mark(0, written, i < accepted ? "done" : "target");
                written++;
            }
            t.set("tokens written", written);
            t.set("guesses thrown away", wasted);
            chart.add("plain decoding", written, written);
            chart.add("speculative", written, targetPasses);
        }
        t.set("cost", targetPasses * targetCost + draftPasses * draftCost);
        return new Result(new ArrayList<>(text.subList(prompt.size(), text.size())), targetPasses, draftPasses);
    }

    private static List<String> numbers(int count) {
        List<String> labels = new ArrayList<>();
        for (int i = 1; i <= count; i++) {
            labels.add(Integer.toString(i));
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Guess the target agrees with");
        t.legend("rejected", "Guess thrown away");
        t.legend("target", "The target's own token");
        List<String> prompt = new ArrayList<>();
        for (String word : input.get("prompt").asString().trim().split("\\s+")) {
            if (!word.isEmpty()) {
                prompt.add(word);
            }
        }
        int k = input.get("k").asInt();
        int limit = input.get("max_tokens").asInt();
        int targetCost = input.get("costs").get("target").asInt();
        int draftCost = input.get("costs").get("draft").asInt();
        TracedGrid rounds = t.table("rounds", List.of(), numbers(k + 1));
        TracedGrid output = t.table("output", List.of("token"), numbers(limit));
        TracedPlot chart = t.plot("target passes", List.of("plain decoding", "speculative"), "tokens written", "target passes");
        t.set("k", k);
        Result result = speculativeDecoding(
                input.get("target"), input.get("draft"), prompt, k, limit, targetCost, draftCost, rounds, output, chart, t);
        List<String> plain = plainDecoding(input.get("target"), prompt, limit);
        // Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
        int plainPasses = plain.size() + (plain.size() < limit ? 1 : 0);
        t.set("cost of plain decoding", plainPasses * targetCost);
        String same = result.text().equals(plain) ? "The same text as" : "A different text from";
        t.note(same + " plain decoding. Target passes: " + result.targetPasses() + " instead of " + plainPasses
                + ". Draft passes: " + result.draftPasses());
    }
}
