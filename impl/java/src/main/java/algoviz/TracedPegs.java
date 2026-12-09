package algoviz;

import java.util.ArrayList;
import java.util.List;

/** Pegs holding discs of different sizes, as in the Tower of Hanoi. */
public final class TracedPegs {
    private final Tracer t;
    private final String id;
    private final List<List<Integer>> p = new ArrayList<>();

    TracedPegs(Tracer t, String id, List<String> names, int discs) {
        this.t = t;
        this.id = id;
        for (int k = 0; k < names.size(); k++) p.add(new ArrayList<>());
        for (int disc = discs; disc >= 1; disc--) p.get(0).add(disc);
        t.emit("pegs.new", "id", id, "pegs", List.copyOf(names), "discs", discs);
    }

    /** The number of pegs. */
    public int count() {
        return p.size();
    }

    /** The number of discs on a peg. */
    public int height(int peg) {
        return p.get(peg).size();
    }

    /** The size of the top disc on a peg, or 0 if the peg is empty. */
    public int top(int peg) {
        List<Integer> discs = p.get(peg);
        return discs.isEmpty() ? 0 : discs.get(discs.size() - 1);
    }

    /** Move the top disc of one peg to the top of another. A disc may not go on a smaller one. */
    public void move(int source, int target) {
        List<Integer> from = p.get(source);
        List<Integer> to = p.get(target);
        if (from.isEmpty()) throw new IllegalStateException("there is no disc to move");
        int disc = from.get(from.size() - 1);
        if (!to.isEmpty() && to.get(to.size() - 1) < disc) {
            throw new IllegalStateException("a disc may not go on a smaller one");
        }
        from.remove(from.size() - 1);
        to.add(disc);
        t.emit("pegs.move", "id", id, "from", source, "to", target);
    }
}
