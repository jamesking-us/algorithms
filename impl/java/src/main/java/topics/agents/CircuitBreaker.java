// Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
// counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
// after a cool-down it goes half-open and lets a single probe through, which closes it on success and
// opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
// failed call costs a fixed timeout.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CircuitBreaker {
    private CircuitBreaker() {}

    public enum State {
        CLOSED("closed"), OPEN("open"), HALF_OPEN("half-open");

        final String label;

        State(String label) {
            this.label = label;
        }
    }

    private static final int TOOL = 0, BREAKER = 1, CALL = 2, FAILURES = 3; // the rows of the timeline

    /**
     * A stand-in for calling a remote tool: it fails in every step the script marks as down, and
     * otherwise in `flake` percent of calls.
     */
    public static boolean flakyTool(int[] health, int step, int flake, Prng prng) {
        if (health[step] == 0) {
            return false;
        }
        if (flake > 0 && prng.nextInt(100) < flake) {
            return false;
        }
        return true;
    }

    public static final class Breaker {
        private final Tracer t;
        private final int threshold; // failures in a row that open the breaker
        private final int cooldown; // steps an open breaker waits before it lets a probe through
        State state = State.CLOSED;
        int failures; // in a row
        private int openedAt;

        public Breaker(Tracer t, int threshold, int cooldown) {
            this.t = t;
            this.threshold = threshold;
            this.cooldown = cooldown;
            t.set("breaker", State.CLOSED.label);
        }

        /** May a call go to the tool now? An open breaker turns half-open once the cool-down is over. */
        public boolean allows(int now) {
            if (state == State.OPEN && now - openedAt > cooldown) {
                move(State.HALF_OPEN);
            }
            return state != State.OPEN;
        }

        /** Take note of how a call that reached the tool ended. */
        public void record(boolean succeeded, int now) {
            if (succeeded) {
                failures = 0;
                if (state == State.HALF_OPEN) {
                    move(State.CLOSED);
                }
                return;
            }
            failures++;
            if (state == State.HALF_OPEN || failures >= threshold) {
                openedAt = now;
                move(State.OPEN);
            }
        }

        private void move(State state) {
            this.state = state;
            t.set("breaker", state.label);
        }
    }

    /**
     * What happened to each call ("ok", "fail", or "fast" for a call the breaker turned away), how many
     * calls reached the tool, how many of those failed, and the time spent waiting for failures.
     */
    public record Calls(List<String> outcomes, int reached, int failed, int waited) {}

    /** Make one call in every step, through the breaker if there is one. */
    public static Calls callTool(TracedGrid timeline, Tracer t, Breaker breaker, int[] health, int flake, int timeout,
            Prng prng) {
        List<String> outcomes = new ArrayList<>();
        int reached = 0;
        int failed = 0;
        int waited = 0;
        int failures = 0; // in a row, for the run without a breaker
        for (int step = 0; step < health.length; step++) {
            if (breaker != null) {
                boolean allowed = breaker.allows(step);
                State state = breaker.state;
                timeline.setText(BREAKER, step, state == State.CLOSED ? "C" : state == State.OPEN ? "O" : "H");
                if (state != State.CLOSED) {
                    timeline.mark(BREAKER, step, state == State.OPEN ? "frontier" : "active");
                }
                if (!allowed) {
                    outcomes.add("fast");
                    timeline.setText(CALL, step, "fast");
                    timeline.mark(CALL, step, "visited");
                    continue;
                }
            }
            boolean succeeded = flakyTool(health, step, flake, prng);
            reached++;
            t.set("calls that reached the tool", reached);
            if (succeeded) {
                failures = 0;
                outcomes.add("ok");
                timeline.setText(CALL, step, "ok");
                timeline.mark(CALL, step, "done");
            } else {
                failures++;
                failed++;
                waited += timeout;
                outcomes.add("fail");
                timeline.setText(CALL, step, "fail");
                timeline.mark(CALL, step, "rejected");
                t.set("time spent waiting", waited);
            }
            if (breaker != null) {
                breaker.record(succeeded, step);
                failures = breaker.failures;
            }
            timeline.set(FAILURES, step, failures);
        }
        return new Calls(outcomes, reached, failed, waited);
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Tool is down");
        t.legend("frontier", "Breaker open");
        t.legend("active", "Half-open: one probe");
        t.legend("done", "Served");
        t.legend("rejected", "Failed after a timeout");
        t.legend("visited", "Turned away at once");
        int[] health = input.get("health").asIntArray();
        int steps = health.length;
        int threshold = input.get("threshold").asInt();
        int timeout = input.get("timeout").asInt();
        List<String> columns = new ArrayList<>();
        for (int step = 0; step < steps; step++) {
            columns.add(String.valueOf(step));
        }
        TracedGrid timeline = t.table("calls", List.of("tool up", "breaker", "call", "failures in a row"), columns);
        for (int step = 0; step < steps; step++) {
            timeline.set(TOOL, step, health[step]);
            if (health[step] == 0) {
                timeline.mark(TOOL, step, "target");
            }
        }
        Breaker breaker = threshold > 0 ? new Breaker(t, threshold, input.get("cooldown").asInt()) : null;
        t.set("calls that reached the tool", 0);
        t.set("time spent waiting", 0);
        Calls calls = callTool(timeline, t, breaker, health, input.get("flake").asInt(), timeout,
                new Prng(input.get("seed").asLong()));
        if (breaker == null) {
            t.note("With no breaker all " + steps + " calls reached the tool: " + calls.failed()
                    + " failed, each after a timeout of " + timeout + ", " + calls.waited() + " in all");
        } else {
            t.note("The breaker turned away " + (steps - calls.reached()) + " of " + steps + " calls at once. "
                    + calls.reached() + " reached the tool and " + calls.failed() + " of those failed, costing "
                    + calls.waited() + " in timeouts");
        }
    }
}
