// Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
// commit both lines of history share, by walking back through parents. Then replay each commit of the
// branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
// tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
// whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
// instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Rebase {
    private Rebase() {}

    /**
     * 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. Java has no
     * unsigned 32-bit type, so the hash is held in a long.
     */
    public static long fnv1a(String text) {
        long h = 2166136261L;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * 16777619L) % 4294967296L;
        }
        return h;
    }

    /** A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits. */
    public static String hex4(long h) {
        int folded = (int) ((h >> 16) ^ (h % 65536));
        String digits = "0123456789abcdef";
        StringBuilder out = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            out.append(digits.charAt((folded >> shift) % 16));
        }
        return out.toString();
    }

    /**
     * Commits, each with one parent (-1 for the first), the file as it is at that commit, and an id that is
     * the hash of the parent's id, the file and the message. A merge commit has a second parent.
     */
    public static final class History {
        final List<String> names = new ArrayList<>();
        final List<Integer> parent = new ArrayList<>();
        final List<Integer> other = new ArrayList<>(); // the second parent of a merge commit, or -1
        final List<String> files = new ArrayList<>();
        final List<String> ids = new ArrayList<>();
        TracedGraph picture = null;

        public int size() {
            return names.size();
        }

        public String name(int commit) {
            return names.get(commit);
        }

        public int parent(int commit) {
            return parent.get(commit);
        }

        public int other(int commit) {
            return other.get(commit);
        }

        public String file(int commit) {
            return files.get(commit);
        }

        public String id(int commit) {
            return ids.get(commit);
        }

        public int indexOf(String name) {
            return names.indexOf(name);
        }

        public int add(String name, int parent, String file, String message) {
            return add(name, parent, file, message, -1);
        }

        public int add(String name, int parent, String file, String message, int other) {
            String above = parent >= 0 ? ids.get(parent) : "";
            if (other >= 0) {
                above += "+" + ids.get(other);
            }
            names.add(name);
            this.parent.add(parent);
            this.other.add(other);
            files.add(file);
            ids.add(hex4(fnv1a(above + "|" + file + "|" + message)));
            return names.size() - 1;
        }

        void mark(int commit, String state) {
            if (picture != null) {
                picture.markNode(commit, state);
            }
        }
    }

    /**
     * Line `side` up with `base` along a longest common subsequence. Return, for each line of the base, the
     * line of `side` it is matched with, or -1 if the side changed or deleted it.
     */
    public static int[] align(String base, String side) {
        int n = base.length();
        int m = side.length();
        int[][] longest = new int[n + 1][m + 1]; // longest[i][j]: the most lines base[i..] and side[j..] share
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

    /** A run of lines as it is named in a caption. */
    private static String show(String lines) {
        return lines.isEmpty() ? "nothing" : lines;
    }

    /**
     * Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base is `before`.
     * Return how many regions of the tip were changed, or -1 at a conflict.
     */
    public static int replay(TracedText before, TracedText after, TracedText tip, Tracer t) {
        String base = before.toString();
        String theirs = after.toString();
        String ours = tip.toString();
        int[] inOurs = align(base, ours);
        int[] inTheirs = align(base, theirs);
        int n = base.length();
        int b = 0; // how far the walk has come in the base, in the tip and in the commit
        int o = 0;
        int th = 0;
        int shift = 0; // how much longer the tip has grown through the regions already applied
        int applied = 0;
        while (b < n || o < ours.length() || th < theirs.length()) {
            int end = b;
            while (end < n && (inOurs[end] < 0 || inTheirs[end] < 0)) {
                end++;
            }
            int ourEnd = end < n ? inOurs[end] : ours.length();
            int theirEnd = end < n ? inTheirs[end] : theirs.length();
            if (end == b && ourEnd == o && theirEnd == th) { // a line all three have: step over it
                b++;
                o++;
                th++;
                continue;
            }
            String was = base.substring(b, end);
            String mine = ours.substring(o, ourEnd);
            String changed = theirs.substring(th, theirEnd);
            if (!changed.equals(was)) { // the commit changed this region
                for (int k = th; k < theirEnd; k++) {
                    after.mark(k, "frontier");
                }
                if (mine.equals(was)) {
                    tip.splice(o + shift, ourEnd - o, changed);
                    for (int k = 0; k < changed.length(); k++) {
                        tip.mark(o + shift + k, "done");
                    }
                    shift += changed.length() - (ourEnd - o);
                    applied++;
                } else if (!mine.equals(changed)) {
                    for (int k = o + shift; k < ourEnd + shift; k++) {
                        tip.mark(k, "target");
                    }
                    t.note("Conflict: the commit turns " + show(was) + " into " + show(changed)
                            + ", but the new base has " + show(mine) + " there");
                    return -1;
                }
            }
            b = end;
            o = ourEnd;
            th = theirEnd;
        }
        return applied;
    }

    /**
     * The nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then walk back
     * from `b` to the first marked commit.
     */
    public static int mergeBase(History h, int a, int b) {
        boolean[] seen = new boolean[h.size()];
        int c = a;
        while (c >= 0) {
            seen[c] = true;
            h.mark(c, "visited");
            c = h.parent(c);
        }
        c = b;
        while (c >= 0 && !seen[c]) {
            h.mark(c, "frontier");
            c = h.parent(c);
        }
        if (c >= 0) {
            h.mark(c, "pivot");
        }
        return c;
    }

    /** Show another version of the file on a strip. */
    private static void load(TracedText strip, String file) {
        strip.splice(0, strip.size(), file);
    }

    /**
     * Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip of the
     * branch, or -1 if the replay stopped at a conflict.
     */
    public static int rebase(History h, int branch, int onto, TracedText before, TracedText after, TracedText tip,
            Tracer t) {
        int base = mergeBase(h, onto, branch);
        t.set("merge base", base >= 0 ? h.name(base) : "none");
        if (base == onto) {
            t.note(h.name(branch) + " already starts from " + h.name(onto) + ": there is nothing to replay");
            return branch;
        }
        List<Integer> todo = new ArrayList<>(); // the commits to replay, oldest first
        for (int c = branch; c != base; c = h.parent(c)) {
            todo.add(0, c);
        }
        int at = onto;
        for (int c : todo) {
            h.mark(c, "active");
            t.set("replaying", h.name(c));
            load(before, h.parent(c) >= 0 ? h.file(h.parent(c)) : "");
            load(after, h.file(c));
            int applied = replay(before, after, tip, t);
            if (applied < 0) {
                h.mark(c, "target");
                return -1;
            }
            if (applied == 0) {
                h.mark(c, "tree");
                t.note("The change of " + h.name(c) + " is already in the new base: it is dropped");
                continue;
            }
            at = h.add(h.name(c) + "'", at, tip.toString(), h.name(c));
            h.mark(at, "done");
            h.mark(c, "path");
            t.note(h.name(at) + " makes the change of " + h.name(c) + " on a new parent, so it is a new commit: id "
                    + h.id(at) + ", where " + h.name(c) + " is " + h.id(c));
        }
        return at;
    }

    /**
     * Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as the base.
     * Return the merge commit, or -1 at a conflict.
     */
    public static int merge(History h, int branch, int onto, TracedText before, TracedText after, TracedText tip,
            Tracer t) {
        int base = mergeBase(h, onto, branch);
        t.set("merge base", base >= 0 ? h.name(base) : "none");
        if (base == onto || base == branch) {
            t.note("One tip is an ancestor of the other: there is nothing to merge");
            return base == onto ? branch : onto;
        }
        load(before, base >= 0 ? h.file(base) : "");
        load(after, h.file(branch));
        if (replay(before, after, tip, t) < 0) {
            h.mark(branch, "target");
            return -1;
        }
        int made = h.add("m", onto, tip.toString(), "merge", branch);
        h.mark(made, "done");
        return made;
    }

    /**
     * The history as a picture: the line that leads to `onto`, and anything made by the run, in one row, and
     * the other commits in a row below; a commit sits one column to the right of its parent.
     */
    private static Json drawing(History h, int onto, int firstNew) {
        int count = h.size();
        boolean[] upper = new boolean[count];
        for (int k = firstNew; k < count; k++) {
            upper[k] = true;
        }
        for (int c = onto; c >= 0; c = h.parent(c)) {
            upper[c] = true;
        }
        int[] column = new int[count];
        int columns = 1;
        for (int k = 0; k < count; k++) {
            if (h.parent(k) >= 0) {
                column[k] = column[h.parent(k)] + 1;
            }
            columns = Math.max(columns, column[k] + 1);
        }
        List<String> nodes = new ArrayList<>();
        List<String> edges = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            double x = (2.0 * column[k] + 1) / (2.0 * columns);
            nodes.add("{\"label\": \"" + h.name(k) + "\", \"x\": " + x + ", \"y\": " + (upper[k] ? 0.25 : 0.8) + "}");
            if (h.parent(k) >= 0) {
                edges.add("[" + k + ", " + h.parent(k) + "]");
            }
            if (h.other(k) >= 0) {
                edges.add("[" + k + ", " + h.other(k) + "]");
            }
        }
        return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes) + "], \"edges\": ["
                + String.join(", ", edges) + "]}");
    }

    private static History read(Json input) {
        History h = new History();
        for (Json commit : input.get("commits").asList()) {
            String above = commit.get("parent").asString();
            String name = commit.get("name").asString();
            h.add(name, above.isEmpty() ? -1 : h.indexOf(above), commit.get("file").asString(), name);
        }
        return h;
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Not made yet");
        t.legend("visited", "Ancestor of the new base");
        t.legend("frontier", "On the branch only");
        t.legend("pivot", "Merge base");
        t.legend("active", "Being replayed");
        t.legend("done", "New commit, and the lines it changed");
        t.legend("path", "Replayed: the old commit is left behind");
        t.legend("tree", "Dropped: already in the new base");
        t.legend("target", "Conflict");
        boolean merging = input.get("mode").asString().equals("merge");
        History h = read(input);
        int originals = h.size();
        int branch = h.indexOf(input.get("branch").asString());
        int onto = h.indexOf(input.get("onto").asString());
        // A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
        History plan = read(input);
        Tracer quiet = Tracer.none();
        TracedText quietBefore = quiet.text("parent", "");
        TracedText quietAfter = quiet.text("commit", "");
        TracedText quietTip = quiet.text("tip", plan.file(onto));
        if (merging) {
            merge(plan, branch, onto, quietBefore, quietAfter, quietTip, quiet);
        } else {
            rebase(plan, branch, onto, quietBefore, quietAfter, quietTip, quiet);
        }
        h.picture = t.graph("history", drawing(plan, onto, originals));
        for (int k = originals; k < plan.size(); k++) {
            h.mark(k, "rejected");
        }
        TracedText before = t.text("parent", "");
        TracedText after = t.text("commit", "");
        TracedText tip = t.text("new tip", h.file(onto));
        if (merging) {
            int made = merge(h, branch, onto, before, after, tip, t);
            if (made < 0) {
                t.note("The merge stops with a conflict left to resolve by hand");
            } else if (made >= originals) {
                t.note("One new commit, m, has two parents, " + h.name(onto) + " and " + h.name(branch)
                        + ". Nothing was rewritten: every old commit is still in the history, and the history is no"
                        + " longer a line");
            }
            return;
        }
        int made = rebase(h, branch, onto, before, after, tip, t);
        int replayed = h.size() - originals;
        if (made < 0) {
            t.note("The replay stops after " + replayed + " new commit" + (replayed != 1 ? "s" : "")
                    + ". Someone has to resolve the conflict and continue, or give up and go back to "
                    + h.name(branch));
        } else if (made >= originals) {
            t.note("The branch now ends at " + h.name(made) + ", in one line after " + h.name(onto)
                    + ", as if the work had started there. The commits are new ones; the old ones are left behind"
                    + " with no branch on them");
        } else if (made == onto) {
            t.note("Every change of the branch is already in " + h.name(onto) + ": the branch now ends there");
        }
    }
}
