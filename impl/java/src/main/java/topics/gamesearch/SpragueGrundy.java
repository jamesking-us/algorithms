// Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
// heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
// move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
// numbers is 0.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class SpragueGrundy {
    private SpragueGrundy() {}

    /**
     * The Grundy number of every heap size from 0 to {@code largest}. Row n of the {@code reached}
     * table shows which Grundy numbers the moves from a heap of n reach, and by which move.
     */
    public static TracedArray grundyNumbers(int[] moves, int largest, Tracer t) {
        TracedArray grundy = t.array("grundy", new int[largest + 1]);
        // A heap has at most moves.length options, so its Grundy number is at most moves.length.
        List<String> rows = new ArrayList<>();
        List<String> cols = new ArrayList<>();
        for (int n = 0; n <= largest; n++) {
            rows.add(Integer.toString(n));
        }
        for (int g = 0; g <= moves.length; g++) {
            cols.add(Integer.toString(g));
        }
        TracedGrid reached = t.table("reached", rows, cols);
        for (int n = 0; n <= largest; n++) {
            grundy.pointer("n", n);
            boolean[] seen = new boolean[moves.length + 1];
            for (int s : moves) {
                if (s <= n) {
                    int g = grundy.get(n - s); // the heap left after taking s
                    if (!seen[g]) {
                        seen[g] = true;
                        reached.setText(n, g, "-" + s);
                    }
                }
            }
            int mex = 0;
            while (seen[mex]) {
                mex++;
            }
            reached.mark(n, mex, "target");
            grundy.set(n, mex);
            if (mex == 0) {
                grundy.mark(n, "rejected"); // every move from here reaches a heap with Grundy number > 0
            }
        }
        grundy.pointer("n", -1);
        return grundy;
    }

    /**
     * XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it to 0 and
     * return the heap it was made on; otherwise return -1: every move loses.
     */
    public static int winningMove(int[] moves, TracedArray heaps, TracedArray grundy, Tracer t) {
        int total = 0;
        for (int i = 0; i < heaps.size(); i++) {
            int size = heaps.get(i);
            int g = grundy.get(size);
            total ^= g;
            t.set("XOR", total);
        }
        if (total == 0) {
            t.note("The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost");
            return -1;
        }
        for (int i = 0; i < heaps.size(); i++) {
            int size = heaps.peek(i);
            int g = grundy.peek(size);
            int want = g ^ total; // the Grundy number this heap must have to make the XOR 0
            if (want < g) { // the mex property guarantees a move to every smaller Grundy number
                for (int s : moves) {
                    if (s <= size && grundy.get(size - s) == want) {
                        heaps.set(i, size - s);
                        heaps.mark(i, "path");
                        t.set("XOR", 0);
                        t.note("Take " + s + " from heap " + i + ": its Grundy number goes from " + g + " to " + want
                                + " and the XOR to 0");
                        return i;
                    }
                }
            }
        }
        return -1; // unreachable when the XOR is not 0
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Mex");
        t.legend("rejected", "Lost for the mover");
        t.legend("path", "Winning move");
        int[] moves = input.get("moves").asIntArray();
        int[] sizes = input.get("heaps").asIntArray();
        TracedArray heaps = t.array("heaps", sizes);
        TracedArray grundy = grundyNumbers(moves, Arrays.stream(sizes).max().getAsInt(), t);
        winningMove(moves, heaps, grundy, t);
    }
}
