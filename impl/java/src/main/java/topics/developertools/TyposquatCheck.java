// Typosquat check: before installing a package, compare its name with the names in a registry of known
// packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
// one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
// near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
// bounds on it, from the lengths and from the letter counts, skip most of the registry without it.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TyposquatCheck {
    private TyposquatCheck() {}

    private static final int LENGTH_GAP = 0; // the columns of the registry table
    private static final int LETTER_GAP = 1;
    private static final int DISTANCE = 2;

    /**
     * A verdict, "known", "near" or "unknown", the registry entry the name is or is nearest to (-1 if none
     * is within the limit), and the distance.
     */
    public record Verdict(String kind, int nearest, int distance) {}

    /**
     * The difference in length. Every insertion or deletion changes the length by one, so the edit distance
     * is at least this.
     */
    public static int lengthGap(String a, String b) {
        return Math.abs(a.length() - b.length());
    }

    /**
     * Count the letters that `a` has too many of and the letters it has too few of, compared with `b`. One
     * edit can fix at most one of each, so the edit distance is at least the larger count.
     */
    public static int letterGap(String a, String b) {
        int[] counts = new int[128]; // one counter per ASCII character
        for (int i = 0; i < a.length(); i++) {
            counts[a.charAt(i)]++;
        }
        for (int i = 0; i < b.length(); i++) {
            counts[b.charAt(i)]--;
        }
        int tooMany = 0;
        int tooFew = 0;
        for (int count : counts) {
            if (count > 0) {
                tooMany += count;
            } else {
                tooFew -= count;
            }
        }
        return Math.max(tooMany, tooFew);
    }

    /**
     * The fewest single-letter insertions, deletions and substitutions that turn `a` into `b`. Cell (i, j)
     * holds the distance between the first i letters of `a` and the first j of `b`.
     */
    public static int editDistance(String a, String b, TracedGrid table) {
        for (int i = 0; i <= a.length(); i++) {
            table.set(i, 0, i);
        }
        for (int j = 1; j <= b.length(); j++) {
            table.set(0, j, j);
        }
        for (int i = 1; i <= a.length(); i++) {
            for (int j = 1; j <= b.length(); j++) {
                int change = a.charAt(i - 1) == b.charAt(j - 1) ? 0 : 1;
                int best = table.value(i - 1, j - 1) + change; // keep or substitute a letter
                best = Math.min(best, table.value(i - 1, j) + 1); // delete a letter of a
                best = Math.min(best, table.value(i, j - 1) + 1); // insert a letter of b
                table.set(i, j, best);
            }
        }
        return table.value(a.length(), b.length());
    }

    /** The row and column headings of a distance table: an empty one, then each letter. */
    private static List<String> letters(String name) {
        List<String> labels = new ArrayList<>();
        labels.add("");
        for (int i = 0; i < name.length(); i++) {
            labels.add(String.valueOf(name.charAt(i)));
        }
        return labels;
    }

    /** Decide whether to trust a package name. */
    public static Verdict check(String proposed, List<String> registry, int limit, TracedGrid board, Tracer t) {
        int nearest = -1;
        int best = limit + 1;
        int computed = 0; // how many edit distances had to be worked out in full
        for (int k = 0; k < registry.size(); k++) {
            String name = registry.get(k);
            if (name.equals(proposed)) {
                board.set(k, DISTANCE, 0);
                board.mark(k, DISTANCE, "done");
                return new Verdict("known", k, 0);
            }
            int gap = lengthGap(proposed, name);
            board.set(k, LENGTH_GAP, gap);
            if (gap > limit) {
                board.mark(k, LENGTH_GAP, "rejected");
                continue;
            }
            gap = letterGap(proposed, name);
            board.set(k, LETTER_GAP, gap);
            if (gap > limit) {
                board.mark(k, LETTER_GAP, "rejected");
                continue;
            }
            TracedGrid table = t.table("distance to " + name, letters(proposed), letters(name));
            int distance = editDistance(proposed, name, table);
            computed++;
            t.set("edit distances computed", computed);
            board.set(k, DISTANCE, distance);
            if (distance <= limit) {
                table.mark(proposed.length(), name.length(), "target");
                board.mark(k, DISTANCE, "target");
            } else {
                table.mark(proposed.length(), name.length(), "visited");
                board.mark(k, DISTANCE, "visited");
            }
            if (distance < best) {
                best = distance;
                nearest = k;
            }
        }
        if (nearest >= 0) {
            return new Verdict("near", nearest, best);
        }
        return new Verdict("unknown", -1, best);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "The same name");
        t.legend("rejected", "Too far already: skipped");
        t.legend("target", "Near: probably the name that was meant");
        t.legend("visited", "Not near");
        String proposed = input.get("proposed").asString();
        List<String> registry = new ArrayList<>();
        for (Json name : input.get("registry").asList()) {
            registry.add(name.asString());
        }
        int limit = input.get("max_distance").asInt();
        t.set("proposed name", proposed);
        t.set("edit distances computed", 0);
        TracedGrid board = t.table("registry", registry, List.of("length gap", "letter gap", "distance"));
        Verdict verdict = check(proposed, registry, limit, board, t);
        if (verdict.kind().equals("known")) {
            t.set("verdict", "known");
            t.note(proposed + " is in the registry: install it");
        } else if (verdict.kind().equals("near")) {
            t.set("verdict", "likely typosquat");
            t.note(proposed + " is not in the registry, but " + registry.get(verdict.nearest()) + " is, "
                    + verdict.distance() + " edit" + (verdict.distance() > 1 ? "s" : "")
                    + " away. Do not install it: this is what a typo, or a package planted to catch one, looks like");
        } else {
            t.set("verdict", "unknown name");
            t.note(proposed + " is not in the registry and is not within " + limit + " edits of any name in it: "
                    + "it may have been made up. Do not install it without checking where the name came from");
        }
    }
}
