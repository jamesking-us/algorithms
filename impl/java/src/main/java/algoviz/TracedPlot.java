package algoviz;

import java.util.List;

/** A line chart of numbers the algorithm produces as it runs. */
public final class TracedPlot {
    private final Tracer t;
    private final String id;

    TracedPlot(Tracer t, String id, List<String> series, String xLabel, String yLabel) {
        this.t = t;
        this.id = id;
        t.emit("plot.new", "id", id, "series", List.copyOf(series), "x_label", xLabel, "y_label", yLabel);
    }

    public void add(String series, double x, double y) {
        t.emit("plot.add", "id", id, "series", series, "x", x, "y", y);
    }
}
