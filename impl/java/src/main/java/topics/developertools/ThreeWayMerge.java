// Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
// both started from, the base, is still known. Line each copy up with the base, then walk the three
// together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
// if only one side changed it, take that side; if both made the same change, take it once; if they differ,
// it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.Arrays;

public final class ThreeWayMerge {
    private ThreeWayMerge() {}

    /**
     * Line `side` up with `base` along a longest common subsequence. Return, for each line of the base, the
     * line of `side` it is matched with, or -1 if the side changed or deleted it.
     */
    public static int[] align(String base, String side) {
        int n = base.length();
        int m = side.length();
        int[][] longest = new int[n + 1][m + 1]; // longest[i][j]: the most lines base[i:] and side[j:] share
        for (int i = n - 1; i >= 0; i--) {
            for (int j = m - 1; j >= 0; j--) {
                if (base.charAt(i) == side.charAt(j)) {
                    longest[i][j] = longest[i + 1][j + 1] + 1;
                } else {
                    longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
                }
            }
        }
        int[] match = new int[n];
        Arrays.fill(match, -1);
        int i = 0;
        int j = 0;
        while (i < n && j < m) {
            if (base.charAt(i) == side.charAt(j)) {
                match[i] = j;
                i++;
                j++;
            } else if (longest[i + 1][j] >= longest[i][j + 1]) {
                i++;
            } else {
                j++;
            }
        }
        return match;
    }

    /** A region as it is named in a caption. */
    private static String show(String lines) {
        return lines.isEmpty() ? "nothing" : lines;
    }

    /** Merge the changes of both sides into `merged`. Return the number of conflicts. */
    public static int merge(TracedText base, TracedText ours, TracedText theirs, TracedText merged, Tracer t) {
        String baseLines = base.toString();
        String ourLines = ours.toString();
        String theirLines = theirs.toString();
        int[] inOurs = align(baseLines, ourLines);
        int[] inTheirs = align(baseLines, theirLines);
        int n = baseLines.length();
        for (int i = 0; i < n; i++) { // a base line that both sides kept is stable: the walk synchronises on these
            if (inOurs[i] >= 0 && inTheirs[i] >= 0) {
                base.mark(i, "visited");
                ours.mark(inOurs[i], "visited");
                theirs.mark(inTheirs[i], "visited");
            }
        }
        int conflicts = 0;
        int b = 0; // how far the walk has come in the base, in ours and in theirs
        int o = 0;
        int th = 0;
        while (b < n || o < ourLines.length() || th < theirLines.length()) {
            // The region runs up to the next stable line; if that line is next in all three, the region is
            // instead the run of stable lines that starts there.
            int end = b;
            while (end < n && (inOurs[end] < 0 || inTheirs[end] < 0)) {
                end++;
            }
            int ourEnd = end < n ? inOurs[end] : ourLines.length();
            int theirEnd = end < n ? inTheirs[end] : theirLines.length();
            boolean stable = end == b && ourEnd == o && theirEnd == th;
            if (stable) {
                while (end < n && inOurs[end] == ourEnd && inTheirs[end] == theirEnd) {
                    end++;
                    ourEnd++;
                    theirEnd++;
                }
            }
            base.range("region", b, end - 1);
            ours.range("region", o, ourEnd - 1);
            theirs.range("region", th, theirEnd - 1);
            String was = baseLines.substring(b, end);
            String mine = ourLines.substring(o, ourEnd);
            String yours = theirLines.substring(th, theirEnd);
            String taken = was; // what goes into the merged file for this region
            String state = "";
            if (stable) {
                // nothing changed here
            } else if (mine.equals(yours)) {
                taken = mine;
                state = "done";
                t.note("Both sides turned " + show(was) + " into " + show(mine) + ": the same change, taken once");
            } else if (mine.equals(was)) {
                taken = yours;
                state = "path";
                t.note("Only theirs changed this region, " + show(was) + " into " + show(yours) + ": take theirs");
            } else if (yours.equals(was)) {
                taken = mine;
                state = "frontier";
                t.note("Only ours changed this region, " + show(was) + " into " + show(mine) + ": take ours");
            } else {
                conflicts++;
                taken = "<" + mine + "|" + yours + ">";
                state = "target";
                t.set("conflicts", conflicts);
                t.note("Conflict: the base had " + show(was) + ", ours has " + show(mine) + " and theirs has "
                        + show(yours) + ". Both are written out between markers for someone to choose");
            }
            int at = merged.size();
            if (!taken.isEmpty()) {
                merged.append(taken);
            }
            if (!state.isEmpty()) {
                for (int k = at; k < merged.size(); k++) {
                    merged.mark(k, state);
                }
            }
            b = end;
            o = ourEnd;
            th = theirEnd;
        }
        base.range("region", 0, -1);
        ours.range("region", 0, -1);
        theirs.range("region", 0, -1);
        return conflicts;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Stable: the same line in all three");
        t.legend("frontier", "Taken from ours");
        t.legend("path", "Taken from theirs");
        t.legend("done", "Same change on both sides");
        t.legend("target", "Conflict");
        TracedText ours = t.text("ours", input.get("ours").asString());
        TracedText base = t.text("base", input.get("base").asString());
        TracedText theirs = t.text("theirs", input.get("theirs").asString());
        TracedText merged = t.text("merged", "");
        t.set("conflicts", 0);
        int conflicts = merge(base, ours, theirs, merged, t);
        if (conflicts == 0) {
            t.note("A clean merge: " + merged + " holds every change from both sides");
        } else {
            t.note("The merge stops with " + conflicts + " conflict" + (conflicts > 1 ? "s" : "")
                    + " left to resolve by hand");
        }
    }
}
