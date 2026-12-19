// Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
// history backwards. At each commit, line the file up with its parent's version: a line that the parent
// already has is passed on to the parent, at whatever position it has there, and a line with no partner
// was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
// lines it changed are then passed on by position, so the blame falls on whoever wrote them before.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Blame {
    private Blame() {}

    /**
     * Line `fresh` up with `old` along a longest common subsequence. Return, for each line of `fresh`, the
     * line of `old` it is matched with, or -1 if it is not in `old`.
     */
    public static int[] align(List<String> old, List<String> fresh) {
        int n = old.size();
        int m = fresh.size();
        int[][] longest = new int[n + 1][m + 1]; // longest[i][j]: the most lines old[i..] and fresh[j..] share
        for (int i = n - 1; i >= 0; i--) {
            for (int j = m - 1; j >= 0; j--) {
                if (old.get(i).equals(fresh.get(j))) {
                    longest[i][j] = longest[i + 1][j + 1] + 1;
                } else {
                    longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
                }
            }
        }
        int[] match = new int[m];
        Arrays.fill(match, -1);
        int i = 0;
        int j = 0;
        while (i < n && j < m) {
            if (old.get(i).equals(fresh.get(j))) {
                match[j] = i;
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

    /**
     * For an ignored commit: where a run of lines replaced a run of the same length, pair them off in order,
     * so that each changed line leads to the line it was before. Other runs stay unmatched.
     */
    public static int[] byPosition(int[] match, int oldCount) {
        int[] paired = match.clone();
        int before = -1; // the last old line matched so far
        int j = 0;
        while (j < match.length) {
            if (match[j] >= 0) {
                before = match[j];
                j++;
                continue;
            }
            int end = j;
            while (end < match.length && match[end] < 0) {
                end++;
            }
            int after = end < match.length ? match[end] : oldCount;
            if (after - before - 1 == end - j) {
                for (int k = j; k < end; k++) {
                    paired[k] = before + 1 + (k - j);
                }
            }
            j = end;
        }
        return paired;
    }

    /** Return, for each line of the last version, the number of the commit that introduced it. */
    public static int[] blame(List<List<String>> versions, List<String> names, boolean[] ignored, TracedGrid table,
            Tracer t) {
        int last = versions.size() - 1;
        int lines = versions.get(last).size();
        int[] at = new int[lines]; // where each line is in the version being looked at, or -1 once it is settled
        for (int row = 0; row < lines; row++) {
            at[row] = row;
        }
        int[] owner = new int[lines];
        Arrays.fill(owner, -1);
        int unsettled = lines;
        for (int c = last; c >= 0; c--) {
            if (unsettled == 0) {
                break;
            }
            t.set("commit", names.get(c));
            int[] match = new int[0]; // for each line of this version, its line in the parent's version, or -1
            int[] through = match; // the same, after pairing off what an ignored commit changed
            if (c > 0) {
                match = align(versions.get(c - 1), versions.get(c));
                through = ignored[c] ? byPosition(match, versions.get(c - 1).size()) : match;
                int same = 0;
                for (int line : match) {
                    if (line >= 0) {
                        same++;
                    }
                }
                t.note("The diff of " + names.get(c) + " against " + names.get(c - 1) + ": " + same + " lines kept, "
                        + (match.length - same) + " added, " + (versions.get(c - 1).size() - same) + " removed"
                        + (ignored[c] ? ". This commit is ignored" : ""));
            }
            for (int row = 0; row < lines; row++) {
                if (at[row] < 0) {
                    continue;
                }
                table.set(row, c, at[row] + 1);
                if (c > 0 && through[at[row]] >= 0) {
                    table.mark(row, c, match[at[row]] >= 0 ? "frontier" : "visited");
                    at[row] = through[at[row]]; // the parent has this line: the question passes to the parent
                } else {
                    table.mark(row, c, "done"); // no earlier version has it: this commit introduced the line
                    owner[row] = c;
                    at[row] = -1;
                    unsettled--;
                }
            }
            t.set("lines not settled", unsettled);
        }
        return owner;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "The parent has this line too: look there");
        t.legend("done", "Introduced here: this commit is blamed");
        t.legend("visited", "Changed by an ignored commit: passed on by position");
        List<String> names = new ArrayList<>();
        List<List<String>> versions = new ArrayList<>();
        for (Json commit : input.get("commits").asList()) {
            names.add(commit.get("name").asString());
            List<String> lines = new ArrayList<>();
            for (Json line : commit.get("lines").asList()) {
                lines.add(line.asString());
            }
            versions.add(lines);
        }
        boolean[] ignored = new boolean[names.size()];
        boolean anyIgnored = false;
        for (Json name : input.get("ignore").asList()) {
            int c = names.indexOf(name.asString());
            if (c >= 0) {
                ignored[c] = true;
                anyIgnored = true;
            }
        }
        TracedGrid table = t.table("history of each line", versions.get(versions.size() - 1), names);
        int[] owner = blame(versions, names, ignored, table, t);
        int[] counts = new int[names.size()];
        for (int c : owner) {
            counts[c]++;
        }
        List<String> tally = new ArrayList<>();
        List<String> skipped = new ArrayList<>();
        for (int c = 0; c < names.size(); c++) {
            if (counts[c] > 0) {
                tally.add(names.get(c) + " " + counts[c]);
            }
            if (ignored[c]) {
                skipped.add(names.get(c));
            }
        }
        if (anyIgnored) {
            t.note("With " + String.join(", ", skipped)
                    + " ignored, the lines it only changed lead back to the commits that wrote them. Lines blamed: "
                    + String.join(", ", tally));
        } else {
            t.note("Lines blamed: " + String.join(", ", tally)
                    + ". Each line is blamed on the last commit that changed it, whatever the change was");
        }
    }
}
