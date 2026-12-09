// Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
// the counter on every message it sends, and on receiving a message sets the counter past both its
// own value and the stamp. If one event happened before another, its clock is smaller; the converse
// does not hold, and the queries at the end show why.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.Deque;
import java.util.List;

public final class LamportClocks {
    private LamportClocks() {}

    private static final int CLOCK = 0; // the column of the clocks table
    private static final int STAMP = 0; // the column of the messages table

    /** An event: "local" at a process, "send" from a process to other, or "receive" of message other. */
    public record Event(String kind, int process, int other) {}

    /** Events are named a, b, c, ... in the order they happen. */
    private static String name(int k) {
        return String.valueOf((char) ('a' + k));
    }

    /**
     * Run the events in order and return the clock value of each. Messages are numbered from 0 in the
     * order they were sent. Time runs to the right on the timeline; each process is a line, the first
     * at the top. Point q is the name of process q, and point p + k is event k.
     */
    public static int[] lamport(List<String> processes, List<Event> events, TracedPlane timeline, Tracer t) {
        int p = processes.size();
        int n = events.size();
        List<String> messageNames = new ArrayList<>();
        for (Event e : events) {
            if (e.kind().equals("send")) {
                messageNames.add("m" + (messageNames.size() + 1) + " " + processes.get(e.process()) + " to "
                        + processes.get(e.other()));
            }
        }
        TracedGrid clocks = t.table("clocks", processes, List.of("clock"));
        TracedGrid messages = t.table("messages", messageNames, List.of("stamp"));
        for (int q = 0; q < p; q++) {
            clocks.set(q, CLOCK, 0);
            timeline.add(0, p - q, processes.get(q), "diamond");
            timeline.extend(processes.get(q), 0, p - q);
        }

        int[] clockOf = new int[n];
        List<Integer> sentBy = new ArrayList<>(); // the event that sent each message
        for (int k = 0; k < n; k++) {
            String kind = events.get(k).kind();
            int q = events.get(k).process();
            int clock;
            if (kind.equals("receive")) {
                int m = events.get(k).other();
                int stamp = messages.get(m, STAMP);
                int local = clocks.get(q, CLOCK);
                clock = Math.max(local, stamp) + 1; // jump past everything the sender had seen
            } else {
                clock = clocks.get(q, CLOCK) + 1; // a local event or a send: just tick
            }
            clocks.set(q, CLOCK, clock);
            clockOf[k] = clock;
            timeline.extend(processes.get(q), k + 1, p - q);
            timeline.add(k + 1, p - q, name(k) + ":" + clock, "dot");
            if (kind.equals("send")) {
                int m = sentBy.size();
                sentBy.add(k);
                messages.set(m, STAMP, clock); // the message carries the sender's clock
                messages.mark(m, STAMP, "frontier");
            } else if (kind.equals("receive")) {
                int m = events.get(k).other();
                int sender = events.get(sentBy.get(m)).process();
                timeline.path("m" + (m + 1),
                        List.of(new double[] {sentBy.get(m) + 1, p - sender}, new double[] {k + 1, p - q}), false, "path");
                messages.mark(m, STAMP, "done");
            }
        }
        for (int q = 0; q < p; q++) {
            timeline.extend(processes.get(q), n + 1, p - q);
        }
        return clockOf;
    }

    /**
     * The events that happened before event k, in order: those reached by walking back along each
     * process's line and from every receive to its send.
     */
    public static List<Integer> happenedBefore(int p, List<Event> events, int k) {
        int n = events.size();
        List<Integer> sentBy = new ArrayList<>();
        int[] previous = new int[n]; // the event before on the same process
        int[] last = new int[p];
        Arrays.fill(last, -1);
        for (int e = 0; e < n; e++) {
            if (events.get(e).kind().equals("send")) {
                sentBy.add(e);
            }
            previous[e] = last[events.get(e).process()];
            last[events.get(e).process()] = e;
        }
        boolean[] seen = new boolean[n];
        Deque<Integer> stack = new ArrayDeque<>();
        stack.push(k);
        while (!stack.isEmpty()) {
            int e = stack.pop();
            List<Integer> before = new ArrayList<>(List.of(previous[e]));
            if (events.get(e).kind().equals("receive")) {
                before.add(sentBy.get(events.get(e).other()));
            }
            for (int b : before) {
                if (b >= 0 && !seen[b]) {
                    seen[b] = true;
                    stack.push(b);
                }
            }
        }
        List<Integer> past = new ArrayList<>();
        for (int e = 0; e < n; e++) {
            if (seen[e]) {
                past.add(e);
            }
        }
        return past;
    }

    /**
     * Show everything that happened before event b, then say whether event a (earlier in the run) is
     * among it. Return whether a happened before b.
     */
    private static boolean compare(TracedPlane timeline, int p, List<Event> events, int[] clockOf, int a, int b, Tracer t) {
        List<Integer> past = happenedBefore(p, events, b);
        if (!past.isEmpty()) {
            timeline.markAll(past.stream().map(e -> p + e).toList(), "visited");
        }
        timeline.mark(p + b, "target");
        timeline.mark(p + a, "pivot");
        boolean before = past.contains(a);
        int ca = clockOf[a];
        int cb = clockOf[b];
        if (before) {
            t.note(name(a) + " happened before " + name(b) + ", so its clock is smaller: " + ca + " < " + cb);
        } else if (ca < cb) {
            t.note(name(a) + " and " + name(b) + " are concurrent: no chain of messages joins them, yet " + ca + " < " + cb
                    + ". A smaller clock does not mean happened before");
        } else {
            t.note(name(a) + " and " + name(b) + " are concurrent, and " + ca + " >= " + cb + " alone proves that "
                    + name(a) + " did not happen before " + name(b));
        }
        List<Integer> shown = new ArrayList<>(past);
        shown.add(b);
        if (!before) {
            shown.add(a);
        }
        Collections.sort(shown);
        timeline.markAll(shown.stream().map(e -> p + e).toList(), "idle");
        return before;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "In flight");
        t.legend("done", "Delivered");
        t.legend("path", "Message");
        t.legend("visited", "Happened before");
        t.legend("pivot", "First event");
        t.legend("target", "Second event");
        List<String> processes = new ArrayList<>();
        for (Json process : input.get("processes").asList()) {
            processes.add(process.asString());
        }
        List<Event> events = new ArrayList<>();
        for (Json e : input.get("events").asList()) {
            events.add(new Event(e.get(0).asString(), e.get(1).asInt(), e.size() > 2 ? e.get(2).asInt() : -1));
        }
        int p = processes.size();
        TracedPlane timeline = t.plane("timeline", Json.parse("{\"x_min\": 0, \"x_max\": " + (events.size() + 1)
                + ", \"y_min\": 0, \"y_max\": " + (p + 1) + ", \"x_label\": \"time\"}"));
        int[] clockOf = lamport(processes, events, timeline, t);
        for (Json query : input.get("queries").asList()) {
            compare(timeline, p, events, clockOf, query.get(0).asInt(), query.get(1).asInt(), t);
        }
    }
}
