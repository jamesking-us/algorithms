// Property-based testing and shrinking: instead of hand-picked examples, state a property that must
// hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
// variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
// left is a small counterexample that shows the bug with nothing else in the way.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class PropertyBasedShrinking {
    private PropertyBasedShrinking() {}

    /** Meant to return the largest element. The loop stops one short, so it never looks at the last. */
    public static int largestSkippingLast(List<Integer> xs) {
        int best = xs.get(0);
        for (int i = 1; i < xs.size() - 1; i++) {
            if (xs.get(i) > best) {
                best = xs.get(i);
            }
        }
        return best;
    }

    /**
     * Meant to return the sum. It copies the list into a buffer with room for three numbers first, so
     * anything after the third is left out.
     */
    public static int sumOfFirstThree(List<Integer> xs) {
        List<Integer> buffer = xs.subList(0, Math.min(3, xs.size()));
        int total = 0;
        for (int x : buffer) {
            total += x;
        }
        return total;
    }

    /**
     * Meant to sort. It builds the answer by inserting each new value in place, and skips a value it
     * has already placed, so repeated values are lost.
     */
    public static List<Integer> sortDroppingRepeats(List<Integer> xs) {
        List<Integer> out = new ArrayList<>();
        for (int x : xs) {
            int at = 0;
            while (at < out.size() && out.get(at) < x) {
                at++;
            }
            if (at == out.size() || out.get(at) != x) {
                out.add(at, x);
            }
        }
        return out;
    }

    /** The property of each function under test. True if it holds for this input. */
    public static boolean holds(String function, List<Integer> xs) {
        if (function.equals("largest")) {
            int result = largestSkippingLast(xs);
            for (int x : xs) {
                if (result < x) {
                    return false; // the largest is at least every element
                }
            }
            return true;
        }
        if (function.equals("sum")) {
            List<Integer> reversed = new ArrayList<>(xs);
            Collections.reverse(reversed);
            return sumOfFirstThree(xs) == sumOfFirstThree(reversed); // a sum does not depend on the order
        }
        return sortDroppingRepeats(xs).size() == xs.size(); // sorting keeps every element
    }

    public static final class Search {
        private final String function;
        private final Tracer t;
        private final TracedGrid table;
        private final int verdict; // the column that says whether the property held
        private int tried = 0;
        private int lastFailing = -1; // the row of the latest candidate that failed

        public Search(String function, int width, Tracer t) {
            this.function = function;
            this.t = t;
            List<String> columns = new ArrayList<>();
            for (int c = 0; c < width; c++) {
                columns.add(String.valueOf(c));
            }
            columns.add("holds?");
            this.table = t.table("candidates", List.of(), columns);
            this.verdict = width;
        }

        public int tried() {
            return tried;
        }

        /** Mark the latest candidate that failed: nothing smaller was found. */
        public void markSmallest() {
            table.mark(lastFailing, verdict, "done");
        }

        /** Run the property on a candidate and add it to the table. Return true if the property FAILS. */
        public boolean fails(String label, List<Integer> xs) {
            tried++;
            int row = table.addRow(label);
            for (int c = 0; c < xs.size(); c++) {
                table.set(row, c, xs.get(c));
            }
            boolean ok = holds(function, xs);
            table.setText(row, verdict, ok ? "yes" : "no");
            table.mark(row, verdict, ok ? "visited" : "target");
            if (!ok) {
                lastFailing = row;
            }
            return !ok;
        }

        /** Try random lists until one breaks the property. Return it, or null if {@code tests} lists all pass. */
        public List<Integer> generate(int tests, int maxLength, int maxValue, Prng prng) {
            for (int test = 1; test <= tests; test++) {
                int length = 1 + prng.nextInt(maxLength);
                List<Integer> xs = new ArrayList<>();
                for (int k = 0; k < length; k++) {
                    xs.add(prng.nextInt(maxValue + 1));
                }
                if (fails("test " + test, xs)) {
                    return xs;
                }
            }
            return null;
        }

        /** Make a failing input smaller, one accepted step at a time, until no step keeps it failing. */
        public List<Integer> shrink(List<Integer> xs) {
            int step = 0;
            boolean improved = true;
            while (improved) {
                improved = false;
                int i = 0;
                while (i < xs.size() && xs.size() > 1) { // first try leaving each element out
                    step++;
                    List<Integer> candidate = new ArrayList<>(xs);
                    candidate.remove(i);
                    if (fails("drop " + step, candidate)) {
                        xs = candidate;
                        improved = true;
                        t.set("smallest failing", xs.toString());
                    } else {
                        i++;
                    }
                }
                for (i = 0; i < xs.size(); i++) { // then try halving each number, for as long as that keeps failing
                    while (xs.get(i) > 0) {
                        step++;
                        List<Integer> candidate = new ArrayList<>(xs);
                        candidate.set(i, xs.get(i) / 2);
                        if (!fails("halve " + step, candidate)) {
                            break;
                        }
                        xs = candidate;
                        improved = true;
                        t.set("smallest failing", xs.toString());
                    }
                }
            }
            return xs;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Fails: kept");
        t.legend("visited", "Holds: discarded");
        t.legend("done", "Smallest found");
        int maxLength = input.get("max_length").asInt();
        int tests = input.get("tests").asInt();
        Search search = new Search(input.get("function").asString(), maxLength, t);
        List<Integer> failing = search.generate(tests, maxLength, input.get("max_value").asInt(),
                new Prng(input.get("seed").asLong()));
        if (failing == null) {
            t.note("All " + tests + " random lists satisfy the property. That is no proof: "
                    + "the generator may never produce the input that breaks it");
            return;
        }
        t.set("smallest failing", failing.toString());
        t.note("Test " + search.tried() + " breaks the property with " + failing
                + ". Now shrink it: keep any smaller list that still fails");
        List<Integer> smallest = search.shrink(failing);
        search.markSmallest();
        t.note("No smaller variant of " + smallest + " fails: it is the counterexample to report, after "
                + search.tried() + " lists tried");
    }
}
