// A readers-writers lock: any number of readers may hold it together, but a writer holds it
// alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
// overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
// while a writer is waiting, so a stream of writers can starve the readers instead. The threads
// follow a script: each arrives at a given tick and holds the lock for a given number of ticks.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ReadersWriters {
    private static final int READING = 0; // rows of the lock table
    private static final int WRITING = 1;
    private static final int READERS_WAITING = 2;
    private static final int WRITERS_WAITING = 3;

    private enum State { ARRIVING, WAITING, HOLDING, FINISHED }

    private final String policy;
    private final List<String> names = new ArrayList<>();
    private final List<Boolean> writes = new ArrayList<>();
    private final List<Integer> arrive = new ArrayList<>();
    private final List<Integer> hold = new ArrayList<>();
    private final Tracer t;
    private final TracedGrid lock;
    private final TracedGrid timeline;
    private final int ticks;
    private final State[] state;
    private final int[] until; // the tick at which a holder lets go
    private final ArrayDeque<Integer> readers = new ArrayDeque<>(); // waiting readers, first come first
    private final ArrayDeque<Integer> writers = new ArrayDeque<>(); // waiting writers, first come first
    private final int[] counts = new int[4]; // what the lock table shows

    public ReadersWriters(String policy, Json threads, int ticks, Tracer t) {
        this.policy = policy;
        for (Json thread : threads.asList()) {
            names.add(thread.get(0).asString());
            writes.add(thread.get(1).asString().equals("write"));
            arrive.add(thread.get(2).asInt());
            hold.add(thread.get(3).asInt());
        }
        this.t = t;
        this.lock = t.table("lock", List.of("reading", "writing", "readers waiting", "writers waiting"), List.of("count"));
        List<String> labels = new ArrayList<>();
        for (int tick = 0; tick < ticks; tick++) {
            labels.add(Integer.toString(tick));
        }
        this.timeline = t.table("timeline", names, labels);
        this.ticks = ticks;
        this.state = new State[names.size()];
        Arrays.fill(state, State.ARRIVING);
        this.until = new int[names.size()];
        for (int row = 0; row < 4; row++) {
            lock.set(row, 0, 0);
        }
    }

    /** Show a new value in the lock table if it changed. */
    private void count(int row, int value) {
        if (counts[row] != value) {
            counts[row] = value;
            lock.set(row, 0, value);
        }
    }

    private void grant(int i, int now) {
        state[i] = State.HOLDING;
        until[i] = now + hold.get(i);
        if (writes.get(i)) {
            count(WRITING, 1);
        } else {
            count(READING, counts[READING] + 1);
        }
    }

    /** Let in whoever the policy allows. */
    private void admit(int now) {
        if (policy.equals("writers") && !writers.isEmpty()) {
            // A waiting writer goes next, and no new reader may pass it.
            if (lock.get(WRITING, 0) == 0 && lock.get(READING, 0) == 0) {
                grant(writers.poll(), now);
            }
            return;
        }
        if (!readers.isEmpty() && lock.get(WRITING, 0) == 0) {
            while (!readers.isEmpty()) { // readers share: all of them go in together
                grant(readers.poll(), now);
            }
        }
        if (!writers.isEmpty() && lock.get(WRITING, 0) == 0 && lock.get(READING, 0) == 0) {
            grant(writers.poll(), now);
        }
    }

    /** Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did. */
    public int[] simulate() {
        int n = names.size();
        int[] got = new int[n];
        Arrays.fill(got, -1);
        for (int now = 0; now < ticks; now++) {
            if (Arrays.stream(state).allMatch(s -> s == State.FINISHED)) {
                break;
            }
            t.set("tick", now);
            for (int i = 0; i < n; i++) { // holders whose time is up let go
                if (state[i] == State.HOLDING && until[i] == now) {
                    state[i] = State.FINISHED;
                    if (writes.get(i)) {
                        count(WRITING, 0);
                    } else {
                        count(READING, counts[READING] - 1);
                    }
                }
            }
            for (int i = 0; i < n; i++) { // new arrivals queue up
                if (state[i] == State.ARRIVING && arrive.get(i) == now) {
                    state[i] = State.WAITING;
                    (writes.get(i) ? writers : readers).add(i);
                }
            }
            count(READERS_WAITING, readers.size());
            count(WRITERS_WAITING, writers.size());
            admit(now);
            count(READERS_WAITING, readers.size());
            count(WRITERS_WAITING, writers.size());
            for (int i = 0; i < n; i++) { // this tick's column of the timeline
                if (state[i] == State.HOLDING) {
                    if (got[i] < 0) {
                        got[i] = now;
                    }
                    timeline.mark(i, now, writes.get(i) ? "target" : "done");
                } else if (state[i] == State.WAITING) {
                    timeline.mark(i, now, "frontier");
                }
            }
        }
        for (int i = 0; i < n; i++) {
            if (got[i] < 0 && state[i] == State.WAITING) {
                t.note(names.get(i) + " has waited since tick " + arrive.get(i) + " and never got the lock: it is starved");
            }
        }
        return got;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Reading");
        t.legend("target", "Writing");
        t.legend("frontier", "Waiting");
        new ReadersWriters(input.get("policy").asString(), input.get("threads"), input.get("ticks").asInt(), t).simulate();
    }
}
