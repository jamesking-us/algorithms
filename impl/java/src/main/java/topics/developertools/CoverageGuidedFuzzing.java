// Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
// watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
// in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
// having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
// of its input, with a bug behind the last one.
package topics.developertools;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CoverageGuidedFuzzing {
    private CoverageGuidedFuzzing() {}

    private static final int SHOWN = 5; // how many runs are shown in full before the trace skips to the ones that find something

    /** One check of the program under test: the bytes from `at` on must equal `text`. */
    public record Check(int at, String text) {}

    /** What a fuzzing session ends with: the runs made, the deepest check passed, and the corpus. */
    public record Outcome(int runs, int deepest, List<String> corpus) {}

    /**
     * The program under test. Each check compares some bytes of the input with a constant and is only
     * reached if the one before it passed. Return how many passed; all of them means the bug.
     */
    public static int checksPassed(String data, List<Check> checks) {
        int passed = 0;
        for (Check check : checks) {
            if (!data.startsWith(check.text(), check.at())) {
                break;
            }
            passed++;
        }
        return passed;
    }

    /**
     * Change the input in one place: one byte to a random value or, if there is a dictionary, half of the
     * time a whole dictionary word written over the bytes at a random position.
     */
    public static void mutate(TracedText trial, String alphabet, List<String> dictionary, Prng prng) {
        int at;
        if (!dictionary.isEmpty() && prng.nextInt(2) == 1) {
            String word = dictionary.get(prng.nextInt(dictionary.size()));
            at = prng.nextInt(trial.size() - word.length() + 1);
            trial.splice(at, word.length(), word);
        } else {
            at = prng.nextInt(trial.size());
            char value = alphabet.charAt(prng.nextInt(alphabet.length()));
            trial.set(at, value);
        }
        trial.mark(at, "active");
    }

    /**
     * Add an input to the table of the corpus: its bytes, with those that pass a check marked, and the run
     * that made it.
     */
    private static void showInCorpus(TracedGrid kept, String data, List<Check> checks, int execution, int passed) {
        int row = kept.addRow(String.valueOf(kept.rows() + 1));
        for (int i = 0; i < data.length(); i++) {
            kept.setText(row, i, String.valueOf(data.charAt(i)));
        }
        kept.set(row, data.length(), execution);
        for (Check check : checks.subList(0, passed)) {
            for (int i = check.at(); i < check.at() + check.text().length(); i++) {
                kept.mark(row, i, "done");
            }
        }
    }

    /**
     * Run the program on up to `budget` mutated inputs, stopping at the bug. Without guidance the corpus
     * never grows.
     */
    public static Outcome fuzz(String first, List<Check> checks, String alphabet, List<String> dictionary,
            boolean guided, int budget, Prng prng, TracedText trial, TracedGrid coverage, TracedGrid kept, Tracer t) {
        int size = first.length();
        List<String> corpus = new ArrayList<>();
        corpus.add(first);
        int deepest = checksPassed(first, checks);
        showInCorpus(kept, first, checks, 0, deepest);
        for (int branch = 0; branch <= deepest; branch++) {
            coverage.set(0, branch, 0);
            coverage.mark(0, branch, "done");
        }
        for (int execution = 1; execution <= budget; execution++) {
            if (deepest == checks.size()) {
                return new Outcome(execution - 1, deepest, corpus);
            }
            boolean skipping = execution > SHOWN;
            if (execution == SHOWN + 1) {
                t.note("Most runs reach nothing new and are thrown away. From here on only the runs that reach a "
                        + "new branch are shown");
            }
            if (skipping) {
                t.pause();
            }
            String parent = corpus.get(prng.nextInt(corpus.size()));
            trial.splice(0, size, parent);
            mutate(trial, alphabet, dictionary, prng);
            String child = trial.toString();
            int passed = checksPassed(child, checks);
            t.set("checks this run passed", passed);
            if (passed > deepest) { // this run reached a branch that no run before it did
                if (skipping) {
                    t.resume();
                    trial.splice(0, size, child); // show what the skipped steps arrived at
                    t.set("checks this run passed", passed);
                }
                t.set("runs", execution);
                for (int branch = deepest + 1; branch <= passed; branch++) {
                    coverage.set(0, branch, execution);
                    coverage.mark(0, branch, "done");
                }
                deepest = passed;
                if (guided) {
                    corpus.add(child);
                    showInCorpus(kept, child, checks, execution, passed);
                }
            }
            t.resume();
        }
        t.set("runs", budget);
        return new Outcome(budget, deepest, corpus);
    }

    /** A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several. */
    private static String describe(Check check) {
        if (check.text().length() == 1) {
            return "[" + check.at() + "]=" + check.text();
        }
        return "[" + check.at() + ".." + (check.at() + check.text().length() - 1) + "]=" + check.text();
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Check passed");
        t.legend("active", "Mutated");
        String first = input.get("first_input").asString();
        List<Check> checks = new ArrayList<>();
        for (Json check : input.get("checks").asList()) {
            checks.add(new Check(check.get("at").asInt(), check.get("text").asString()));
        }
        List<String> dictionary = new ArrayList<>();
        for (Json word : input.get("dictionary").asList()) {
            dictionary.add(word.asString());
        }
        boolean guided = input.get("guided").asBoolean();
        int budget = input.get("budget").asInt();
        TracedText trial = t.text("input", first);
        List<String> branches = new ArrayList<>();
        branches.add("start");
        for (Check check : checks) {
            branches.add(describe(check));
        }
        TracedGrid coverage = t.table("coverage", List.of("first reached by run"), branches);
        List<String> columns = new ArrayList<>();
        for (int i = 0; i < first.length(); i++) {
            columns.add("byte " + i);
        }
        columns.add("made by run");
        TracedGrid kept = t.table("corpus", List.of(), columns);
        Outcome found = fuzz(first, checks, input.get("alphabet").asString(), dictionary, guided, budget,
                new Prng(input.get("seed").asLong()), trial, coverage, kept, t);
        int deepest = found.deepest();
        int inputs = found.corpus().size();
        if (deepest == checks.size()) {
            t.note("Run " + found.runs() + " passes every check and reaches the bug. The corpus holds " + inputs
                    + " input" + (inputs > 1 ? "s" : ""));
        } else if (!guided) {
            t.note(budget + " runs, and check " + (deepest + 1) + " never passed. Without coverage feedback every "
                    + "run starts again from the first input, so a byte that was right is never kept");
        } else if (checks.get(deepest).text().length() > 1) {
            t.note(budget + " runs, and check " + (deepest + 1) + " never passed. It compares "
                    + checks.get(deepest).text().length()
                    + " bytes at once: getting one of them right reaches no new branch, so nothing is kept to build on");
        } else {
            t.note("The budget of " + budget + " runs is spent before check " + (deepest + 1) + " passed");
        }
    }
}
