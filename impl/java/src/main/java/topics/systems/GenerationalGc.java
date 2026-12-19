// Generational garbage collection: most objects die young, so new objects go into a small nursery
// that is collected often and cheaply. A minor collection traces only the young objects, starting from
// the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
// object that survives a second time into the old generation, which a minor collection never examines.
// The remembered set lists the old objects that point to young ones: the write barrier adds an old
// object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
// young object reachable only from an old one is freed while still in use.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedSymbolList;
import algoviz.TracedSymbolQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

public final class GenerationalGc {
    private static final int NURSERY = 0, SURVIVOR = 1; // rows of the young generation table
    private static final int ROOTS = 0; // the graph node that stands for the roots

    private static final class Heap {
        private final Tracer t;
        private final int size;
        private final boolean barrier;
        private final TracedGraph graph;
        private final TracedGrid young;
        private final TracedSymbolList old;
        private final TracedSymbolQueue remembered;
        private final List<String> names = new ArrayList<>(List.of("roots")); // by graph node
        private final Map<String, Integer> number = new HashMap<>(); // by name
        private final List<String> where = new ArrayList<>(List.of("roots")); // "nursery", "survivor", "old" or "freed"
        private final List<List<Integer>> refs = new ArrayList<>(); // the objects each one points to, in the order stored
        private List<Integer> recorded = new ArrayList<>(); // the old objects in the remembered set
        private List<Integer> nursery = new ArrayList<>();
        private List<Integer> survivors = new ArrayList<>();
        private int collections;
        private final Set<String> explained = new HashSet<>();

        Heap(int size, boolean barrier, Tracer t) {
            this.t = t;
            this.size = size;
            this.barrier = barrier;
            graph = t.emptyGraph("heap", true);
            graph.addNode("roots");
            List<String> slots = new ArrayList<>();
            for (int k = 0; k < size; k++) {
                slots.add(Integer.toString(k));
            }
            young = t.table("young generation", List.of("nursery", "survivor"), slots);
            old = t.symbolList("old generation");
            remembered = t.symbolQueue("remembered set");
            refs.add(new ArrayList<>());
        }

        int oldObjects() {
            return (int) where.stream().filter(place -> place.equals("old")).count();
        }

        private boolean youngObject(int node) {
            return where.get(node).equals("nursery") || where.get(node).equals("survivor");
        }

        private void explain(String key, String text) {
            if (explained.add(key)) {
                t.note(text);
            }
        }

        void allocate(String name) {
            if (nursery.size() == size) {
                explain("full", "The nursery is full: a minor collection runs before " + name + " can be allocated");
                minor();
            }
            int node = graph.addNode(name);
            names.add(name);
            number.put(name, node);
            where.add("nursery");
            refs.add(new ArrayList<>());
            young.setText(NURSERY, nursery.size(), name);
            nursery.add(node);
            graph.markNode(node, "frontier");
        }

        /** Store a pointer to {@code target} in {@code source}. The write barrier runs on every such store. */
        void link(int source, int target) {
            if (refs.get(source).contains(target)) {
                return;
            }
            refs.get(source).add(target);
            graph.addEdge(source, target);
            if (source != ROOTS && where.get(source).equals("old") && youngObject(target)) {
                String from = names.get(source);
                String to = names.get(target);
                if (!barrier) {
                    explain("no barrier", from + " is old and " + to + " young, but there is no write barrier: "
                            + "nothing records this pointer");
                } else if (!recorded.contains(source)) {
                    recorded.add(source);
                    remembered.push(from);
                    explain("barrier", from + " is old and now points to the young " + to + ": the write barrier puts "
                            + from + " in the remembered set");
                }
            }
        }

        void unlink(int source, int target) {
            if (refs.get(source).remove(Integer.valueOf(target))) {
                graph.removeEdge(source, target);
            }
        }

        private void reach(List<Integer> reached, int node) {
            if (youngObject(node) && !reached.contains(node)) {
                reached.add(node);
                graph.markNode(node, "visited");
            }
        }

