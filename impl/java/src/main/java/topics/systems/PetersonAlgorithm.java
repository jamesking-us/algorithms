// Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
// raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
// while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
// The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
// then a seeded random choice.
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PetersonAlgorithm {
    private static final int TURN = 2; // rows 0 and 1 of the shared table are the flags

    /** The steps of each thread's loop. */
    private enum Step { RAISE, GIVE_TURN, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER }

    private static final String[] LINES = {
        "flag[me] = 1", "turn = other", "while flag[other]", "and turn == other", "critical section", "flag[me] = 0"
    };

    private static final int MAX_STEPS = 200; // the scheduler stops here even if a thread has not finished

    /** Peterson's order, and two broken variants: the turn given before the flag is raised, and no turn at all. */
    private static List<Step> programOf(String variant) {
        return switch (variant) {
            case "turn-first" -> List.of(Step.GIVE_TURN, Step.RAISE, Step.CHECK_FLAG, Step.CHECK_TURN, Step.CRITICAL,
                    Step.LOWER);
            case "flags-only" -> List.of(Step.RAISE, Step.CHECK_FLAG, Step.CRITICAL, Step.LOWER);
            default -> List.of(Step.RAISE, Step.GIVE_TURN, Step.CHECK_FLAG, Step.CHECK_TURN, Step.CRITICAL, Step.LOWER);
        };
    }

    private final List<Step> program;
    private final int rounds;
    private final Tracer t;
    private final TracedGrid shared;
    private final TracedGrid code;
    private final TracedPlot chart;
    private final int[] pc = new int[2]; // the position in the program of each thread's next step
    private final int[] done = new int[2]; // rounds finished
    private int inside;
    private int most;

    public PetersonAlgorithm(String variant, int rounds, Tracer t) {
        this.program = programOf(variant);
        this.rounds = rounds;
        this.t = t;
        this.shared = t.table("shared", List.of("flag[0]", "flag[1]", "turn"), List.of("value"));
        List<String> lines = new ArrayList<>();
        for (Step step : program) {
            lines.add(LINES[step.ordinal()]);
        }
        this.code = t.table("program", List.of("T0", "T1"), lines);
        this.chart = t.plot("critical section", List.of("threads inside"), "step", "threads");
        for (int row = 0; row < 3; row++) {
            shared.set(row, 0, 0);
        }
        for (int i = 0; i < 2; i++) {
            code.mark(i, 0, "active");
        }
        chart.add("threads inside", 0, 0);
    }

    private Step at(int i) {
        return program.get(pc[i]);
    }

    private Step next(int i) {
        return program.get(pc[i] + 1);
    }

    /** Move thread i's program counter to {@code step}, and show where it is. */
    private void go(int i, Step step) {
        code.mark(i, pc[i], "idle");
        pc[i] = program.indexOf(step);
        code.mark(i, pc[i], step == Step.CRITICAL ? "path" : "active");
    }

    /** Is every unfinished thread spinning on a flag that can no longer change? */
    private boolean stuck() {
        for (int i = 0; i < 2; i++) {
            if (done[i] < rounds
                    && (at(i) != Step.CHECK_FLAG || program.contains(Step.CHECK_TURN) || shared.value(1 - i, 0) == 0)) {
                return false;
            }
        }
        return true;
    }

    /** Thread i carries out its next step, which reads or writes one shared variable. */
    private void step(int i, int now) {
        int other = 1 - i;
        switch (at(i)) {
            case RAISE -> {
                shared.set(i, 0, 1);
                go(i, next(i));
            }
            case GIVE_TURN -> {
                shared.set(TURN, 0, other);
                go(i, next(i));
            }
            case CHECK_FLAG -> {
                if (shared.get(other, 0) == 0) {
                    enter(i, now); // the other thread does not want in
                } else if (program.contains(Step.CHECK_TURN)) {
                    go(i, Step.CHECK_TURN);
                }
                // otherwise spin on the flag
            }
            case CHECK_TURN -> {
                if (shared.get(TURN, 0) == other) {
                    go(i, Step.CHECK_FLAG); // the other thread has the turn: keep waiting
                } else {
                    enter(i, now);
                }
            }
            case CRITICAL -> { // leave the critical section
                chart.add("threads inside", now, inside);
                inside--;
                chart.add("threads inside", now, inside);
                go(i, Step.LOWER);
            }
            case LOWER -> {
                shared.set(i, 0, 0);
                done[i]++;
                if (done[i] == rounds) {
                    code.mark(i, pc[i], "done");
                } else {
                    go(i, program.get(0));
                }
            }
        }
    }

    private void enter(int i, int now) {
        go(i, Step.CRITICAL);
        chart.add("threads inside", now, inside);
        inside++;
        chart.add("threads inside", now, inside);
        most = Math.max(most, inside);
        if (inside > 1) {
            t.note("Both threads are in the critical section: mutual exclusion is broken");
        }
    }

    /**
     * Run the threads until both have finished their rounds. Return the most that were ever inside
     * the critical section at once.
     */
    public int simulate(String schedule, long seed) {
        Prng prng = new Prng(seed);
        int running = -1;
        for (int now = 1; now <= MAX_STEPS; now++) {
            if (done[0] == rounds && done[1] == rounds) {
                break;
            }
            if (stuck()) {
                t.note("Both flags are up and each thread waits for the other's to fall: they wait for ever");
                break;
            }
            int i = now <= schedule.length() ? schedule.charAt(now - 1) - '0' : prng.nextInt(2);
            if (done[i] == rounds) {
                i = 1 - i; // a finished thread has nothing left to run
            }
            if (i != running) {
                running = i;
                t.set("running", "T" + i);
            }
            step(i, now);
        }
        t.set("most inside at once", most);
        return most;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Next step");
        t.legend("path", "In critical section");
        t.legend("done", "Finished");
        PetersonAlgorithm peterson = new PetersonAlgorithm(input.get("variant").asString(), input.get("rounds").asInt(), t);
        peterson.simulate(input.get("schedule").asString(), input.get("seed").asLong());
    }
}
