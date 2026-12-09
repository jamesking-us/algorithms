// Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
// to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
// to. Each copy leaves a forwarding address behind, so an object is copied once however many
// pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.
package topics.systems;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class CopyingCollector {
    static final int NULL = -1; // a pointer to nothing

    /**
     * Two semispaces of words. An object is a header word holding its number of pointer fields,
     * followed by the fields, each the address of another object in the same space or NULL.
     */
    static final class Cheney {
        final TracedArray fromSpace;
        final TracedArray toSpace;
        final TracedArray roots;
        private final Map<Integer, String> nameAt = new HashMap<>();
        private final boolean[] forwarded; // the tag that tells a forwarding address from a header
        private int free; // the next free word in to-space

        Cheney(Tracer t, Json objects, Json rootNames) {
            Map<String, Integer> address = new HashMap<>();
            int at = 0;
            for (Json object : objects.asList()) {
                address.put(object.get(0).asString(), at);
                at += 1 + object.get(1).size();
            }
            List<Integer> words = new ArrayList<>();
            for (Json object : objects.asList()) {
                words.add(object.get(1).size());
                for (Json target : object.get(1).asList()) {
                    words.add(target.isNull() ? NULL : address.get(target.asString()));
                }
            }
            int[] layout = words.stream().mapToInt(Integer::intValue).toArray();
            fromSpace = t.array("from-space", layout);
            toSpace = t.array("to-space", new int[layout.length]);
            int[] rootAddresses = new int[rootNames.size()];
            for (int i = 0; i < rootAddresses.length; i++) {
                Json name = rootNames.get(i);
                rootAddresses[i] = name.isNull() ? NULL : address.get(name.asString());
            }
            roots = t.array("roots", rootAddresses);
            for (Json object : objects.asList()) {
                String name = object.get(0).asString();
                int start = address.get(name);
                nameAt.put(start, name);
                fromSpace.range(name, start, start + object.get(1).size());
            }
            toSpace.extent(0, layout.length);
            forwarded = new boolean[layout.length];
        }

        /** Evacuate everything reachable into to-space. Return the number of words copied. */
        int collect() {
            for (int i = 0; i < roots.size(); i++) {
                int root = roots.get(i);
                if (root != NULL) {
                    int moved = forward(root);
                    roots.set(i, moved);
                }
            }
            int scan = 0;
            toSpace.pointer("scan", scan);
            while (scan < free) {
                // Between scan and free lie copied objects whose fields still point into from-space.
                int fields = toSpace.get(scan);
                for (int k = 1; k <= fields; k++) {
                    int target = toSpace.get(scan + k);
                    if (target != NULL) {
                        int moved = forward(target);
                        toSpace.set(scan + k, moved);
                    }
                }
                for (int k = 0; k <= fields; k++) {
                    toSpace.mark(scan + k, "visited");
                }
                scan += fields + 1;
                toSpace.pointer("scan", scan);
            }
            return free;
        }

        /** The to-space address of the object at from-space address p, copying it if this is the first visit. */
        private int forward(int p) {
            if (forwarded[p]) {
                return fromSpace.get(p); // copied already: its header now holds the new address
            }
            int next = free;
            int fields = fromSpace.get(p);
            toSpace.set(next, fields);
            for (int k = 1; k <= fields; k++) {
                int word = fromSpace.get(p + k);
                toSpace.set(next + k, word);
            }
            free = next + fields + 1;
            toSpace.pointer("free", free);
            toSpace.range(nameAt.get(p), next, next + fields);
            for (int k = 0; k <= fields; k++) {
                toSpace.mark(next + k, "frontier");
            }
            fromSpace.set(p, next); // leave the forwarding address in the old header
            forwarded[p] = true;
            fromSpace.mark(p, "done");
            return next;
        }
    }

    private CopyingCollector() {}

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Copied, fields not yet scanned");
        t.legend("visited", "Copied and scanned");
        t.legend("done", "Forwarding address");
        Cheney heap = new Cheney(t, input.get("objects"), input.get("roots"));
        int size = heap.fromSpace.size();
        int copied = heap.collect();
        t.set("copied", copied + " of " + size + " words");
        t.note("Every reachable object is in to-space; the other " + (size - copied)
                + " words of from-space were garbage. The spaces now swap roles");
        heap.fromSpace.extent(0, size);
    }
}
