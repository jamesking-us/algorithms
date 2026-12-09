// Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
// takes a number one larger than any it can see, then waits until every thread with a smaller
// (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
// a number. A seeded scheduler interleaves the threads one atomic step at a time.
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class BakeryAlgorithm {
    private BakeryAlgorithm() {}

    private static final int CHOOSING = 0; // columns of the shared table
    private static final int NUMBER = 1;

    /** Where each thread is in its loop. */
    private enum At { OUTSIDE, READING, TAKING, CHOSEN, WAIT_CHOOSING, WAIT_NUMBER, INSIDE, DONE }

    private static final int MAX_STEPS = 400; // the scheduler stops here even if some thread has not finished

    /** The next thread from j on that is not thread i itself. */
    private static int after(int i, int j) {
        return j == i ? j + 1 : j;
    }

    /**
     * Does thread j, holding {@code other}, go before thread i, holding {@code mine}? Lower numbers
     * go first, and equal numbers are ordered by thread.
     */
    private static boolean goesFirst(int other, int j, int mine, int i) {
        return other != 0 && (other < mine || (other == mine && j < i));
    }

    /**
     * Run n threads that each enter the critical section {@code rounds} times. Return the most
     * threads that were ever inside it at once.
     */
    public static int simulate(int n, int rounds, long seed, boolean useChoosing, Tracer t) {
        List<String> names = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            names.add("T" + i);
        }
        TracedGrid shared = t.table("shared", names, List.of("choosing", "number"));
        TracedPlot chart = t.plot("critical section", List.of("threads inside"), "step", "threads");
        for (int i = 0; i < n; i++) {
            shared.set(i, CHOOSING, 0);
            shared.set(i, NUMBER, 0);
        }
        Prng prng = new Prng(seed);
        At[] at = new At[n];
        Arrays.fill(at, At.OUTSIDE);
        int[] j = new int[n]; // the thread each one is reading or waiting for
        int[] largest = new int[n]; // the largest number each has seen while choosing
        int[] entered = new int[n];
        int inside = 0;
        int most = 0;
        int running = -1;
        chart.add("threads inside", 0, 0);
        for (int step = 1; step <= MAX_STEPS; step++) {
            List<Integer> ready = new ArrayList<>();
            for (int k = 0; k < n; k++) {
                if (at[k] != At.DONE) {
                    ready.add(k);
                }
            }
            if (ready.isEmpty()) {
                break;
            }
            int i = ready.get(prng.nextInt(ready.size()));
            if (i != running) {
                running = i;
                t.set("running", names.get(i));
            }

            switch (at[i]) {
                case OUTSIDE -> { // the doorway: announce, then look at every number
                    markRow(shared, i, "active");
                    if (useChoosing) {
                        shared.set(i, CHOOSING, 1);
                    }
                    largest[i] = 0;
                    j[i] = after(i, 0);
                    at[i] = At.READING;
                }
                case READING -> {
                    int seen = shared.get(j[i], NUMBER);
                    largest[i] = Math.max(largest[i], seen);
                    j[i] = after(i, j[i] + 1);
                    if (j[i] == n) {
                        at[i] = At.TAKING;
                    }
                }
                case TAKING -> {
                    int number = largest[i] + 1;
                    shared.set(i, NUMBER, number);
                    for (int k = 0; k < n; k++) {
                        if (k != i && shared.value(k, NUMBER) == number) {
                            t.note(names.get(i) + " takes number " + number + ", the same as " + names.get(k)
                                    + ": a tie goes to the lower thread");
                        }
                    }
                    at[i] = At.CHOSEN;
                }
                case CHOSEN -> { // leave the doorway and start waiting for the others in turn
                    if (useChoosing) {
                        shared.set(i, CHOOSING, 0);
                    }
                    markRow(shared, i, "frontier");
                    j[i] = after(i, 0);
                    at[i] = useChoosing ? At.WAIT_CHOOSING : At.WAIT_NUMBER;
                }
                case WAIT_CHOOSING -> {
                    if (shared.get(j[i], CHOOSING) == 0) { // otherwise spin: j is still choosing
                        at[i] = At.WAIT_NUMBER;
                    }
                }
                case WAIT_NUMBER -> {
                    int other = shared.get(j[i], NUMBER);
                    if (!goesFirst(other, j[i], shared.value(i, NUMBER), i)) { // otherwise spin: j goes first
                        j[i] = after(i, j[i] + 1);
                        at[i] = useChoosing ? At.WAIT_CHOOSING : At.WAIT_NUMBER;
                        if (j[i] == n) { // nobody goes first: enter
                            at[i] = At.INSIDE;
                            markRow(shared, i, "path");
                            chart.add("threads inside", step, inside);
                            inside++;
                            chart.add("threads inside", step, inside);
                            most = Math.max(most, inside);
                            if (inside > 1) {
                                t.note(inside + " threads are in the critical section at once: mutual exclusion is broken");
                            }
                        }
                    }
                }
                case INSIDE -> { // leave the critical section
                    shared.set(i, NUMBER, 0);
                    chart.add("threads inside", step, inside);
                    inside--;
                    chart.add("threads inside", step, inside);
                    entered[i]++;
                    if (entered[i] == rounds) {
                        at[i] = At.DONE;
                        markRow(shared, i, "done");
                    } else {
                        at[i] = At.OUTSIDE;
                        markRow(shared, i, "idle");
                    }
                }
                case DONE -> { }
            }
        }
        t.set("most inside at once", most);
        return most;
    }

    private static void markRow(TracedGrid shared, int i, String state) {
        shared.mark(i, CHOOSING, state);
        shared.mark(i, NUMBER, state);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Choosing");
        t.legend("frontier", "Waiting");
        t.legend("path", "In critical section");
        t.legend("done", "Finished");
        simulate(input.get("threads").asInt(), input.get("rounds").asInt(), input.get("seed").asLong(),
                input.get("choosing").asBoolean(), t);
    }
}
