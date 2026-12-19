package algoviz;

import java.util.ArrayList;
import java.util.List;

/** A line chart of numbers the algorithm produces as it runs. */
public final class TracedPlot {
    private final Tracer t;
    private final String id;

    TracedPlot(Tracer t, String id, List<String> series, String xLabel, String yLabel, PlotOptions options) {
        this.t = t;
        this.id = id;
        List<Object> fields = new ArrayList<>(List.of("id", id, "series", List.copyOf(series)));
        fields.add("x_label");
        fields.add(xLabel);
        fields.add("y_label");
        fields.add(yLabel);
        if (options != null) {
            if (options.logY) {
                fields.add("y_scale");
                fields.add("log");
            }
            if (options.yMin != null) {
                fields.add("y_min");
                fields.add(options.yMin);
                fields.add("y_max");
                fields.add(options.yMax);
            }
            if (!options.steps.isEmpty()) {
                for (String name : options.steps) {
                    if (!series.contains(name)) {
                        throw new IllegalArgumentException("no series named " + name);
                    }
                }
                List<String> styles = new ArrayList<>();
                for (String name : series) {
                    styles.add(options.steps.contains(name) ? "step" : "line");
                }
                fields.add("styles");
                fields.add(styles);
            }
        }
        t.emit("plot.new", fields.toArray());
    }

    public void add(String series, double x, double y) {
        t.emit("plot.add", "id", id, "series", series, "x", x, "y", y);
    }

    /**
     * Draw a named horizontal line at height y, such as a threshold or a target, replacing any
     * earlier one of that name.
     */
    public void reference(String name, double y) {
        t.emit("plot.reference", "id", id, "name", name, "y", y);
    }

    /** Remove the named horizontal line. */
    public void clearReference(String name) {
        t.emit("plot.reference", "id", id, "name", name, "y", null);
    }
}
