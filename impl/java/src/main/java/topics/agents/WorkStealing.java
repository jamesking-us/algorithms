// Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
// front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
// another worker at random and steals the task at the back of that worker's queue. The same workload is
// then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
// stand-ins: each takes its given number of time units and may spawn further tasks when it ends.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class WorkStealing {
    private WorkStealing() {}

    /**
     * A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner pushes
     * and takes at the other end. Slots count from the right-hand side of the row, so the front of the
     * queue is its left-most task.
     */
    public static final class Deque {
        private final TracedGrid table;
        private final int row;
        private final ArrayDeque<Integer> tasks = new ArrayDeque<>(); // back first
        private int back; // the slot of the task at the back
        int widest; // the most slots ever in use

        public Deque(TracedGrid table, int row) {
            this.table = table;
            this.row = row;
        }

        public boolean isEmpty() {
            return tasks.isEmpty();
        }

        private int column(int slot) {
            return table.cols() - 1 - slot;
        }

        public void pushFront(int task) {
            if (tasks.isEmpty()) {
                back = 0; // an empty queue starts again at the edge
            }
            int slot = back + tasks.size();
            tasks.addLast(task);
            widest = Math.max(widest, slot + 1);
            table.set(row, column(slot), task + 1);
        }

        public int takeFront() {
            int task = tasks.removeLast();
            table.clear(row, column(back + tasks.size()));
            return task;
        }

        public int stealBack() {
            table.get(row, column(back)); // the thief looks at the far end of the queue
            table.clear(row, column(back));
            back++;
            return tasks.removeFirst();
        }
    }

    /**
     * The tasks' durations, the tasks each spawns when it ends, each worker's tasks at the start (front
     * first), and the seed of the thieves' choices.
     */
    public record Workload(int[] durations, int[][] spawns, int[][] start, long seed) {}

    /** The finish time, the number of steals, and the most slots any queue needed. */
    public record Finished(int time, int steals, int widest) {}

    /**
     * Run every task. `mode` is "steal", "none" (a worker with an empty queue stays idle) or "shared"
     * (one queue for all, served in order). Time moves in units: in each, the idle workers look for work
     * in turn, then every busy worker works one unit.
     */
    public static Finished simulate(TracedGrid queues, TracedGrid timeline, Tracer t, Workload work, String mode,
            Prng prng) {
        int workers = work.start().length;
        List<Deque> deques = new ArrayList<>();
        for (int w = 0; w < workers; w++) {
            deques.add(new Deque(queues, w));
        }
        ArrayDeque<Integer> shared = new ArrayDeque<>();
        int left = 0; // tasks not finished yet
        for (int w = 0; w < workers; w++) {
            int[] tasks = work.start()[w];
            if (mode.equals("shared")) {
                for (int task : tasks) {
                    shared.addLast(task);
                }
            } else {
                for (int k = tasks.length - 1; k >= 0; k--) { // the first task of the list ends up at the front
                    deques.get(w).pushFront(tasks[k]);
                }
            }
            left += tasks.length;
        }
        int[] running = new int[workers];
        Arrays.fill(running, -1);
        int[] remaining = new int[workers];
        boolean[] stolen = new boolean[workers];
        int steals = 0;
        int misses = 0; // attempts to steal from a worker whose queue was empty
        int time = 0;
        while (left > 0) {
            t.set("time", time);
            for (int w = 0; w < workers; w++) {
                if (running[w] >= 0) {
                    continue;
                }
                int task = -1;
                stolen[w] = false;
                if (mode.equals("shared")) {
                    if (!shared.isEmpty()) {
                        task = shared.removeFirst();
                    }
                } else if (!deques.get(w).isEmpty()) {
                    task = deques.get(w).takeFront();
                } else if (mode.equals("steal") && workers > 1) {
                    int victim = prng.nextInt(workers - 1); // any worker but itself
                    if (victim >= w) {
                        victim++;
                    }
                    if (!deques.get(victim).isEmpty()) {
                        task = deques.get(victim).stealBack();
                        stolen[w] = true;
                        steals++;
                        t.set("steals", steals);
                    } else {
                        misses++;
                        t.set("failed steal attempts", misses);
                    }
                }
                if (task >= 0) {
                    running[w] = task;
                    remaining[w] = work.durations()[task];
                }
            }
            for (int w = 0; w < workers; w++) {
                int task = running[w];
                if (task < 0) {
                    continue;
                }
                timeline.set(w, time, task + 1);
                timeline.mark(w, time, stolen[w] ? "frontier" : "done");
                remaining[w]--;
                if (remaining[w] > 0) {
                    continue;
                }
                running[w] = -1;
                left--;
                for (int child : work.spawns()[task]) { // subtasks go to the front of the queue of the worker that made them
                    left++;
                    if (mode.equals("shared")) {
                        shared.addLast(child);
                    } else {
                        deques.get(w).pushFront(child);
                    }
                }
            }
            time++;
        }
        int widest = 0;
        for (Deque deque : deques) {
            widest = Math.max(widest, deque.widest);
        }
        return new Finished(time, steals, widest);
    }

    /**
     * The same simulation with nothing drawn, in tables large enough for any run: a queue never holds
     * more than every task, and some worker is busy in every time unit.
     */
    public static Finished dryRun(Workload work, String mode) {
        Tracer quiet = Tracer.none();
        List<String> workers = Collections.nCopies(work.start().length, "");
        int total = Arrays.stream(work.durations()).sum();
        return simulate(quiet.table("queues", workers, Collections.nCopies(work.durations().length, "")),
                quiet.table("timeline", workers, Collections.nCopies(total, "")), quiet, work, mode,
                new Prng(work.seed()));
    }

    private static int[][] lists(Json lists) {
        int[][] out = new int[lists.size()][];
        for (int k = 0; k < out.length; k++) {
            out[k] = lists.get(k).asIntArray();
        }
        return out;
    }

    private static List<String> numbered(String name, int count) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(name + (k + 1));
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Own task");
        t.legend("frontier", "Stolen task");
        t.legend("path", "This run");
        Workload work = new Workload(input.get("durations").asIntArray(), lists(input.get("spawns")),
                lists(input.get("queues")), input.get("seed").asLong());
        int workers = work.start().length;
        Finished sized = dryRun(work, "steal"); // how large the two tables must be
        TracedGrid queues = t.table("queues", numbered("queue ", workers), Collections.nCopies(sized.widest(), ""));
        List<String> units = new ArrayList<>();
        for (int s = 0; s < sized.time(); s++) {
            units.add(String.valueOf(s));
        }
        TracedGrid timeline = t.table("timeline", numbered("worker ", workers), units);
        t.set("steals", 0);
        t.set("failed steal attempts", 0);
        Finished stealing = simulate(queues, timeline, t, work, "steal", new Prng(work.seed()));
        TracedGrid compare =
                t.table("finish time", List.of("work stealing", "no stealing", "one shared queue"), List.of("time"));
        compare.set(0, 0, stealing.time());
        compare.mark(0, 0, "path");
        int alone = dryRun(work, "none").time();
        compare.set(1, 0, alone);
        int together = dryRun(work, "shared").time();
        compare.set(2, 0, together);
        t.note("With " + stealing.steals() + (stealing.steals() == 1 ? " steal" : " steals")
                + " the work is done at time " + stealing.time() + ". Without stealing it takes " + alone
                + "; one shared queue takes " + together
                + ", but every take from it is a point where the workers contend");
    }
}
