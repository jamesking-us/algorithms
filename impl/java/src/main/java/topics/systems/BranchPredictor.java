// Branch predictors: guess whether each conditional branch will be taken before it is known, and count
// the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
// the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
// its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BranchPredictor {
    private static final int SLOTS = 4; // entries in a table: a branch at address pc uses entry pc mod 4
    private static final int ONE_BIT = 1, TWO_BIT = 2, HISTORY = 3; // rows of the predictors table; row 0 always says taken
    private static final List<String> NAMES = List.of("always taken", "one-bit", "two-bit", "history");
    private static final int MISSES = SLOTS; // the column of wrong guesses

    /** One executed branch: its address and whether it was taken. */
    public record Step(int pc, boolean taken) {}

    private final TracedGrid table;
    private int history; // the last two outcomes as a number: older outcome in the high bit, taken = 1
    private final int[] misses = {0, 0, 0, 0};

    public BranchPredictor(TracedGrid table) {
        this.table = table;
        for (int slot = 0; slot < SLOTS; slot++) {
            table.set(ONE_BIT, slot, 0); // "not taken last time"
            table.set(TWO_BIT, slot, 1); // weakly not taken
            table.set(HISTORY, slot, 1);
        }
        for (int row = 0; row < 4; row++) {
            table.set(row, MISSES, 0);
        }
    }

    /**
     * The branches a small program executes. Each round every branch runs once, in order. A branch with a pattern
     * such as "TTTN" (a loop of four trips) repeats it for ever; a branch with a percentage is taken at random that
     * often.
     */
    public static List<Step> branchTrace(List<Json> branches, int rounds, Prng prng) {
        List<Step> trace = new ArrayList<>();
        for (int r = 0; r < rounds; r++) {
            for (Json branch : branches) {
                boolean taken;
                if (branch.has("pattern")) {
                    String pattern = branch.get("pattern").asString();
                    taken = pattern.charAt(r % pattern.length()) == 'T';
                } else {
                    taken = prng.nextInt(100) < branch.get("percent").asInt();
                }
                trace.add(new Step(branch.get("pc").asInt(), taken));
            }
        }
        return trace;
    }

    /** A two-bit saturating counter after one more outcome: up for taken, down for not, staying within 0 to 3. */
    public static int counted(int counter, boolean taken) {
        if (taken) {
            return counter < 3 ? counter + 1 : 3;
        }
        return counter > 0 ? counter - 1 : 0;
    }

    /** Every predictor guesses the branch at {@code pc}, then learns the outcome. Returns the four guesses. */
    public boolean[] branch(int pc, boolean taken) {
        int slot = pc % SLOTS;
        int last = table.get(ONE_BIT, slot);
        int counter = table.get(TWO_BIT, slot);
        int byHistory = table.get(HISTORY, history);
        boolean[] guesses = {true, last == 1, counter >= 2, byHistory >= 2};
        for (int row = 0; row < 4; row++) {
            if (guesses[row] != taken) {
                misses[row]++;
                table.set(row, MISSES, misses[row]);
            }
        }
        if ((last == 1) != taken) {
            table.set(ONE_BIT, slot, taken ? 1 : 0);
        }
        if (counted(counter, taken) != counter) {
            table.set(TWO_BIT, slot, counted(counter, taken));
        }
        if (counted(byHistory, taken) != byHistory) {
            table.set(HISTORY, history, counted(byHistory, taken));
        }
        history = (history * 2 + (taken ? 1 : 0)) % SLOTS;
        return guesses;
    }

    /** How often the predictor of the given row has been wrong so far. */
    public int misses(int row) {
        return misses[row];
    }

    public static void run(Json input, Tracer t) {
        List<Step> trace = branchTrace(input.get("branches").asList(), input.get("rounds").asInt(),
                new Prng(input.get("seed").asLong()));
        StringBuilder letters = new StringBuilder();
        for (Step step : trace) {
            letters.append(step.taken() ? 'T' : 'N');
        }
        TracedText outcomes = t.text("outcomes", letters.toString());
        TracedGrid table = t.table("predictors", NAMES, List.of("0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"));
        TracedPlot chart = t.plot("accuracy", NAMES, "branches seen", "percent right");
        BranchPredictor predictors = new BranchPredictor(table);
        int shown = -1;
        for (int i = 0; i < trace.size(); i++) {
            int pc = trace.get(i).pc();
            boolean taken = trace.get(i).taken();
            outcomes.pointer("now", i);
            if (pc != shown) {
                shown = pc;
                t.set("branch", "address " + pc + ", entry " + pc % SLOTS);
            }
            predictors.branch(pc, taken);
            for (int row = 0; row < 4; row++) {
                chart.add(NAMES.get(row), i + 1, 100.0 * (i + 1 - predictors.misses(row)) / (i + 1));
            }
        }
        outcomes.pointer("now", -1);
        List<String> wrong = new ArrayList<>();
        for (int row = 0; row < 4; row++) {
            wrong.add(NAMES.get(row) + " " + predictors.misses(row));
        }
        t.note("Wrong guesses out of " + trace.size() + ": " + String.join(", ", wrong));
    }
}
