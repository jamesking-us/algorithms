// Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
// philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
// for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
// Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
// most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.
package topics.systems;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher i's left
 * and fork i + 1 (mod n) on the right.
 */
public final class DiningPhilosophers {
    private enum At { THINKING, HUNGRY, HAS_FIRST, EATING, DONE }

    private static final int MAX_STEPS = 300; // the scheduler stops here even if some philosopher has not finished

    private final TracedGraph g;
    private final int n;
    private final String strategy;
    private final int meals;
    private final Prng prng;
    private final Tracer t;
    private final At[] at;
    private final int[] eaten;
    private final int[] holder; // who holds each fork, -1 if it is on the table
    private int seated; // for the waiter: how many philosophers are at the table

    public DiningPhilosophers(TracedGraph g, String strategy, int meals, long seed, Tracer t) {
        this.g = g;
        this.n = g.size() / 2;
        this.strategy = strategy;
        this.meals = meals;
        this.prng = new Prng(seed);
        this.t = t;
        this.at = new At[n];
        Arrays.fill(at, At.THINKING);
        this.eaten = new int[n];
        this.holder = new int[n];
        Arrays.fill(holder, -1);
        for (int i = 0; i < n; i++) {
            g.setValue(i, 0);
        }
    }

    /** The fork philosopher i picks up first, and the one second. */
    private int[] forks(int i) {
        int left = i;
        int right = (i + 1) % n;
        if (strategy.equals("ordered") && right < left) {
            return new int[] {right, left}; // always the lower-numbered fork first
        }
        return new int[] {left, right};
    }

    /** The fork philosopher i is waiting for, or -1. */
    private int wanted(int i) {
        int[] f = forks(i);
        return switch (at[i]) {
            case HUNGRY -> f[0];
            case HAS_FIRST -> f[1];
            default -> -1;
        };
    }

    private boolean canMove(int i) {
        if (at[i] == At.DONE) {
            return false;
        }
        if (at[i] == At.THINKING) {
            return !strategy.equals("waiter") || seated < n - 1;
        }
        int fork = wanted(i);
        return fork < 0 || holder[fork] < 0;
    }

    /**
     * Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the other, finish
     * eating and put both down.
     */
    private void step(int i) {
        int[] f = forks(i);
        int first = f[0];
        int second = f[1];
        if (at[i] == At.THINKING) {
            if (strategy.equals("waiter")) {
                seated++;
                t.set("seated", seated);
            }
            at[i] = At.HUNGRY;
            g.markNode(i, "frontier");
            g.markEdge(i, n + first, "active");
        } else if (at[i] == At.HUNGRY) {
            holder[first] = i;
            g.markEdge(i, n + first, "path");
            at[i] = At.HAS_FIRST;
            g.markEdge(i, n + second, "active");
        } else if (at[i] == At.HAS_FIRST) {
            holder[second] = i;
            g.markEdge(i, n + second, "path");
            at[i] = At.EATING;
            g.markNode(i, "done");
        } else { // eating: finish, and put both forks down
            holder[first] = -1;
            holder[second] = -1;
            g.markEdge(i, n + first, "idle");
            g.markEdge(i, n + second, "idle");
            eaten[i]++;
            g.setValue(i, eaten[i]);
            if (strategy.equals("waiter")) {
                seated--;
                t.set("seated", seated);
            }
            at[i] = eaten[i] == meals ? At.DONE : At.THINKING;
            g.markNode(i, at[i] == At.DONE ? "visited" : "idle");
        }
    }

    /** Run until everyone has eaten their meals. Return false if they deadlock. */
    public boolean dine() {
        for (int s = 0; s < MAX_STEPS; s++) {
            List<Integer> hungry = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                if (at[i] != At.DONE) {
                    hungry.add(i);
                }
            }
            if (hungry.isEmpty()) {
                t.note("Every philosopher has eaten " + meals + " times");
                return true;
            }
            List<Integer> ready = new ArrayList<>();
            for (int i : hungry) {
                if (canMove(i)) {
                    ready.add(i);
                }
            }
            if (ready.isEmpty()) {
                deadlock(hungry);
                return false;
            }
            step(ready.get(prng.nextInt(ready.size())));
        }
        return true;
    }

    /** Nobody can move: mark the forks everyone is waiting for. */
    private void deadlock(List<Integer> hungry) {
        for (int i : hungry) {
            int fork = wanted(i);
            if (fork >= 0) {
                g.markEdge(i, n + fork, "pivot");
            }
        }
        t.note("Deadlock: every philosopher holds one fork and waits for a fork another one holds");
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Hungry");
        t.legend("done", "Eating");
        t.legend("visited", "Finished");
        t.legend("active", "Reaching for");
        t.legend("path", "Holding");
        t.legend("pivot", "Waiting for ever");
        DiningPhilosophers table = new DiningPhilosophers(t.graph("table", input.get("table")),
                input.get("strategy").asString(), input.get("meals").asInt(), input.get("seed").asLong(), t);
        table.dine();
    }
}
