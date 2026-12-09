// Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** Give every region one of the colours so that no two regions that share a border match. */
public final class ConstraintSatisfaction {
    private final Tracer t;
    private final TracedGraph borders;
    private final int colours; // how many colours there are; on screen they are numbered from 1
    private final boolean mrv; // choose the region with the fewest colours left, not the first uncoloured one
    private final boolean ac3; // after each choice run AC-3, not just forward checking
    private final List<List<Integer>> neighbours = new ArrayList<>();
    private final int[] colour; // the colour given to each region, or -1
    // allowed[region][c]: can the region still take colour c, given the regions coloured so far?
    private final boolean[][] allowed;
    private final TracedGrid domains;
    private int backtracks; // how many choices have been undone

    public ConstraintSatisfaction(TracedGraph borders, int colours, boolean mrv, boolean ac3, Tracer t) {
        this.t = t;
        this.borders = borders;
        this.colours = colours;
        this.mrv = mrv;
        this.ac3 = ac3;
        int regions = borders.size();
        List<String> names = new ArrayList<>();
        for (int region = 0; region < regions; region++) {
            neighbours.add(new ArrayList<>());
            names.add(borders.label(region));
        }
        for (TracedGraph.Edge edge : borders.edges()) {
            neighbours.get(edge.u()).add(edge.v());
            neighbours.get(edge.v()).add(edge.u());
        }
        colour = new int[regions];
        Arrays.fill(colour, -1);
        allowed = new boolean[regions][colours];
        for (boolean[] row : allowed) {
            Arrays.fill(row, true);
        }
        List<String> numbers = new ArrayList<>();
        for (int c = 0; c < colours; c++) {
            numbers.add(String.valueOf(c + 1));
        }
        domains = t.table("domains", names, numbers);
        t.set("backtracks", 0);
    }

    /** Return the colour of every region, or an empty array if the map cannot be coloured. */
    public int[] solve() {
        if (assign()) {
            t.note("Every region has a colour, and no border has the same colour on both sides");
            return colour.clone();
        }
        t.note("Every choice has been tried: " + colours + " colours are not enough for this map");
        return new int[0];
    }

    /** Colour one more region and then all the others. Return false if that cannot be done. */
    private boolean assign() {
        int region = choose();
        if (region == -1) {
            return true; // every region has its colour
        }
        t.enter("assign", "region", borders.label(region));
        borders.markNode(region, "active");
        for (int c = 0; c < colours; c++) {
            if (!allowed[region][c]) {
                continue;
            }
            colour[region] = c;
            domains.mark(region, c, "done");
            borders.setValue(region, c + 1);
            borders.markNode(region, "done");
            List<int[]> removed = new ArrayList<>(); // the (region, colour) pairs this choice rules out
            if (propagate(region, removed) && assign()) {
                t.exit();
                return true;
            }
            // Backtrack: give back what the choice ruled out, and rule the choice itself out.
            for (int k = removed.size() - 1; k >= 0; k--) {
                int[] pair = removed.get(k);
                allowed[pair[0]][pair[1]] = true;
                domains.mark(pair[0], pair[1], "idle");
            }
            colour[region] = -1;
            domains.mark(region, c, "rejected");
            borders.clearValue(region);
            borders.markNode(region, "active");
            backtracks++;
            t.set("backtracks", backtracks);
        }
        for (int c = 0; c < colours; c++) {
            if (allowed[region][c]) {
                domains.mark(region, c, "idle"); // the row is exhausted: wipe it before going back up
            }
        }
        borders.markNode(region, "idle");
        t.exit();
        return false;
    }

    /** The next region to colour, or -1 if none is left. */
    private int choose() {
        int best = -1;
        for (int region = 0; region < colour.length; region++) {
            if (colour[region] != -1) {
                continue;
            }
            if (best == -1 || (mrv && count(region) < count(best))) {
                best = region;
            }
        }
        return best;
    }

    /** How many colours the region can still take. */
    private int count(int region) {
        int total = 0;
        for (boolean possible : allowed[region]) {
            if (possible) {
                total++;
            }
        }
        return total;
    }

    /** Rule out what the region's new colour makes impossible. False if some region is left with no colour. */
    private boolean propagate(int region, List<int[]> removed) {
        if (ac3) {
            return arcConsistency(region, removed);
        }
        return forwardCheck(region, removed);
    }

    /** Take the region's colour away from its uncoloured neighbours. */
    private boolean forwardCheck(int region, List<int[]> removed) {
        int c = colour[region];
        for (int other : neighbours.get(region)) {
            if (colour[other] != -1 || !allowed[other][c]) {
                continue;
            }
            borders.inspect(region, other);
            if (!remove(other, c, removed)) {
                return false;
            }
        }
        return true;
    }

    /** AC-3: keep taking away colours that a neighbour's only remaining colour rules out. */
    private boolean arcConsistency(int region, List<int[]> removed) {
        // An arc (x, y) waits to be checked: does every colour of x leave y something to take?
        ArrayDeque<int[]> queue = new ArrayDeque<>();
        for (int other : neighbours.get(region)) {
            if (colour[other] == -1) {
                queue.add(new int[] {other, region});
            }
        }
        while (!queue.isEmpty()) {
            int[] arc = queue.remove();
            int x = arc[0];
            int y = arc[1];
            int c = onlyColour(y);
            if (c == -1 || !allowed[x][c]) {
                continue; // y has a choice, or x cannot be c anyway: the arc is consistent
            }
            borders.inspect(y, x);
            if (!remove(x, c, removed)) {
                return false;
            }
            if (count(x) == 1) {
                int last = onlyColour(x) + 1;
                t.note(borders.label(x) + " can only take colour " + last + " now: its other neighbours must check again");
            }
            for (int z : neighbours.get(x)) {
                if (z != y && colour[z] == -1) {
                    queue.add(new int[] {z, x}); // x has fewer colours now: its other neighbours must look again
                }
            }
        }
        return true;
    }

    /** The one colour the region can have, or -1 if it still has a choice. */
    private int onlyColour(int region) {
        if (colour[region] != -1) {
            return colour[region];
        }
        if (count(region) != 1) {
            return -1;
        }
        int c = 0;
        while (!allowed[region][c]) {
            c++;
        }
        return c;
    }

    /** Rule colour c out for a region. Return false if that leaves it with no colour at all. */
    private boolean remove(int region, int c, List<int[]> removed) {
        allowed[region][c] = false;
        domains.mark(region, c, "rejected");
        removed.add(new int[] {region, c});
        if (count(region) > 0) {
            return true;
        }
        t.note(borders.label(region) + " has no colour left: this choice cannot be completed");
        return false;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph borders = t.graph("map", input.get("map"));
        ConstraintSatisfaction problem = new ConstraintSatisfaction(
                borders, input.get("colours").asInt(), input.get("mrv").asBoolean(), input.get("ac3").asBoolean(), t);
        problem.solve();
    }
}
