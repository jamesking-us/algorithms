// A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A winner tree over k sorted runs, stored as a binary heap is.
 *
 * <p>Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner node
 * holds the winner of the match between its two children, the smaller value, so the root holds the
 * smallest head of all. The number of leaves is k rounded up to a power of two; the extra leaves
 * hold runs that are empty from the start.
 */
public final class TournamentTree {
    private static final int NOBODY = -1; // a node whose runs are all used up

    private final Tracer t;
    private final int k;
    private final int leaves;
    private final List<TracedArray> runs = new ArrayList<>();
    private final int[] cursor; // the position of each run's head
    private final TracedArray tree;
    private final int[] who; // which run each node's value came from
    private final int total;
    private final TracedArray output;
    private final List<Integer> marked = new ArrayList<>(); // tree nodes the last replay marked

    public TournamentTree(Tracer t, int[][] runs) {
        this.t = t;
        k = runs.length;
        int count = 1;
        while (count < k) {
            count *= 2;
        }
        leaves = count;
        for (int r = 0; r < k; r++) {
            this.runs.add(t.array(runName(r), runs[r]));
        }
        cursor = new int[k];
        tree = t.array("tree", new int[2 * leaves - 1], "heap");
        tree.range("heap", 0, 2 * leaves - 2);
        who = new int[2 * leaves - 1];
        Arrays.fill(who, NOBODY);
        int sum = 0;
        for (int[] run : runs) {
            sum += run.length;
        }
        total = sum;
        output = t.array("output", new int[total]);
        output.extent(0, total);
    }

    private static String runName(int r) {
        return "run " + (char) ('A' + r);
    }

    /** Put each run's head in its leaf, then play every match from the bottom level up. */
    public void build() {
        t.note("Each leaf takes the head of its run");
        for (int r = 0; r < leaves; r++) {
            loadLeaf(r);
        }
        t.note("Play every match, from the last inner node back to the root: the smaller value wins");
        for (int node = leaves - 2; node >= 0; node--) {
            play(node);
        }
    }

    /** Output the root's value, take the next value from its run, and replay the matches on that leaf's path. */
    public List<Integer> merge() {
        List<Integer> merged = new ArrayList<>();
        while (who[0] != NOBODY) {
            int winner = who[0];
            int value = tree.get(0);
            output.set(merged.size(), value);
            merged.add(value);
            runs.get(winner).mark(cursor[winner], "done");
            cursor[winner]++;
            clearMarks();
            t.set("winner", runName(winner));
            int leaf = leaves - 1 + winner;
            loadLeaf(winner);
            int node = leaf;
            while (node > 0) { // only the matches on the path from this leaf can change
                node = (node - 1) / 2;
                mark(node);
                play(node);
            }
        }
        clearMarks();
        t.note("Every run is used up: the merge is complete");
        return merged;
    }

    /** Leaf r takes the head of run r, or is out of the game if the run is used up. */
    private void loadLeaf(int r) {
        int leaf = leaves - 1 + r;
        if (r < k && cursor[r] < runs.get(r).size()) {
            runs.get(r).pointer("head", cursor[r]);
            int head = runs.get(r).get(cursor[r]);
            tree.set(leaf, head);
            who[leaf] = r;
        } else {
            if (r < k) {
                runs.get(r).pointer("head", -1);
            }
            who[leaf] = NOBODY;
            tree.set(leaf, 0);
            tree.mark(leaf, "rejected");
        }
    }

    /** The match at an inner node: the smaller of its children's values goes up; on a tie the left one. */
    private void play(int node) {
        int left = 2 * node + 1;
        int right = 2 * node + 2;
        if (who[left] == NOBODY && who[right] == NOBODY) {
            who[node] = NOBODY;
            tree.set(node, 0);
            tree.mark(node, "rejected");
            return;
        }
        int winner;
        if (who[right] == NOBODY) {
            winner = left; // a walkover: the right side has no runs left
        } else if (who[left] == NOBODY) {
            winner = right;
        } else if (tree.less(right, left)) {
            winner = right;
        } else {
            winner = left;
        }
        who[node] = who[winner];
        int value = tree.get(winner);
        tree.set(node, value);
    }

    private void mark(int node) {
        tree.mark(node, "active");
        marked.add(node);
    }

    /** Unmark the path the last replay walked, except nodes that are out of the game. */
    private void clearMarks() {
        for (int node : marked) {
            if (who[node] != NOBODY) {
                tree.mark(node, "idle");
            }
        }
        marked.clear();
    }

    public static void run(Json input, Tracer t) {
        List<Json> list = input.get("runs").asList();
        int[][] runs = new int[list.size()][];
        for (int r = 0; r < runs.length; r++) {
            runs[r] = list.get(r).asIntArray();
        }
        TournamentTree tree = new TournamentTree(t, runs);
        tree.build();
        tree.merge();
    }
}
