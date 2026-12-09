package algoviz;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** A graph with nodes numbered from 0, built from the standard graph input shape. */
public final class TracedGraph {
    /** An edge as given in the input. */
    public record Edge(int u, int v, double weight) {}

    private final Tracer t;
    private final String id;
    private final boolean directed;
    private final List<String> labels = new ArrayList<>();
    private final List<List<Integer>> adj = new ArrayList<>();
    private final Map<Long, Double> weight = new HashMap<>();
    private final List<Edge> edges = new ArrayList<>();

    TracedGraph(Tracer t, String id, Json spec) {
        this.t = t;
        this.id = id;
        this.directed = spec.has("directed") && spec.get("directed").asBoolean();
        List<Object> nodes = new ArrayList<>();
        for (Json node : spec.get("nodes").asList()) {
            labels.add(node.get("label").asString());
            adj.add(new ArrayList<>());
            Map<String, Object> shown = new LinkedHashMap<>();
            shown.put("label", node.get("label"));
            shown.put("x", node.get("x"));
            shown.put("y", node.get("y"));
            nodes.add(shown);
        }
        List<Object> shownEdges = new ArrayList<>();
        for (Json edge : spec.get("edges").asList()) {
            int u = edge.get(0).asInt();
            int v = edge.get(1).asInt();
            double w = edge.size() > 2 ? edge.get(2).asDouble() : 1;
            edges.add(new Edge(u, v, w));
            adj.get(u).add(v);
            weight.put(key(u, v), w);
            if (!directed) {
                adj.get(v).add(u);
                weight.put(key(v, u), w);
            }
            shownEdges.add(List.of(u, v, w));
        }
        t.emit("graph.new", "id", id, "directed", directed, "nodes", nodes, "edges", shownEdges);
    }

    private static long key(int u, int v) {
        return ((long) u << 32) | v;
    }

    public int size() {
        return labels.size();
    }

    public boolean directed() {
        return directed;
    }

    public String label(int node) {
        return labels.get(node);
    }

    public double weight(int u, int v) {
        return weight.get(key(u, v));
    }

    /** All edges in input order, untraced. */
    public List<Edge> edges() {
        return List.copyOf(edges);
    }

    /** Each neighbour of u in input order, recording the edge inspection as it goes. */
    public Iterable<Integer> neighbors(int u) {
        List<Integer> list = adj.get(u);
        return () -> new Iterator<>() {
            private int index;

            @Override
            public boolean hasNext() {
                return index < list.size();
            }

            @Override
            public Integer next() {
                int v = list.get(index++);
                t.emit("graph.inspect", "id", id, "u", u, "v", v);
                return v;
            }
        };
    }

    /** Record that edge u-v is being examined, for algorithms that walk the edge list. */
    public void inspect(int u, int v) {
        t.emit("graph.inspect", "id", id, "u", u, "v", v);
    }

    public void markNode(int node, String state) {
        t.emit("graph.node", "id", id, "node", node, "state", state);
    }

    public void markEdge(int u, int v, String state) {
        t.emit("graph.edge", "id", id, "u", u, "v", v, "state", state);
    }

    /** Show a number beside a node. */
    public void setValue(int node, double value) {
        t.emit("graph.value", "id", id, "node", node, "value", value);
    }

    public void clearValue(int node) {
        t.emit("graph.value", "id", id, "node", node, "value", null);
    }

    /** Change the weight of edge u-v (both ways if undirected), as weight() and edges() see it. */
    public void setWeight(int u, int v, double w) {
        weight.put(key(u, v), w);
        if (!directed) {
            weight.put(key(v, u), w);
        }
        for (int k = 0; k < edges.size(); k++) {
            Edge e = edges.get(k);
            if ((e.u() == u && e.v() == v) || (!directed && e.u() == v && e.v() == u)) {
                edges.set(k, new Edge(e.u(), e.v(), w));
                break;
            }
        }
        t.emit("graph.weight", "id", id, "u", u, "v", v, "weight", w);
    }

    /** Show text such as "3/5" on edge u-v in place of its weight. Null clears it. */
    public void labelEdge(int u, int v, String text) {
        t.emit("graph.label", "id", id, "u", u, "v", v, "text", text);
    }
}
