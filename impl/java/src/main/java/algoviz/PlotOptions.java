package algoviz;

import java.util.ArrayList;
import java.util.List;

/**
 * Options for a chart (Tracer.plot): a logarithmic vertical axis, a fixed vertical range in
 * place of one fitted to the data, and series drawn as step functions.
 * {@code new PlotOptions().logY().yRange(1, 1000).steps("queue")}.
 */
public final class PlotOptions {
    boolean logY;
    Double yMin;
    Double yMax;
    final List<String> steps = new ArrayList<>();

    /** Draw the vertical axis on a logarithmic scale. */
    public PlotOptions logY() {
        logY = true;
        return this;
    }

    /** Fix the vertical axis to run from lo to hi instead of fitting it to the data. */
    public PlotOptions yRange(double lo, double hi) {
        yMin = lo;
        yMax = hi;
        return this;
    }

    /** Draw the named series as step functions. */
    public PlotOptions steps(String... names) {
        steps.addAll(List.of(names));
        return this;
    }
}
