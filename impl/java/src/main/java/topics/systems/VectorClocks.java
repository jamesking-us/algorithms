// Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
// events, stamps the whole vector on every message, and on receiving a message takes the larger of
// each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
// exactly whether one happened before the other or the two are concurrent.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class VectorClocks {
    private VectorClocks() {}

    /** An event: "local" at a process, "send" from a process to other, or "receive" of message other. */
    public record Event(String kind, int process, int other) {}

    /** Events are named a, b, c, ... in the order they happen. */
    private static String name(int k) {
        return String.valueOf((char) ('a' + k));
    }

    /**
     * Run the events in order and return the table of each event's vector. Messages are numbered from
     * 0 in the order they were sent. Time runs to the right on the timeline; each process is a line,
     * the first at the top.
     */
    public static TracedGrid stamp(List<String> processes, List<Event> events, TracedPlane timeline, Tracer t) {
        int p = processes.size();
        int n = events.size();
        List<String> messageNames = new ArrayList<>();
        for (Event e : events) {
            if (e.kind().equals("send")) {
                messageNames.add("m" + (messageNames.size() + 1) + " " + processes.get(e.process()) + " to "
                        + processes.get(e.other()));
            }
        }
        List<String> eventNames = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            eventNames.add(name(k) + " at " + processes.get(events.get(k).process()));
        }
        TracedGrid clocks = t.table("clocks", processes, processes); // row q is process q's vector
        TracedGrid messages = t.table("messages", messageNames, processes);
        TracedGrid vectors = t.table("vectors", eventNames, processes);
        for (int q = 0; q < p; q++) {
            for (int r = 0; r < p; r++) {
                clocks.set(q, r, 0);
            }
            timeline.add(0, p - q, processes.get(q), "diamond");
            timeline.extend(processes.get(q), 0, p - q);
        }

        List<Integer> sentBy = new ArrayList<>(); // the event that sent each message
        for (int k = 0; k < n; k++) {
            String kind = events.get(k).kind();
            int q = events.get(k).process();
            if (kind.equals("receive")) {
                int m = events.get(k).other();
                for (int r = 0; r < p; r++) {
                    int stamp = messages.get(m, r);
                    int mine = clocks.get(q, r);
                    if (stamp > mine) {
                        clocks.set(q, r, stamp); // learn what the sender knew
                    }
                }
                for (int r = 0; r < p; r++) {
                    messages.mark(m, r, "done");
                }
            }
            int own = clocks.get(q, q);
            clocks.set(q, q, own + 1); // every event ticks the process's own entry
            for (int r = 0; r < p; r++) {
                vectors.set(k, r, clocks.value(q, r));
            }
            timeline.extend(processes.get(q), k + 1, p - q);
            timeline.add(k + 1, p - q, name(k), "dot");
            if (kind.equals("send")) {
                int m = sentBy.size();
                sentBy.add(k);
                for (int r = 0; r < p; r++) {
                    messages.set(m, r, clocks.value(q, r)); // the message carries the whole vector
                }
                for (int r = 0; r < p; r++) {
                    messages.mark(m, r, "frontier");
                }
            } else if (kind.equals("receive")) {
                int m = events.get(k).other();
                int sender = events.get(sentBy.get(m)).process();
                timeline.path("m" + (m + 1),
                        List.of(new double[] {sentBy.get(m) + 1, p - sender}, new double[] {k + 1, p - q}), false, "path");
            }
        }
        for (int q = 0; q < p; q++) {
            timeline.extend(processes.get(q), n + 1, p - q);
        }
        return vectors;
    }

    /**
     * Compare the vectors of events a and b entry by entry. Return -1 if a happened before b, 1 if b
     * happened before a, and 0 if they are concurrent (or the same event).
     */
    private static int compare(TracedGrid vectors, TracedPlane timeline, int p, int a, int b, Tracer t) {
        timeline.markAll(List.of(p + a, p + b), "active");
        int smaller = 0; // entries where a's vector is smaller
        int larger = 0; // entries where a's vector is larger
        for (int r = 0; r < p; r++) {
            int va = vectors.get(a, r);
            int vb = vectors.get(b, r);
            vectors.mark(b, r, "active");
            if (va < vb) {
                smaller++;
                vectors.mark(a, r, "target");
            } else if (va > vb) {
                larger++;
                vectors.mark(a, r, "rejected");
            } else {
                vectors.mark(a, r, "pivot");
            }
        }
        int result;
        if (smaller > 0 && larger == 0) {
            t.note("No entry of " + name(a) + " is larger and at least one is smaller: "
                    + name(a) + " happened before " + name(b));
            result = -1;
        } else if (larger > 0 && smaller == 0) {
            t.note("No entry of " + name(a) + " is smaller and at least one is larger: "
                    + name(b) + " happened before " + name(a));
            result = 1;
        } else {
            t.note(name(a) + " is smaller in one entry and larger in another: " + name(a) + " and " + name(b)
                    + " are concurrent");
            result = 0;
        }
        for (int r = 0; r < p; r++) {
            vectors.mark(a, r, "idle");
            vectors.mark(b, r, "idle");
        }
        timeline.markAll(List.of(p + a, p + b), "idle");
        return result;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "In flight");
        t.legend("done", "Delivered");
        t.legend("path", "Message");
        t.legend("active", "Compared");
        t.legend("target", "Smaller");
        t.legend("rejected", "Larger");
        t.legend("pivot", "Equal");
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
        TracedGrid vectors = stamp(processes, events, timeline, t);
        for (Json query : input.get("queries").asList()) {
            compare(vectors, timeline, p, query.get(0).asInt(), query.get(1).asInt(), t);
        }
    }
}
