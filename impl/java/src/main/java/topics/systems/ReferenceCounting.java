// Reference counting: every object counts the references to it. Storing a reference adds one,
// overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
// once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.
package topics.systems;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

public final class ReferenceCounting {
    /** Objects with named fields, and the program's variables that refer to them. */
    static final class Heap {
        private final Tracer t;
        private final TracedNodes objects;
        private final List<TracedNode> live = new ArrayList<>(); // allocated objects, in order of creation
        private final Map<String, TracedNode> named = new HashMap<>(); // the same, by name
        private final List<String> name = new ArrayList<>(); // node id -> name
        private final List<Integer> count = new ArrayList<>(); // node id -> reference count
        private final List<List<String>> fields = new ArrayList<>(); // node id -> its fields, in order of first use
        private final List<Set<String>> weak = new ArrayList<>(); // node id -> the fields that hold a weak reference
        private final Map<String, TracedNode> variables = new HashMap<>();
        private final List<String> order = new ArrayList<>(); // variable names in order of first use

        Heap(Tracer t) {
            this.t = t;
            this.objects = t.nodes("heap", "tree");
        }

        /** A new object. Its count is 0 until something refers to it. */
        TracedNode allocate(String objectName) {
            TracedNode obj = objects.create(0, objectName);
            live.add(obj);
            named.put(objectName, obj);
            name.add(objectName);
            count.add(0);
            fields.add(new ArrayList<>());
            weak.add(new HashSet<>());
            return obj;
        }

        void retain(TracedNode obj) {
            if (obj == null) {
                return;
            }
            count.set(obj.id(), count.get(obj.id()) + 1);
            obj.note("rc=" + count.get(obj.id()));
        }

        /** Take one reference away. At 0 the object is garbage: free it now. */
        void release(TracedNode obj) {
            if (obj == null) {
                return;
            }
            count.set(obj.id(), count.get(obj.id()) - 1);
            obj.note("rc=" + count.get(obj.id()));
            if (count.get(obj.id()) == 0) {
                free(obj);
            }
        }

        /** Release every strong reference the object holds, which may free more objects, then the object. */
        void free(TracedNode obj) {
            t.enter("free", "object", name.get(obj.id()));
            for (String field : fields.get(obj.id())) {
                TracedNode target = obj.child(field);
                if (target != null && !weak.get(obj.id()).contains(field)) {
                    obj.setChild(field, null);
                    release(target);
                }
            }
            clearWeakReferencesTo(obj);
            objects.free(obj);
            live.remove(obj);
            named.remove(name.get(obj.id()));
            t.exit();
        }

        /** A weak reference does not keep its target alive; when the target goes, it becomes null. */
        void clearWeakReferencesTo(TracedNode obj) {
            for (TracedNode holder : live) {
                for (String field : fields.get(holder.id())) {
                    if (weak.get(holder.id()).contains(field) && holder.child(field) == obj) {
                        holder.setChild(field, null);
                    }
                }
            }
        }

        /** variable = obj. Count the new reference before dropping the old one, so that x = x is safe. */
        void assign(String variable, TracedNode obj) {
            if (!variables.containsKey(variable)) {
                order.add(variable);
                variables.put(variable, null);
            }
            TracedNode old = variables.get(variable);
            retain(obj);
            variables.put(variable, obj);
            objects.pointer(variable, obj);
            release(old);
        }

        /** holder.field = obj. A weak reference is stored without counting it. */
        void store(TracedNode holder, String field, TracedNode obj, boolean isWeak) {
            if (!fields.get(holder.id()).contains(field)) {
                fields.get(holder.id()).add(field);
            }
            TracedNode old = holder.child(field);
            boolean wasWeak = weak.get(holder.id()).contains(field);
            if (isWeak) {
                weak.get(holder.id()).add(field);
            } else {
                weak.get(holder.id()).remove(field);
                retain(obj);
            }
            holder.setChild(field, obj);
            if (!wasWeak) {
                release(old);
            }
        }

        /** Objects still allocated that no variable can reach: a cycle keeps their counts up. */
        List<TracedNode> leaked() {
            boolean[] reached = new boolean[count.size()];
            Deque<TracedNode> pending = new ArrayDeque<>();
            for (String variable : order) {
                TracedNode obj = variables.get(variable);
                if (obj != null) {
                    pending.push(obj);
                }
            }
            while (!pending.isEmpty()) {
                TracedNode obj = pending.pop();
                if (reached[obj.id()]) {
                    continue;
                }
                reached[obj.id()] = true;
                for (String field : fields.get(obj.id())) {
                    TracedNode target = obj.child(field);
                    if (target != null) {
                        pending.push(target);
                    }
                }
            }
            List<TracedNode> lost = new ArrayList<>();
            for (TracedNode obj : live) {
                if (!reached[obj.id()]) {
                    lost.add(obj);
                }
            }
            return lost;
        }

        TracedNode named(String objectName) {
            return named.get(objectName);
        }

        TracedNode variable(String variable) {
            return variables.get(variable);
        }

        String name(TracedNode obj) {
            return name.get(obj.id());
        }
    }

    private ReferenceCounting() {}

    /** Carry out one step of the program. */
    static void execute(Heap heap, Json step) {
        String op = step.get(0).asString();
        switch (op) {
            case "new" -> heap.assign(step.get(1).asString(), heap.allocate(step.get(2).asString())); // variable = new Name
            case "new_field" -> // Holder.field = new Name
                heap.store(heap.named(step.get(1).asString()), step.get(2).asString(), heap.allocate(step.get(3).asString()), false);
            case "copy" -> heap.assign(step.get(1).asString(), heap.variable(step.get(2).asString())); // variable = other variable
            case "drop" -> heap.assign(step.get(1).asString(), null); // variable = null
            case "store", "weak" -> { // Holder.field = Target or null
                TracedNode target = step.get(3).isNull() ? null : heap.named(step.get(3).asString());
                heap.store(heap.named(step.get(1).asString()), step.get(2).asString(), target, op.equals("weak"));
            }
            default -> throw new IllegalArgumentException("unknown step: " + op);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Leaked");
        Heap heap = new Heap(t);
        for (Json step : input.get("program").asList()) {
            execute(heap, step);
        }
        List<TracedNode> lost = heap.leaked();
        for (TracedNode obj : lost) {
            obj.mark("rejected");
        }
        if (!lost.isEmpty()) {
            List<String> names = new ArrayList<>();
            for (TracedNode obj : lost) {
                names.add(heap.name(obj));
            }
            t.note("No variable reaches " + String.join(", ", names)
                    + ", yet their counts are not 0: a cycle among them holds them up, so they are never freed");
        }
        t.set("leaked", lost.size());
    }
}
