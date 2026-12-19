// Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
// written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
// the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
// is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
// and the evaluator is code that reports the first step that went wrong.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Reflexion {
    private Reflexion() {}

    public static final int RIGHT = 0, WRONG = 1; // the two ways to do a step
    public static final int NO_LESSON = -1;

    /** What the evaluator says: the step blamed (-1 for a pass) and the way to avoid there. */
    public record Verdict(int step, int avoid) {}

    /** How many episodes each way solved in the end. */
    public record Solved(int lessons, int blind) {}

    /**
     * The lessons kept between attempts, oldest first. A lesson says which way of doing one step to
     * avoid. A new lesson about a step replaces the old one, and when there are more than `capacity`
     * lessons (0 for no limit) the oldest is dropped.
     */
    public static final class Memory {
        private final int capacity;
        private final List<Integer> steps = new ArrayList<>(); // the step each lesson is about
        private final List<Integer> avoid = new ArrayList<>(); // the way it says to avoid
        private final List<Integer> rows = new ArrayList<>(); // where each lesson is shown

        public Memory(int capacity) {
            this.capacity = capacity;
        }

        public int size() {
            return steps.size();
        }

        /** Which way the memory says to avoid at this step, or NO_LESSON. */
        public int lessonFor(int step) {
            for (int k = 0; k < steps.size(); k++) {
                if (steps.get(k) == step) {
                    return avoid.get(k);
                }
            }
            return NO_LESSON;
        }

        /** Add a lesson. Return the rows of the lessons that had to go to make room for it. */
        public List<Integer> learn(int step, int way, int row) {
            List<Integer> dropped = new ArrayList<>();
            for (int k = 0; k < steps.size(); k++) {
                if (steps.get(k) == step) {
                    dropped.add(rows.get(k));
                    forget(k);
                    break;
                }
            }
            steps.add(step);
            avoid.add(way);
            rows.add(row);
            if (capacity > 0 && steps.size() > capacity) {
                dropped.add(rows.get(0));
                forget(0);
            }
            return dropped;
        }

        private void forget(int k) {
            steps.remove(k);
            avoid.remove(k);
            rows.remove(k);
        }
    }

    /**
     * The stand-in for the agent: at every step it takes the wrong way with the step's chance, unless a
     * lesson rules one of the two ways out, in which case it takes the other. `memory` may be null.
     */
    public static int[] scriptedAttempt(int[] pulls, Memory memory, Prng prng) {
        int[] choices = new int[pulls.length];
        for (int step = 0; step < pulls.length; step++) {
            boolean tempted = prng.nextInt(100) < pulls[step];
            int lesson = memory == null ? NO_LESSON : memory.lessonFor(step);
            if (lesson == WRONG) {
                choices[step] = RIGHT;
            } else if (lesson == RIGHT) {
                choices[step] = WRONG;
            } else {
                choices[step] = tempted ? WRONG : RIGHT;
            }
        }
        return choices;
    }

    /**
     * The evaluator: the first step done the wrong way, and the way to avoid there. With `error`
     * percent chance it blames a step that was done right instead.
     */
    public static Verdict evaluate(int[] choices, int error, Prng prng) {
        int first = -1;
        for (int step = 0; step < choices.length; step++) {
            if (choices[step] == WRONG) {
                first = step;
                break;
            }
        }
        if (first < 0) {
            return new Verdict(-1, RIGHT);
        }
        if (error > 0 && prng.nextInt(100) < error) {
            List<Integer> innocent = new ArrayList<>();
            for (int step = 0; step < choices.length; step++) {
                if (choices[step] == RIGHT) {
                    innocent.add(step);
                }
            }
            if (!innocent.isEmpty()) {
                return new Verdict(innocent.get(prng.nextInt(innocent.size())), RIGHT);
            }
        }
        return new Verdict(first, WRONG);
    }

    /** One run of the loop, untraced. Return the attempt that passed, or 0 if none did. */
    public static int episode(int[] pulls, boolean withLessons, int capacity, int error, int maxAttempts, Prng prng) {
        Memory memory = withLessons ? new Memory(capacity) : null;
        for (int attempt = 1; attempt <= maxAttempts; attempt++) {
            int[] choices = scriptedAttempt(pulls, memory, prng);
            Verdict v = evaluate(choices, error, prng);
            if (v.step() < 0) {
                return attempt;
            }
            if (memory != null) {
                memory.learn(v.step(), v.avoid(), 0);
            }
        }
        return 0;
    }

    private static String lessonText(List<String> names, List<String> pitfalls, int step, int avoid) {
        if (avoid == WRONG) {
            return names.get(step) + ": avoid \"" + pitfalls.get(step) + "\"";
        }
        return names.get(step) + ": do it another way";
    }

    /** The same loop as `episode`, shown attempt by attempt. */
    private static int showEpisode(List<String> names, List<String> pitfalls, int[] pulls, boolean withLessons,
            int capacity, int error, int maxAttempts, Prng prng, Tracer t) {
        TracedGrid attempts = t.table("attempts", List.of(), names);
        TracedGrid lessons = withLessons ? t.table("lessons", List.of(), List.of("attempt")) : null;
        Memory memory = withLessons ? new Memory(capacity) : null;
        for (int attempt = 1; attempt <= maxAttempts; attempt++) {
            t.set("attempt", attempt);
            int[] choices = scriptedAttempt(pulls, memory, prng);
            int row = attempts.addRow("attempt " + attempt);
            for (int step = 0; step < names.size(); step++) {
                attempts.setText(row, step, choices[step] == RIGHT ? "ok" : "bad");
                attempts.mark(row, step, choices[step] == RIGHT ? "done" : "target");
            }
            Verdict v = evaluate(choices, error, prng);
            if (v.step() < 0) {
                t.note("Attempt " + attempt + " passes: every step is done the right way");
                return attempt;
            }
            attempts.mark(row, v.step(), "pivot");
            if (memory == null || lessons == null) {
                continue;
            }
            int lessonRow = lessons.addRow(lessonText(names, pitfalls, v.step(), v.avoid()));
            lessons.set(lessonRow, 0, attempt);
            if (v.avoid() == RIGHT) {
                lessons.mark(lessonRow, 0, "path");
                t.note("The evaluator blames \"" + names.get(v.step())
                        + "\", which was done right. The lesson it leaves will push the next attempts into the pitfall "
                        + "there");
            }
            for (int dropped : memory.learn(v.step(), v.avoid(), lessonRow)) {
                lessons.mark(dropped, 0, "frontier");
            }
            t.set("lessons in memory", memory.size());
        }
        t.note("None of the " + maxAttempts + " attempts passes");
        return 0;
    }

    /**
     * Run many episodes both ways, each pair from the same random draws, and chart the share solved
     * within 1, 2, ... attempts.
     */
    private static Solved compare(int[] pulls, int capacity, int error, int maxAttempts, int episodes, Prng prng,
            TracedPlot chart) {
        int[] solvedLessons = new int[maxAttempts + 1]; // solvedLessons[k]: episodes that passed on attempt k
        int[] solvedBlind = new int[maxAttempts + 1];
        for (int e = 0; e < episodes; e++) {
            int seed = prng.nextInt(1000000000);
            solvedLessons[episode(pulls, true, capacity, error, maxAttempts, new Prng(seed))]++;
            solvedBlind[episode(pulls, false, capacity, error, maxAttempts, new Prng(seed))]++;
        }
        int withinLessons = 0;
        int withinBlind = 0;
        for (int k = 1; k <= maxAttempts; k++) {
            withinLessons += solvedLessons[k];
            withinBlind += solvedBlind[k];
            chart.add("with lessons", k, 100.0 * withinLessons / episodes);
            chart.add("blind retries", k, 100.0 * withinBlind / episodes);
        }
        return new Solved(withinLessons, withinBlind);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Done right");
        t.legend("target", "Pitfall");
        t.legend("pivot", "Blamed by the evaluator");
        t.legend("path", "Wrong lesson");
        t.legend("frontier", "No longer in memory");
        Json steps = input.get("steps");
        List<String> names = new ArrayList<>();
        List<String> pitfalls = new ArrayList<>();
        int[] pulls = new int[steps.size()];
        for (int i = 0; i < steps.size(); i++) {
            names.add(steps.get(i).get("name").asString());
            pitfalls.add(steps.get(i).get("pitfall").asString());
            pulls[i] = steps.get(i).get("pull").asInt();
        }
        boolean withLessons = input.get("mode").asString().equals("lessons");
        int capacity = input.get("capacity").asInt();
        int error = input.get("evaluator_error").asInt();
        int maxAttempts = input.get("max_attempts").asInt();
        int episodes = input.get("episodes").asInt();
        long seed = input.get("seed").asLong();
        showEpisode(names, pitfalls, pulls, withLessons, capacity, error, maxAttempts, new Prng(seed), t);
        TracedPlot chart = t.plot("solved within this many attempts", List.of("with lessons", "blind retries"),
                "attempts", "percent of episodes");
        Solved solved = compare(pulls, capacity, error, maxAttempts, episodes, new Prng(seed), chart);
        t.set("solved with lessons", solved.lessons() + " of " + episodes);
        t.set("solved by blind retries", solved.blind() + " of " + episodes);
        t.note("Over " + episodes + " episodes of up to " + maxAttempts + " attempts, the loop with lessons solves "
                + solved.lessons() + " and blind retries solve " + solved.blind()
                + ". Each pair of episodes starts from the same random draws");
    }
}
