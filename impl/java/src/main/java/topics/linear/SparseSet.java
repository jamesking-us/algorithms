// A sparse set: a set of small integers kept in two arrays that need no initialising, with
// constant-time insert, remove, membership test and clear.
package topics.linear;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A set of integers from 0 to universe - 1.
 *
 * <p>dense[0..n-1] lists the members in no particular order, and sparse[x] says where x is in
 * dense. Neither array is ever cleared: x is a member exactly when the two agree,
 * sparse[x] &lt; n and dense[sparse[x]] == x, whatever else the arrays hold.
 */
public final class SparseSet {
    private final Tracer t;
    private final TracedArray dense;
    private final TracedArray sparse;
    private int n = 0;

    public SparseSet(Tracer t, int universe, Prng prng) {
        this.t = t;
        // Fresh memory holds whatever was there before: stand-in garbage from the generator.
        int[] denseGarbage = garbage(prng, universe);
        int[] sparseGarbage = garbage(prng, universe);
        this.dense = t.array("dense", denseGarbage);
        this.sparse = t.array("sparse", sparseGarbage);
        dense.extent(n, universe);
        t.set("n", n);
    }

    private static int[] garbage(Prng prng, int universe) {
        int[] values = new int[universe];
        for (int k = 0; k < universe; k++) {
            values[k] = prng.nextInt(universe);
        }
        return values;
    }

    /** Where x is in dense, or -1. The cross-check that makes garbage harmless. */
    private int find(int x) {
        sparse.pointer("x", x);
        int i = sparse.get(x);
        if (i >= n) {
            t.set("check", "sparse[" + x + "] = " + i + ", not below n = " + n + ": not a member");
            return -1;
        }
        dense.pointer("i", i);
        int member = dense.get(i);
        if (member != x) {
            t.set("check", "sparse[" + x + "] = " + i + " < " + n + ", but dense[" + i + "] = " + member + ", not " + x
                    + ": not a member");
            return -1;
        }
        t.set("check", "sparse[" + x + "] = " + i + " < " + n + " and dense[" + i + "] = " + x + ": a member");
        return i;
    }

    private void done() {
        sparse.pointer("x", -1);
        dense.pointer("i", -1);
    }

    public boolean contains(int x) {
        int found = find(x);
        done();
        return found != -1;
    }

    /** Add x at the end of dense. Returns false if it was already a member. */
    public boolean insert(int x) {
        if (find(x) != -1) {
            done();
            return false;
        }
        dense.set(n, x);
        sparse.set(x, n);
        n++;
        dense.extent(n, dense.size());
        t.set("n", n);
        done();
        return true;
    }

    /** Move the last member into x's place in dense. Returns false if x was not a member. */
    public boolean remove(int x) {
        int i = find(x);
        if (i == -1) {
            done();
            return false;
        }
        int last = dense.get(n - 1);
        dense.set(i, last);
        sparse.set(last, i);
        n--;
        dense.extent(n, dense.size());
        t.set("n", n);
        done();
        return true;
    }

    /** Empty the set in one step: nothing is erased, n just goes back to 0. */
    public void clear() {
        n = 0;
        dense.extent(n, dense.size());
        t.set("n", n);
        t.set("check", null);
    }

    /** The members in the order dense holds them: a walk over n entries, not the universe. */
    public List<Integer> members() {
        List<Integer> found = new ArrayList<>();
        StringBuilder shown = new StringBuilder();
        for (int i = 0; i < n; i++) {
            found.add(dense.get(i));
            shown.append(i > 0 ? " " : "").append(found.get(i));
            t.set("members", shown.toString());
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        SparseSet items = new SparseSet(t, input.get("universe").asInt(), new Prng(input.get("seed").asLong()));
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            switch (name) {
                case "insert" -> items.insert(operation.get(1).asInt());
                case "remove" -> items.remove(operation.get(1).asInt());
                case "contains" -> items.contains(operation.get(1).asInt());
                case "clear" -> items.clear();
                case "members" -> items.members();
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
