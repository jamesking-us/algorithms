// Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedPegs;
import algoviz.Tracer;
import java.util.List;

public final class TowerOfHanoi {
    private TowerOfHanoi() {}

    private static final List<String> NAMES = List.of("A", "B", "C");

    /** Move the top discs from source to target, resting discs on spare along the way. */
    public static void hanoi(TracedPegs pegs, Tracer t, int discs, int source, int target, int spare) {
        if (discs == 0) return;
        t.enter("hanoi", "discs", discs, "source", NAMES.get(source), "target", NAMES.get(target));
        // Clear the way: everything above the largest of these discs goes to the spare peg.
        hanoi(pegs, t, discs - 1, source, spare, target);
        pegs.move(source, target);
        // Bring the smaller discs back on top of it.
        hanoi(pegs, t, discs - 1, spare, target, source);
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        int discs = input.get("discs").asInt();
        TracedPegs pegs = t.pegs("towers", NAMES, discs);
        hanoi(pegs, t, discs, 0, 2, 1);
    }
}
