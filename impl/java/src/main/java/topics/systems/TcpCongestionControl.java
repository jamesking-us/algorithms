// TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
// flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
// congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
// segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
// again from one. A timeout means nothing got through: back to one segment and slow start.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TcpCongestionControl {
    private TcpCongestionControl() {}

    private static final int CWND = 0, SSTHRESH = 1; // the rows of the window table

    /**
     * Run for rtts round trips and return the window used in each. The path drops segments when more
     * than capacity are in flight; a timeout happens in the round trips listed in timeouts. variant is
     * "reno" or "tahoe".
     */
    public static List<Integer> congestionControl(int rtts, int ssthresh, int capacity, List<Integer> timeouts,
            String variant, Tracer t) {
        List<String> columns = new ArrayList<>();
        for (int r = 1; r <= rtts; r++) {
            columns.add(String.valueOf(r));
        }
        TracedGrid window = t.table("window", List.of("cwnd", "ssthresh"), columns);
        TracedPlot chart = t.plot("congestion window", List.of("cwnd", "ssthresh"), "round trip", "segments");
        int cwnd = 1;
        List<Integer> used = new ArrayList<>();
        int sent = 0;
        boolean avoiding = false; // in congestion avoidance rather than slow start
        for (int r = 1; r <= rtts; r++) {
            int column = r - 1;
            window.set(CWND, column, cwnd);
            window.set(SSTHRESH, column, ssthresh);
            chart.add("cwnd", r, cwnd);
            chart.add("ssthresh", r, ssthresh);
            used.add(cwnd);
            sent += cwnd;
            t.set("segments sent", sent);
            if (timeouts.contains(r)) {
                window.mark(CWND, column, "pivot");
                ssthresh = Math.max(cwnd / 2, 2);
                t.note("Timeout in round trip " + r + ": no acknowledgements came back. ssthresh = " + ssthresh
                        + ", and cwnd starts again from 1");
                cwnd = 1;
                avoiding = false;
            } else if (cwnd > capacity) {
                window.mark(CWND, column, "rejected");
                ssthresh = Math.max(cwnd / 2, 2);
                if (variant.equals("reno")) {
                    t.note(cwnd + " segments overflow the path: three duplicate acknowledgements. "
                            + "Fast recovery halves cwnd to ssthresh = " + ssthresh);
                    cwnd = ssthresh;
                    avoiding = true;
                } else {
                    t.note(cwnd + " segments overflow the path: three duplicate acknowledgements. "
                            + "ssthresh = " + ssthresh + ", and Tahoe starts again from 1");
                    cwnd = 1;
                    avoiding = false;
                }
            } else if (cwnd < ssthresh) {
                window.mark(CWND, column, "frontier");
                cwnd = Math.min(2 * cwnd, ssthresh); // every acknowledgement adds a segment: doubling
            } else {
                window.mark(CWND, column, "visited");
                if (!avoiding) {
                    t.note("cwnd has reached ssthresh = " + ssthresh + ": congestion avoidance adds one segment a round trip");
                    avoiding = true;
                }
                cwnd++;
            }
        }
        return used;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Slow start");
        t.legend("visited", "Congestion avoidance");
        t.legend("rejected", "Three duplicate acks");
        t.legend("pivot", "Timeout");
        List<Integer> timeouts = new ArrayList<>();
        for (Json r : input.get("timeouts").asList()) {
            timeouts.add(r.asInt());
        }
        congestionControl(input.get("rtts").asInt(), input.get("ssthresh").asInt(), input.get("capacity").asInt(),
                timeouts, input.get("variant").asString(), t);
    }
}
