// Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
// not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
// matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
// node of the same kind that shares the largest part of its children. What the matching leaves over is
// the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
// update, and a matched node in another place is a move.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class SyntaxTreeDiff {
    private SyntaxTreeDiff() {}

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

    /**
     * A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty, and
     * children in order. The hash of a node covers its whole subtree.
     */
    public static final class Tree {
        final int[] parent; // every parent comes before its children
        final String[] kind;
        final String[] name;
        final List<List<Integer>> children = new ArrayList<>();
        final long[] hash;

        public Tree(Json spec) {
            int count = spec.size();
            parent = new int[count];
            kind = new String[count];
            name = new String[count];
            for (int k = 0; k < count; k++) {
                Json node = spec.get(k);
                parent[k] = node.get(0).asInt();
                kind[k] = node.get(1).asString();
                name[k] = node.get(2).asString();
                children.add(new ArrayList<>());
            }
            for (int k = 1; k < count; k++) {
                children.get(parent[k]).add(k);
            }
            hash = new long[count];
            for (int k = count - 1; k >= 0; k--) {
                StringBuilder text = new StringBuilder(kind[k] + ":" + name[k]);
                for (int child : children.get(k)) {
                    text.append(",").append(hash[child]);
                }
                hash[k] = fnv1a(text.toString());
            }
        }

        public int size() {
            return parent.length;
        }

        public List<Integer> children(int k) {
            return children.get(k);
        }

        public String label(int k) {
            return name[k].isEmpty() ? kind[k] : name[k];
        }
    }

    public static List<TracedNode> draw(Tree tree, TracedNodes nodes) {
        List<TracedNode> picture = new ArrayList<>();
        for (int k = 0; k < tree.size(); k++) {
            picture.add(nodes.create(k, tree.label(k)));
        }
        for (int k = 0; k < tree.size(); k++) {
            if (!tree.children(k).isEmpty()) {
                List<TracedNode> below = new ArrayList<>();
                for (int child : tree.children(k)) {
                    below.add(picture.get(child));
                }
                picture.get(k).setChildren(below);
            }
        }
        return picture;
    }

    /** One step of the edit script: what is done, to which old node (or -1) and which new node (or -1). */
    public record Edit(String what, int a, int b) {}

    public static final class Diff {
        private final Tree old;
        private final Tree fresh;
        private final List<TracedNode> oldPicture;
        private final List<TracedNode> newPicture;
        private final TracedGrid script;
        private final int[] toNew; // the new node each old node is matched with, or -1
        private final int[] toOld;
        private final List<Edit> edits = new ArrayList<>();

        public Diff(Tree old, Tree fresh, List<TracedNode> oldPicture, List<TracedNode> newPicture, TracedGrid script) {
            this.old = old;
            this.fresh = fresh;
            this.oldPicture = oldPicture;
            this.newPicture = newPicture;
            this.script = script;
            this.toNew = new int[old.size()];
            this.toOld = new int[fresh.size()];
            Arrays.fill(toNew, -1);
            Arrays.fill(toOld, -1);
        }

        private void pair(int a, int b, String state) {
            toNew[a] = b;
            toOld[b] = a;
            oldPicture.get(a).mark(state);
            newPicture.get(b).mark(state);
        }

        /** Two identical subtrees: every node is matched with the node in the same place. */
        private void pairSubtrees(int a, int b) {
            pair(a, b, "done");
            for (int i = 0; i < old.children(a).size(); i++) {
                pairSubtrees(old.children(a).get(i), fresh.children(b).get(i));
            }
        }

        /** Is nothing in the subtree of new node b matched yet? */
        private boolean untouched(int b) {
            if (toOld[b] >= 0) {
                return false;
            }
            for (int child : fresh.children(b)) {
                if (!untouched(child)) {
                    return false;
                }
            }
            return true;
        }

        /**
         * Match the subtree of old node a whole if the new tree holds the same subtree, and look inside it
         * if not. A single leaf says too little to be matched this way, unless it is the root.
         */
        private void topDown(int a) {
            if (!old.children(a).isEmpty() || old.parent[a] < 0) {
                for (int b = 0; b < fresh.size(); b++) {
                    if (fresh.hash[b] == old.hash[a] && untouched(b)) {
                        pairSubtrees(a, b);
                        return;
                    }
                }
            }
            for (int child : old.children(a)) {
                topDown(child);
            }
        }

        /**
         * How many children of old node a have a counterpart among the children of new node b: the child
         * they are matched with, or an identical leaf that is still free.
         */
        private int common(int a, int b) {
            List<Integer> kids = fresh.children(b);
            boolean[] taken = new boolean[kids.size()];
            int count = 0;
            for (int child : old.children(a)) {
                if (toNew[child] >= 0) {
                    if (fresh.parent[toNew[child]] == b) {
                        count++;
                    }
                    continue;
                }
                for (int j = 0; j < kids.size(); j++) {
                    int other = kids.get(j);
                    if (!taken[j] && toOld[other] < 0 && fresh.hash[other] == old.hash[child]) {
                        taken[j] = true;
                        count++;
                        break;
                    }
                }
            }
            return count;
        }

        /**
         * Nodes a and b are matched. Pair off their children that are still free: first the identical ones,
         * then those of the same kind, in order, and so on down. A pair that is not identical will show up
         * as an update.
         */
        private void adopt(int a, int b) {
            for (boolean exact : new boolean[] {true, false}) {
                for (int child : old.children(a)) {
                    if (toNew[child] >= 0) {
                        continue;
                    }
                    for (int other : fresh.children(b)) {
                        if (toOld[other] >= 0 || !fresh.kind[other].equals(old.kind[child])) {
                            continue;
                        }
                        if (exact && fresh.hash[other] != old.hash[child]) {
                            continue;
                        }
                        pair(child, other, "visited");
                        adopt(child, other);
                        break;
                    }
                }
            }
        }

        /**
         * After its children, match old node a with the free new node of the same kind that shares the
         * largest part of its children, if that is at least half.
         */
        private void bottomUp(int a) {
            for (int child : old.children(a)) {
                bottomUp(child);
            }
            if (toNew[a] >= 0 || old.children(a).isEmpty()) {
                return;
            }
            int mine = old.children(a).size();
            int best = -1;
            int bestCommon = 0;
            for (int b = 0; b < fresh.size(); b++) {
                if (toOld[b] >= 0 || !fresh.kind[b].equals(old.kind[a])) {
                    continue;
                }
                int shared = common(a, b);
                int theirs = fresh.children(b).size();
                // the share is 2 * shared / (mine + theirs); compare two shares without dividing
                if (4 * shared >= mine + theirs && (best < 0
                        || shared * (mine + fresh.children(best).size()) > bestCommon * (mine + theirs))) {
                    best = b;
                    bestCommon = shared;
                }
            }
            if (best >= 0) {
                pair(a, best, "visited");
                adopt(a, best);
            }
        }

        /**
         * Which children of new node b can stay where they are: of those that were children of old node a,
         * a longest run that is still in its old order. The others have to be moved.
         */
        private boolean[] stay(int a, int b) {
            List<Integer> kids = fresh.children(b);
            int[] was = new int[kids.size()]; // the place each child had among the children of a, or -1
            for (int j = 0; j < kids.size(); j++) {
                int partner = toOld[kids.get(j)];
                was[j] = a >= 0 && partner >= 0 && old.parent[partner] == a ? old.children(a).indexOf(partner) : -1;
            }
            int[] longest = new int[kids.size()]; // the longest rising run that ends at child j
            int[] before = new int[kids.size()];
            Arrays.fill(before, -1);
            int end = -1;
            for (int j = 0; j < kids.size(); j++) {
                if (was[j] < 0) {
                    continue;
                }
                longest[j] = 1;
                for (int i = 0; i < j; i++) {
                    if (was[i] >= 0 && was[i] < was[j] && longest[i] + 1 > longest[j]) {
                        longest[j] = longest[i] + 1;
                        before[j] = i;
                    }
                }
                if (end < 0 || longest[j] > longest[end]) {
                    end = j;
                }
            }
            boolean[] keep = new boolean[kids.size()];
            while (end >= 0) {
                keep[end] = true;
                end = before[end];
            }
            return keep;
        }

        private void edit(String what, int a, int b, String text, String state) {
            edits.add(new Edit(what, a, b));
            if (a >= 0) {
                oldPicture.get(a).mark(state);
            }
            if (b >= 0) {
                newPicture.get(b).mark(state);
            }
            int row = script.addRow(text);
            script.set(row, 0, edits.size());
        }

        /** Write the edits that produce new node b and everything below it. */
        private void describe(int b, boolean stays) {
            int a = toOld[b];
            if (a < 0) {
                edit("insert", -1, b, "insert " + fresh.label(b), "target");
            } else {
                if (!old.name[a].equals(fresh.name[b])) {
                    edit("update", a, b, "update " + old.label(a) + " to " + fresh.label(b), "path");
                }
                if (!stays) {
                    edit("move", a, b, "move " + fresh.label(b), "frontier");
                }
            }
            boolean[] keep = stay(a, b);
            for (int j = 0; j < fresh.children(b).size(); j++) {
                describe(fresh.children(b).get(j), keep[j]);
            }
        }

        /** Delete what is left of the old tree: the nodes nothing was matched with, children first. */
        private void remove(int a) {
            for (int child : old.children(a)) {
                remove(child);
            }
            if (toNew[a] < 0) {
                edit("delete", a, -1, "delete " + old.label(a), "target");
            }
        }

        public List<Edit> run() {
            topDown(0);
            bottomUp(0);
            describe(0, toOld[0] == 0);
            remove(0);
            return edits;
        }
    }

    private static List<String> linesOf(Json list) {
        List<String> lines = new ArrayList<>();
        for (Json line : list.asList()) {
            lines.add(line.asString());
        }
        return lines;
    }

    /** The length of a longest common subsequence of two lists of lines: what a line diff keeps. */
    public static int commonLines(List<String> a, List<String> b) {
        int[][] longest = new int[a.size() + 1][b.size() + 1];
        for (int i = a.size() - 1; i >= 0; i--) {
            for (int j = b.size() - 1; j >= 0; j--) {
                if (a.get(i).equals(b.get(j))) {
                    longest[i][j] = longest[i + 1][j + 1] + 1;
                } else {
                    longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
                }
            }
        }
        return longest[0][0];
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Matched: an identical subtree");
        t.legend("visited", "Matched: same kind, enough children in common");
        t.legend("path", "Update: same node, new name");
        t.legend("frontier", "Move: same node, new place");
        t.legend("target", "Inserted or deleted");
        Tree old = new Tree(input.get("old"));
        Tree fresh = new Tree(input.get("new"));
        List<TracedNode> oldPicture = draw(old, t.nodes("old tree", "tree"));
        List<TracedNode> newPicture = draw(fresh, t.nodes("new tree", "tree"));
        TracedGrid script = t.table("edit script", List.of(), List.of("step"));
        List<Edit> edits = new Diff(old, fresh, oldPicture, newPicture, script).run();
        List<String> oldLines = linesOf(input.get("old_lines"));
        List<String> newLines = linesOf(input.get("new_lines"));
        int kept = commonLines(oldLines, newLines);
        int removed = oldLines.size() - kept;
        int added = newLines.size() - kept;
        t.set("tree diff: edits", edits.size());
        t.set("line diff: lines removed", removed);
        t.set("line diff: lines added", added);
        boolean onlyWhole = true;
        for (Edit edit : edits) {
            if (!edit.what().equals("insert") && !edit.what().equals("delete")) {
                onlyWhole = false;
            }
        }
        if (edits.isEmpty()) {
            t.note("The trees are the same: nothing to do");
        } else if (onlyWhole && edits.size() == old.size() + fresh.size()) {
            t.note("Nothing could be matched: the tree diff deletes all " + old.size() + " old nodes and inserts all "
                    + fresh.size() + " new ones, and says no more than the line diff does");
        } else {
            t.note("The tree diff is " + edits.size() + " edit" + (edits.size() != 1 ? "s" : "")
                    + ". A line diff of the same change removes " + removed + " line" + (removed != 1 ? "s" : "")
                    + " and adds " + added);
        }
    }
}
