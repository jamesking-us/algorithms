// Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
// to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
// chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
// finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
// certain elements in a certain order.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DeltaDebugging {
    private DeltaDebugging() {}

    /**
     * Stand-in for running the program: it fails when the elements of `trigger` all occur in the input, in
     * that order, with anything in between.
     */
    public static boolean fails(List<String> candidate, List<String> trigger) {
        int matched = 0;
        for (String element : candidate) {
            if (matched < trigger.size() && element.equals(trigger.get(matched))) {
                matched++;
            }
        }
        return matched == trigger.size();
    }

    public static final class Reducer {
        private final List<String> elements;
        private final List<String> trigger;
        private final Tracer t;
        private final TracedGrid table;
        private final int verdict; // the column that says whether the program failed
        private int tests = 0;
        private final List<List<Integer>> passed = new ArrayList<>(); // the inputs already seen to pass, which need no second run
        private int smallest = -1; // the row of the smallest failing input so far

        public Reducer(List<String> elements, List<String> trigger, Tracer t) {
            this.elements = elements;
            this.trigger = trigger;
            this.t = t;
            List<String> columns = new ArrayList<>();
            for (int i = 0; i < elements.size(); i++) {
                columns.add(String.valueOf(i + 1));
            }
            columns.add("fails?");
            this.table = t.table("tests", List.of(), columns);
            this.verdict = elements.size();
        }

        public int tests() {
            return tests;
        }

        /** Mark the smallest failing input: the latest test that failed. */
        public void markSmallest(List<Integer> kept) {
            for (int i : kept) {
                table.mark(smallest, i, "done");
            }
            table.mark(smallest, verdict, "done");
        }

        /**
         * Run the program on the elements numbered in `kept`, a part of the `current` input, and add the test
         * to the table. Return true if the program still fails. An input that has passed before is not run
         * again.
         */
        public boolean test(String label, List<Integer> kept, List<Integer> current) {
            if (passed.contains(kept)) {
                return false;
            }
            int row = table.addRow(label);
            int at = 0;
            List<String> candidate = new ArrayList<>();
            for (int i : current) {
                if (at < kept.size() && kept.get(at) == i) {
                    table.setText(row, i, elements.get(i));
                    candidate.add(elements.get(i));
                    at++;
                } else {
                    table.mark(row, i, "rejected");
                }
            }
            boolean failed = fails(candidate, trigger);
            tests++;
            t.set("tests run", tests);
            table.setText(row, verdict, failed ? "yes" : "no");
            table.mark(row, verdict, failed ? "target" : "visited");
            if (failed) {
                smallest = row;
                t.set("smallest failing", kept.size());
            } else {
                passed.add(kept);
            }
            return failed;
        }

        /**
         * Reduce the input to elements that are all needed. Return their numbers; removing any one of them
         * makes the failure go away.
         */
        public List<Integer> ddmin() {
            List<Integer> current = new ArrayList<>();
            for (int i = 0; i < elements.size(); i++) {
                current.add(i);
            }
            int pieces = 2; // how many chunks the input is cut into
            while (current.size() >= 2) {
                int size = current.size();
                List<List<Integer>> chunks = new ArrayList<>();
                for (int k = 0; k < pieces; k++) {
                    chunks.add(new ArrayList<>(current.subList(k * size / pieces, (k + 1) * size / pieces)));
                }
                boolean reduced = false;
                for (int k = 0; k < pieces; k++) { // does one chunk fail alone?
                    if (test("only " + (k + 1) + " of " + pieces, chunks.get(k), current)) {
                        current = chunks.get(k);
                        pieces = 2;
                        reduced = true;
                        break;
                    }
                }
                if (!reduced && pieces > 2) { // does the input fail without one chunk? (With two chunks that is the other chunk.)
                    for (int k = 0; k < pieces; k++) {
                        List<Integer> rest = new ArrayList<>(current);
                        rest.removeAll(chunks.get(k));
                        if (test("drop " + (k + 1) + " of " + pieces, rest, current)) {
                            current = rest;
                            pieces--;
                            reduced = true;
                            break;
                        }
                    }
                }
                if (!reduced) {
                    if (pieces >= current.size()) {
                        break; // every chunk is one element, and none can go
                    }
                    pieces = Math.min(2 * pieces, current.size());
                }
            }
            return current;
        }
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Left out of this test");
        t.legend("target", "Still fails: keep this input");
        t.legend("visited", "Passes: put it back");
        t.legend("done", "Smallest failing input");
        List<String> elements = strings(input.get("elements"));
        Reducer reducer = new Reducer(elements, strings(input.get("trigger")), t);
        List<Integer> everything = new ArrayList<>();
        for (int i = 0; i < elements.size(); i++) {
            everything.add(i);
        }
        if (!reducer.test("input", everything, everything)) {
            t.note("The program passes on this input: there is no failure to reduce");
            return;
        }
        List<Integer> smallest = reducer.ddmin();
        reducer.markSmallest(smallest);
        t.note("Reduced from " + elements.size() + " elements to " + smallest.size()
                + ": the program passes if any one more is removed. That took " + reducer.tests() + " tests");
    }
}
