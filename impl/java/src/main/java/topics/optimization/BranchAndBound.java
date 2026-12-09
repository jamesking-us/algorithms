// Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose
// bound cannot beat the best packing found.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Items already sorted by value per unit of weight, and the search over them. */
public final class BranchAndBound {
    private final TracedGrid items;
    private final TracedNodes nodes;
    private final Tracer t;
    private final String[] labels;
    private final int[] weights;
    private final int[] values;
    private final int capacity;
    private final List<Boolean> taken = new ArrayList<>(); // the choices on the way down to the node being explored
    int best = 0; // the incumbent: the most valuable packing found so far (the empty one to begin with)
    List<Boolean> bestTaken = new ArrayList<>(); // the choices on the way down to it

    BranchAndBound(TracedGrid items, TracedNodes nodes, Tracer t, String[] labels, int[] weights, int[] values,
            int capacity) {
        this.items = items;
        this.nodes = nodes;
        this.t = t;
        this.labels = labels;
        this.weights = weights;
        this.values = values;
        this.capacity = capacity;
    }

    /** Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order. */
    public static int[] byValuePerWeight(int[] weights, int[] values) {
        int[] order = new int[weights.length];
        for (int k = 0; k < order.length; k++) {
            order[k] = k;
        }
        for (int i = 1; i < order.length; i++) {
            // values[a] / weights[a] > values[b] / weights[b], compared without division
            for (int k = i; k > 0 && values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]]; k--) {
                int swap = order[k];
                order[k] = order[k - 1];
                order[k - 1] = swap;
            }
        }
        return order;
    }

    /**
     * The fractional relaxation: fill the room left greedily and take a fraction of the first item that does not
     * fit. No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
     */
    int bound(int level, int weight, int value) {
        int room = capacity - weight;
        int total = value;
        int k = level;
        while (k < weights.length && weights[k] <= room) {
            room -= weights[k];
            total += values[k];
            k++;
        }
        if (k < weights.length) {
            total += values[k] * room / weights[k];
        }
        return total;
    }

    /** Explore the node that has decided the first {@code level} items, holding this weight and value. */
    void search(TracedNode node, int level, int weight, int value) {
        node.mark("active");
        if (value > best) {
            // Every node is a packing that fits: the items taken so far.
            best = value;
            bestTaken = new ArrayList<>(taken);
            t.set("best", best);
        }
        if (level == weights.length) {
            node.mark("visited");
            return;
        }
        int limit = bound(level, weight, value);
        node.note("≤" + limit);
        if (limit == value) {
            // No item below fits in the room left, so this node's packing is the best its branch holds.
            t.note("Nothing more fits below this node: its packing is complete");
            node.mark("visited");
            return;
        }
        if (limit <= best) {
            t.note("Bound " + limit + " cannot beat the best packing, " + best + ": prune");
            node.mark("rejected");
            return;
        }

        items.mark(level, 0, "active");
        String label = labels[level];
        if (weight + weights[level] <= capacity) {
            int withItem = value + values[level];
            TracedNode take = nodes.create(withItem, "+" + label + " " + withItem);
            node.setLeft(take);
            taken.add(true);
            search(take, level + 1, weight + weights[level], withItem);
            taken.remove(taken.size() - 1);
        } else {
            // Taking the item would break the weight limit: that branch does not exist.
            TracedNode heavy = nodes.create(value, "+" + label + " over");
            node.setLeft(heavy);
            heavy.mark("rejected");
        }
        TracedNode skip = nodes.create(value, "-" + label + " " + value);
        node.setRight(skip);
        taken.add(false);
        search(skip, level + 1, weight, value);
        taken.remove(taken.size() - 1);
        items.mark(level, 0, "idle");
        node.mark("visited");
    }

    public static void run(Json input, Tracer t) {
        List<Json> given = input.get("items").asList();
        int capacity = input.get("capacity").asInt();
        int[] givenWeights = new int[given.size()];
        int[] givenValues = new int[given.size()];
        for (int k = 0; k < given.size(); k++) {
            givenWeights[k] = given.get(k).get("weight").asInt();
            givenValues[k] = given.get(k).get("value").asInt();
        }
        int[] order = byValuePerWeight(givenWeights, givenValues);
        String[] labels = new String[order.length];
        int[] weights = new int[order.length];
        int[] values = new int[order.length];
        for (int r = 0; r < order.length; r++) {
            labels[r] = given.get(order[r]).get("label").asString();
            weights[r] = givenWeights[order[r]];
            values[r] = givenValues[order[r]];
        }
        TracedGrid items = t.table("items", List.of(labels), List.of("weight", "value", "value per weight"));
        for (int r = 0; r < order.length; r++) {
            items.set(r, 0, weights[r]);
            items.set(r, 1, values[r]);
            items.setReal(r, 2, (double) values[r] / weights[r]);
        }
        t.set("capacity", capacity);
        t.legend("rejected", "Pruned");
        t.legend("path", "Best packing");
        TracedNodes nodes = t.nodes("search tree", "tree");
        BranchAndBound knapsack = new BranchAndBound(items, nodes, t, labels, weights, values, capacity);
        t.set("best", 0);
        TracedNode root = nodes.create(0, "start 0");
        knapsack.search(root, 0, 0, 0);

        // The answer: the path from the root down to the node that set the final incumbent.
        TracedNode node = root;
        node.mark("path");
        for (boolean took : knapsack.bestTaken) {
            node = took ? node.left() : node.right();
            node.mark("path");
        }
        t.note("Best packing: value " + knapsack.best);
    }
}
