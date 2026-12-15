// Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
// concrete rules and reports the first failures, the generator repairs what the report names, and the
// two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
// generator is a stand-in for a model, with one fixed repair for each kind of rule.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EvaluatorOptimizer {
    private EvaluatorOptimizer() {}

    /**
     * One acceptance criterion. kind is "min", "max", "digit", "upper", "nospace", "ends" or "without"; n
     * is the length for "min" and "max", ch the character for "ends" and "without".
     */
    public record Rule(String kind, int n, String ch) {}

    /** Whether the evaluator accepted, and the rounds used. */
    public record Result(boolean accepted, int rounds) {}

    /** A rule in words, as a column heading. */
    public static String ruleName(Rule rule) {
        return switch (rule.kind()) {
            case "min" -> "length >= " + rule.n();
            case "max" -> "length <= " + rule.n();
            case "digit" -> "has a digit";
            case "upper" -> "starts with a capital";
            case "nospace" -> "no spaces";
            case "ends" -> "ends with " + rule.ch();
            default -> "no " + rule.ch(); // "without"
        };
    }

    /** Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer. */
    public static boolean passes(Rule rule, String text) {
        switch (rule.kind()) {
            case "min":
                return text.length() >= rule.n();
            case "max":
                return text.length() <= rule.n();
            case "digit":
                for (char ch : text.toCharArray()) {
                    if (ch >= '0' && ch <= '9') {
                        return true;
                    }
                }
                return false;
            case "upper":
                return text.length() > 0 && text.charAt(0) >= 'A' && text.charAt(0) <= 'Z';
            case "nospace":
                return text.indexOf(' ') < 0;
            case "ends":
                return text.length() > 0 && text.substring(text.length() - 1).equals(rule.ch());
            default: // "without"
                return !text.contains(rule.ch());
        }
    }

    /**
     * The stand-in for the generator: change the draft so that it satisfies the one rule named, with no
     * regard for any other rule.
     */
    public static void scriptedRepair(TracedText draft, Rule rule) {
        switch (rule.kind()) {
            case "min" -> {
                if (draft.size() < rule.n()) {
                    draft.append("x".repeat(rule.n() - draft.size()));
                }
            }
            case "max" -> {
                if (draft.size() > rule.n()) {
                    draft.remove(rule.n(), draft.size() - rule.n());
                }
            }
            case "digit" -> draft.append("7");
            case "upper" -> {
                if (draft.size() > 0 && draft.peek(0) >= 'a' && draft.peek(0) <= 'z') {
                    draft.set(0, (char) (draft.peek(0) - 32));
                } else {
                    draft.insert(0, "A");
                }
            }
            case "nospace" -> {
                for (int i = 0; i < draft.size(); i++) {
                    if (draft.peek(i) == ' ') {
                        draft.set(i, '-');
                    }
                }
            }
            case "ends" -> draft.append(rule.ch());
            default -> { // "without"
                for (int i = draft.size() - 1; i >= 0; i--) {
                    if (String.valueOf(draft.peek(i)).equals(rule.ch())) {
                        draft.remove(i);
                    }
                }
            }
        }
    }

    /**
     * Check the text against the first checked rules, in order, stopping at the limit-th failure. Return
     * the numbers of the rules that failed: the feedback.
     */
    public static List<Integer> evaluate(TracedGrid checks, int row, String text, List<Rule> rules, int checked, int limit) {
        List<Integer> failures = new ArrayList<>();
        for (int k = 0; k < checked; k++) {
            if (passes(rules.get(k), text)) {
                checks.setText(row, k, "ok");
                checks.mark(row, k, "done");
            } else {
                checks.setText(row, k, "no");
                checks.mark(row, k, "rejected");
                failures.add(k);
                if (failures.size() == limit) {
                    break;
                }
            }
        }
        return failures;
    }

    /**
     * Run the loop on the draft. The evaluator looks at the first checked rules only and reports at most
     * feedbackLimit failures a round.
     */
    public static Result refine(TracedText draft, TracedGrid checks, Tracer t, List<Rule> rules, int checked, int feedbackLimit,
            int maxRounds) {
        int rounds = 0;
        while (true) {
            rounds++;
            t.set("round", rounds);
            int row = checks.addRow("round " + rounds + ": " + draft);
            List<Integer> failures = evaluate(checks, row, draft.toString(), rules, checked, feedbackLimit);
            if (failures.isEmpty()) {
                return new Result(true, rounds);
            }
            if (rounds == maxRounds) {
                return new Result(false, rounds);
            }
            for (int k : failures) {
                scriptedRepair(draft, rules.get(k));
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Passes");
        t.legend("rejected", "Fails");
        List<Rule> rules = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Json rule : input.get("rules").asList()) {
            rules.add(new Rule(rule.get("kind").asString(), rule.get("n").asInt(), rule.get("ch").asString()));
            names.add(ruleName(rules.get(rules.size() - 1)));
        }
        int checked = input.get("checked").asInt();
        TracedText draft = t.text("draft", input.get("draft").asString());
        TracedGrid checks = t.table("checks", List.of(), names);
        Result result = refine(draft, checks, t, rules, checked, input.get("feedback_limit").asInt(),
                input.get("max_rounds").asInt());
        if (result.accepted()) {
            t.note("Round " + result.rounds() + ": the evaluator finds nothing wrong, and the loop ends with the draft accepted");
        } else {
            t.note("Round " + result.rounds() + " is the last one allowed: the loop stops with the draft still failing");
        }
        // An audit against every acceptance criterion, whatever the evaluator looked at.
        int row = checks.addRow("audit: " + draft);
        List<Integer> missed = evaluate(checks, row, draft.toString(), rules, rules.size(), rules.size());
        if (result.accepted() && !missed.isEmpty()) {
            t.note("The evaluator looked at only " + checked + " of the " + rules.size()
                    + " acceptance criteria: the draft it accepted fails " + missed.size() + " of the others");
        }
    }
}