        /** Trace the young objects from the roots and the remembered set, keep the survivors, free the rest. */
        void minor() {
            collections++;
            t.set("minor collections", collections);
            List<Integer> reached = new ArrayList<>();
            for (int target : graph.neighbors(ROOTS)) {
                reach(reached, target);
            }
            List<Integer> kept = new ArrayList<>(); // remembered objects, scanned as if they were roots
            while (!remembered.isEmpty()) {
                int node = number.get(remembered.pop());
                kept.add(node);
                explain("scan", names.get(node) + " is in the remembered set: the collector follows its pointers as if "
                        + "it were a root, without tracing the rest of the old generation");
                for (int target : graph.neighbors(node)) {
                    reach(reached, target);
                }
            }
            for (int scanned = 0; scanned < reached.size(); scanned++) { // the reached objects are the work list
                for (int target : graph.neighbors(reached.get(scanned))) {
                    reach(reached, target);
                }
            }
            List<Integer> promoted = new ArrayList<>();
            List<Integer> staying = new ArrayList<>();
            for (int node : reached) {
                if (where.get(node).equals("survivor")) {
                    where.set(node, "old");
                    old.append(names.get(node));
                    graph.markNode(node, "done");
                    promoted.add(node);
                    explain("promote", names.get(node) + " has survived a second collection: it is promoted to the "
                            + "old generation and no minor collection will look at it again");
                } else {
                    staying.add(node);
                }
            }
            List<Integer> dead = new ArrayList<>();
            List<Integer> candidates = new ArrayList<>(nursery);
            candidates.addAll(survivors);
            for (int node : candidates) {
                if (!reached.contains(node)) {
                    dead.add(node);
                }
            }
            for (int node : dead) {
                where.set(node, "freed");
                graph.markNode(node, "rejected");
                for (int target : new ArrayList<>(refs.get(node))) {
                    unlink(node, target);
                }
            }
            for (int k = 0; k < nursery.size(); k++) {
                young.clear(NURSERY, k);
            }
            for (int k = 0; k < survivors.size(); k++) {
                young.clear(SURVIVOR, k);
            }
            for (int k = 0; k < staying.size(); k++) {
                int node = staying.get(k);
                where.set(node, "survivor");
                young.setText(SURVIVOR, k, names.get(node));
                graph.markNode(node, "frontier");
            }
            nursery = new ArrayList<>();
            survivors = staying;
            recorded = new ArrayList<>();
            List<Integer> still = new ArrayList<>(kept);
            still.addAll(promoted);
            for (int node : still) { // old objects that still point into the young generation stay remembered
                if (!recorded.contains(node) && refs.get(node).stream().anyMatch(this::youngObject)) {
                    recorded.add(node);
                    remembered.push(names.get(node));
                }
            }
            for (int node = 1; node < names.size(); node++) {
                for (int target : refs.get(node)) {
                    if (where.get(node).equals("old") && dead.contains(target)) {
                        graph.markEdge(node, target, "rejected");
                        t.note(names.get(node) + " still points to " + names.get(target) + ", which has just been "
                                + "freed: no root or remembered object led the collector to it");
                    }
                }
            }
            t.set("last collection", "traced " + reached.size() + ", freed " + dead.size() + ", promoted "
                    + promoted.size());
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Young");
        t.legend("visited", "Reached");
        t.legend("done", "Old");
        t.legend("rejected", "Freed");
        Heap heap = new Heap(input.get("nursery").asInt(), input.get("barrier").asBoolean(), t);
        for (Json op : input.get("ops").asList()) {
            String kind = op.get(0).asString();
            if (kind.equals("new")) {
                String name = op.get(1).asString();
                t.set("program", "new " + name);
                heap.allocate(name);
            } else if (kind.equals("minor")) {
                t.set("program", "collect");
                heap.minor();
            } else {
                boolean fromRoots = kind.equals("root") || kind.equals("drop");
                int source = fromRoots ? ROOTS : heap.number.get(op.get(1).asString());
                int target = heap.number.get(op.get(op.size() - 1).asString());
                if (heap.where.get(source).equals("freed") || heap.where.get(target).equals("freed")) {
                    continue; // a real program cannot name an object it cannot reach; a script can, so skip it
                }
                t.set("program", source == ROOTS ? kind + " " + op.get(1).asString()
                        : kind + " " + op.get(1).asString() + " -> " + op.get(2).asString());
                if (kind.equals("root") || kind.equals("link")) {
                    heap.link(source, target);
                } else {
                    heap.unlink(source, target);
                }
            }
        }
        t.set("program", null);
        int old = heap.oldObjects();
        t.note("After " + heap.collections + " minor collections the old generation holds " + old
                + (old == 1 ? " object" : " objects"));
    }
}
