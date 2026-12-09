// Tri-colour incremental marking: the collector marks a few objects at a time while the program
// (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
// fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
// a white object behind a black one, where the collector would never look.
package topics.systems;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class TriColourMarking {
    enum Colour { WHITE, GREY, BLACK }

    /** An object graph, its roots and the collector's colours, with the grey objects in a worklist. */
    static final class Collector {
        private final Tracer t;
        private final String barrier; // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
        final TracedNodes objects;
        private final TracedText grey;
        private final List<TracedNode> all = new ArrayList<>(); // every object, in order of allocation
        private final Map<String, TracedNode> named = new HashMap<>();
        private final List<String> name = new ArrayList<>();
        private final List<List<String>> fields = new ArrayList<>(); // each object's fields, in order of first use
        private final List<Colour> colour = new ArrayList<>();
        final List<TracedNode> roots = new ArrayList<>();
        private final Deque<TracedNode> pending = new ArrayDeque<>(); // the grey worklist, first in first out

        Collector(Tracer t, String barrier) {
            this.t = t;
            this.barrier = barrier;
            this.objects = t.nodes("heap", "tree");
            this.grey = t.text("grey worklist", "");
        }

        TracedNode allocate(String objectName) {
            TracedNode obj = objects.create(0, objectName);
            all.add(obj);
            named.put(objectName, obj);
            name.add(objectName);
            fields.add(new ArrayList<>());
            colour.add(Colour.WHITE);
            return obj;
        }

        void link(TracedNode holder, String field, TracedNode target) {
            if (!fields.get(holder.id()).contains(field)) {
                fields.get(holder.id()).add(field);
            }
            holder.setChild(field, target);
        }

        /** Turn a white object grey: it is reachable, and its fields still need scanning. */
        void shade(TracedNode obj) {
            if (obj == null || colour.get(obj.id()) != Colour.WHITE) {
                return;
            }
            colour.set(obj.id(), Colour.GREY);
            obj.mark("frontier");
            pending.addLast(obj);
            grey.append(name.get(obj.id()));
        }

        /** Marking begins: every object a root refers to is grey, everything else white. */
        void start() {
            for (TracedNode root : roots) {
                shade(root);
            }
        }

        /** One increment of marking: scan up to {@code budget} grey objects. Return how many were scanned. */
        int step(int budget) {
            t.enter("collector", "budget", budget);
            int scanned = 0;
            while (scanned < budget && !pending.isEmpty()) {
                TracedNode obj = pending.removeFirst();
                grey.remove(0);
                for (String field : fields.get(obj.id())) {
                    shade(obj.child(field));
                }
                colour.set(obj.id(), Colour.BLACK);
                obj.mark("visited");
                scanned++;
            }
            t.exit();
            return scanned;
        }

        /** The mutator runs {@code holder.field = target} while marking is under way, through the write barrier. */
        void write(TracedNode holder, String field, TracedNode target) {
            t.enter("mutator", "write", name.get(holder.id()) + "." + field + " = " + (target == null ? "null" : name.get(target.id())));
            if (barrier.equals("insertion")) {
                shade(target); // Dijkstra: never let a black object point to a white one
            } else if (barrier.equals("deletion")) {
                shade(holder.child(field)); // Yuasa: whatever was reachable when marking began stays so
            }
            link(holder, field, target);
            if (target != null && colour.get(holder.id()) == Colour.BLACK && colour.get(target.id()) == Colour.WHITE) {
                t.note("Black " + name.get(holder.id()) + " now points to white " + name.get(target.id())
                        + ", and the collector never scans a black object again");
            }
            t.exit();
        }

        /**
         * Scan the remaining grey objects, then sweep: free every white object and turn black ones
         * white for the next collection. Return the names of the objects freed.
         */
        List<String> finish() {
            while (!pending.isEmpty()) {
                step(pending.size());
            }
            t.note("No grey objects are left, so marking is over. Sweep: free every object that is still white");
            boolean[] reachable = reachable();
            List<String> freed = new ArrayList<>();
            for (TracedNode obj : all) {
                if (colour.get(obj.id()) == Colour.WHITE) {
                    if (reachable[obj.id()]) {
                        TracedNode holder = holderOf(obj, reachable);
                        t.note(name.get(obj.id()) + " is still white, so it is freed, but " + name.get(holder.id())
                                + " points to it: the program is left holding a dangling pointer");
                    }
                    obj.mark("rejected");
                    objects.free(obj);
                    freed.add(name.get(obj.id()));
                } else {
                    colour.set(obj.id(), Colour.WHITE);
                    obj.mark("idle");
                }
            }
            return freed;
        }

        /** Which objects the program can still reach from its roots, untraced. */
        private boolean[] reachable() {
            boolean[] seen = new boolean[all.size()];
            Deque<TracedNode> stack = new ArrayDeque<>(roots);
            while (!stack.isEmpty()) {
                TracedNode obj = stack.pop();
                if (seen[obj.id()]) {
                    continue;
                }
                seen[obj.id()] = true;
                for (String field : fields.get(obj.id())) {
                    TracedNode target = obj.child(field);
                    if (target != null) {
                        stack.push(target);
                    }
                }
            }
            return seen;
        }

        /** The first reachable object, in allocation order, with a field that points to {@code obj}. */
        private TracedNode holderOf(TracedNode obj, boolean[] reachable) {
            for (TracedNode holder : all) {
                if (reachable[holder.id()]) {
                    for (String field : fields.get(holder.id())) {
                        if (holder.child(field) == obj) {
                            return holder;
                        }
                    }
                }
            }
            return obj;
        }

        TracedNode named(String objectName) {
            return named.get(objectName);
        }
    }

    private TriColourMarking() {}

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Grey");
        t.legend("visited", "Black");
        t.legend("rejected", "White: garbage");
        String barrier = input.get("barrier").asString();
        Collector gc = new Collector(t, barrier);
        for (Json name : input.get("objects").asList()) {
            gc.allocate(name.asString());
        }
        for (Json field : input.get("fields").asList()) {
            gc.link(gc.named(field.get(0).asString()), field.get(1).asString(), gc.named(field.get(2).asString()));
        }
        for (Json root : input.get("roots").asList()) {
            TracedNode obj = gc.named(root.get(1).asString());
            gc.roots.add(obj);
            gc.objects.pointer(root.get(0).asString(), obj);
        }
        t.set("write barrier", barrier);
        gc.start();
        for (Json step : input.get("steps").asList()) {
            String kind = step.get(0).asString();
            if (kind.equals("mark")) {
                gc.step(step.get(1).asInt());
            } else if (kind.equals("write")) {
                TracedNode target = step.get(3).isNull() ? null : gc.named(step.get(3).asString());
                gc.write(gc.named(step.get(1).asString()), step.get(2).asString(), target);
            }
        }
        List<String> freed = gc.finish();
        t.set("freed", freed.size());
    }
}
