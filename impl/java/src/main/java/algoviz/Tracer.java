package algoviz;

import java.io.IOException;
import java.io.UncheckedIOException;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Writes trace events (spec/trace-v1.md) to a stream. Algorithms never build events by
 * hand: they use the traced structures created by {@link #array}, {@link #graph},
 * {@link #queue}, {@link #stack} and {@link #priorityQueue}, which behave like ordinary containers and record what
 * is done to them. {@link #none()} records nothing.
 */
public final class Tracer {
    private static final StackWalker WALKER = StackWalker.getInstance();
    private final Appendable out;
    private boolean paused;

    public Tracer(Appendable out) {
        this.out = out;
    }

    public static Tracer none() {
        return new Tracer(null);
    }

    public boolean enabled() {
        return out != null;
    }

    /** Show a caption. */
    public void note(String text) {
        emit("note", "text", text);
    }

    /** Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive". */
    public void legend(String state, String name) {
        emit("legend", "state", state, "name", name);
    }

    /** Show a named variable. A null value removes it. */
    public void set(String name, Object value) {
        emit("var", "name", name, "value", value);
    }

    /** Push a frame on the displayed call stack. Arguments alternate name, value. */
    public void enter(String name, Object... args) {
        if (out == null) {
            return;
        }
        emit("call", "name", name, "args", pairs(args));
    }

    /** Pop the top frame of the displayed call stack. */
    public void exit() {
        emit("return");
    }

    public TracedArray array(String id, Json values) {
        return new TracedArray(this, id, values.asIntArray(), "bars");
    }

    public TracedArray array(String id, int[] values) {
        return new TracedArray(this, id, values.clone(), "bars");
    }

    /** An array. Layout "heap" also draws it as the binary tree a heap stores in it. */
    public TracedArray array(String id, Json values, String layout) {
        return new TracedArray(this, id, values.asIntArray(), layout);
    }

    public TracedArray array(String id, int[] values, String layout) {
        return new TracedArray(this, id, values.clone(), layout);
    }

    /** An array whose elements carry short names, drawn under the bars in place of the index. */
    public TracedArray labelledArray(String id, int[] values, List<String> labels) {
        return new TracedArray(this, id, values.clone(), labels);
    }

    public TracedGraph graph(String id, Json spec) {
        return new TracedGraph(this, id, spec, null);
    }

    /** A graph drawn in layers: {@code layout} "layers" (left to right) or "layers-down" (top to bottom). */
    public TracedGraph graph(String id, Json spec, String layout) {
        return new TracedGraph(this, id, spec, layout);
    }

    /** A graph with no nodes yet, to be grown with addNode and addEdge. */
    public TracedGraph emptyGraph(String id, boolean directed) {
        return emptyGraph(id, directed, null);
    }

    /** A graph with no nodes yet, drawn with the given layout (or null for the usual one). */
    public TracedGraph emptyGraph(String id, boolean directed, String layout) {
        return new TracedGraph(this, id, Json.parse("{\"directed\":" + directed + ",\"nodes\":[],\"edges\":[]}"), layout);
    }

    /** A grid from the standard input shape: a map ("cells") or a table ("values"). */
    public TracedGrid grid(String id, Json spec) {
        return new TracedGrid(this, id, spec);
    }

    /** An empty table with one row and one column per label. */
    public TracedGrid table(String id, List<String> rowLabels, List<String> colLabels) {
        return new TracedGrid(this, id, rowLabels, colLabels);
    }

    /** A hash table of {@code count} empty buckets. */
    public TracedBuckets buckets(String id, int count) {
        return new TracedBuckets(this, id, count, null);
    }

    /** Buckets headed by {@code labels} rather than 0, 1, 2, ... */
    public TracedBuckets buckets(String id, int count, List<String> labels) {
        return new TracedBuckets(this, id, count, labels);
    }

    /** A pool of linked nodes drawn as a "list" or as a "tree". */
    public TracedNodes nodes(String id, String layout) {
        return new TracedNodes(this, id, layout);
    }

    /** Points in two dimensions. {@code spec} gives x_min, x_max, y_min and y_max. */
    public TracedPlane plane(String id, Json spec) {
        return new TracedPlane(this, id, spec);
    }

    /** Pegs with discs of sizes 1 to {@code discs} stacked on the first, largest at the bottom. */
    public TracedPegs pegs(String id, List<String> names, int discs) {
        return new TracedPegs(this, id, names, discs);
    }

    /** A string, drawn as a row of character tiles. */
    public TracedText text(String id, String text) {
        return new TracedText(this, id, text);
    }

    /** A line chart with the named series. A label may be null. */
    public TracedPlot plot(String id, List<String> series, String xLabel, String yLabel) {
        return new TracedPlot(this, id, series, xLabel, yLabel, null);
    }

    /** A line chart with options: a logarithmic or fixed vertical axis, series drawn as steps. */
    public TracedPlot plot(String id, List<String> series, String xLabel, String yLabel, PlotOptions options) {
        return new TracedPlot(this, id, series, xLabel, yLabel, options);
    }

    /** A picture of a layered neural network. Input and output names may be null. */
    public TracedNet net(String id, int[] layers, List<String> inputs, List<String> outputs) {
        return new TracedNet(this, id, layers, inputs, outputs);
    }

    /** Stop recording until {@link #resume}. The algorithm runs on; its steps are just not shown. */
    public void pause() {
        paused = true;
    }

    public void resume() {
        paused = false;
    }

    public TracedQueue queue(String id) {
        return new TracedQueue(this, id, null);
    }

    /** A queue whose values are node numbers of the graph with id {@code of}. */
    public TracedQueue queue(String id, String of) {
        return new TracedQueue(this, id, of);
    }

    public TracedStack stack(String id) {
        return new TracedStack(this, id, null);
    }

    /** A stack of short strings, such as operators or brackets. */
    public TracedSymbolStack symbolStack(String id) {
        return new TracedSymbolStack(this, id);
    }

    /** A stack whose values are node numbers of the graph with id {@code of}. */
    public TracedStack stack(String id, String of) {
        return new TracedStack(this, id, of);
    }

    public TracedPriorityQueue priorityQueue(String id) {
        return new TracedPriorityQueue(this, id, null);
    }

    /** A priority queue whose values are node numbers of the graph with id {@code of}. */
    public TracedPriorityQueue priorityQueue(String id, String of) {
        return new TracedPriorityQueue(this, id, of);
    }

    public TracedList list(String id) {
        return new TracedList(this, id, null);
    }

    /** A list whose values are node numbers of the graph with id {@code of}. */
    /** A queue of short strings, such as process names or words. */
    public TracedSymbolQueue symbolQueue(String id) {
        return new TracedSymbolQueue(this, id);
    }

    /** A growing list of short strings. */
    public TracedSymbolList symbolList(String id) {
        return new TracedSymbolList(this, id);
    }

    /** A priority queue of short strings. Ties go to the string that comes first by character code. */
    public TracedSymbolPriorityQueue symbolPriorityQueue(String id) {
        return new TracedSymbolPriorityQueue(this, id);
    }

    public TracedList list(String id, String of) {
        return new TracedList(this, id, of);
    }

    public void header(String topic, String input) {
        if (out != null) {
            write(pairs("trace", 1, "topic", topic, "input", input, "lang", "java"));
        }
    }

    /** Record an event. Fields alternate name, value. */
    public void emit(String op, Object... fields) {
        if (out == null || paused) {
            return;
        }
        Map<String, Object> event = new LinkedHashMap<>();
        event.put("op", op);
        event.putAll(pairs(fields));
        event.put("line", callerLine());
        write(event);
    }

    private static Map<String, Object> pairs(Object... keyValues) {
        Map<String, Object> map = new LinkedHashMap<>();
        for (int k = 0; k < keyValues.length; k += 2) {
            map.put((String) keyValues[k], keyValues[k + 1]);
        }
        return map;
    }

    private void write(Map<String, Object> object) {
        StringBuilder json = new StringBuilder();
        Json.write(json, object);
        try {
            out.append(json.append('\n'));
        } catch (IOException e) {
            throw new UncheckedIOException(e);
        }
    }

    /** Line number of the nearest caller outside this library. */
    private static int callerLine() {
        return WALKER.walk(frames -> frames
                .filter(frame -> !frame.getClassName().startsWith("algoviz."))
                .findFirst()
                .map(StackWalker.StackFrame::getLineNumber)
                .orElse(0));
    }
}
