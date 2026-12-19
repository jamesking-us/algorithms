// Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
// once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
// root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
// taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
// branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
// not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class WorkspaceSnapshots {
    private WorkspaceSnapshots() {}

    private static final int FILES = 0, COPIED = 1, FULL = 2; // the columns of the cost table

    /**
     * A file or a directory in one or more versions of the workspace. Never changed once the step that
     * made it is over.
     */
    public static final class Entry {
        final String name;
        final int version; // of a file's content; 0 for a directory
        final List<Entry> children; // null for a file
        final int madeIn; // the step that made this entry
        final TracedNode node; // its picture

        Entry(String name, int version, List<Entry> children, int madeIn, TracedNode node) {
            this.name = name;
            this.version = version;
            this.children = children;
            this.madeIn = madeIn;
            this.node = node;
        }
    }

    /** A file's path and the version of its content. */
    public record FileVersion(String path, int version) {}

    /** The entries copied in all and what full copies would have cost. */
    public record Totals(int copied, int full) {}

    private static boolean holds(List<Entry> entries, Entry entry) {
        for (Entry other : entries) {
            if (other == entry) {
                return true;
            }
        }
        return false;
    }

    private static List<TracedNode> pictures(List<Entry> children) {
        List<TracedNode> nodes = new ArrayList<>();
        for (Entry child : children) {
            nodes.add(child.node);
        }
        return nodes;
    }

    public static final class Workspace {
        private final TracedNodes nodes;
        List<Entry> all = new ArrayList<>(); // every entry that still exists, in the order made
        int step = 0;
        List<Entry> fresh = new ArrayList<>(); // the entries the last step made
        Entry current;
        final List<Entry> snapshots = new ArrayList<>();

        public Workspace(Tracer t, Json spec) {
            nodes = t.nodes("workspace", "tree");
            current = build(spec);
            nodes.pointer("head", current.node);
        }

        private Entry make(String name, int version, List<Entry> children) {
            Entry entry = new Entry(name, version, children, step, nodes.create(version, name));
            if (children != null) {
                entry.node.setChildren(pictures(children));
            }
            all.add(entry);
            return entry;
        }

        private Entry build(Json spec) {
            String name = spec.get("name").asString();
            if (!spec.has("children")) {
                return make(name, 1, null);
            }
            List<Entry> children = new ArrayList<>();
            for (Json child : spec.get("children").asList()) {
                children.add(build(child));
            }
            return make(name, 0, children);
        }

        /** The number of entries in the tree under `entry`: what a full copy would have to make. */
        public int count(Entry entry) {
            int total = 1;
            if (entry.children != null) {
                for (Entry child : entry.children) {
                    total += count(child);
                }
            }
            return total;
        }

        /**
         * Remember the current tree. Nothing is copied: a snapshot is its root. Returns its number; if
         * nothing has changed since the last snapshot, that one is returned.
         */
        public int snapshot() {
            for (int k = 0; k < snapshots.size(); k++) {
                if (snapshots.get(k) == current) {
                    return k;
                }
            }
            snapshots.add(current);
            current.node.note("s" + (snapshots.size() - 1));
            return snapshots.size() - 1;
        }

        public void beginStep() {
            for (Entry entry : fresh) {
                entry.node.mark("idle");
            }
            fresh = new ArrayList<>();
            step++;
        }

        /** Give the file at `path` new content, in a new version of the tree. */
        public void write(String[] path) {
            Entry root = write(current, path, 0);
            if (root != current) {
                current = root;
                nodes.pointer("head", root.node);
            }
        }

        /**
         * A version of `entry` in which the file at path[depth..] is new. Entries this step has already
         * made are its own to change; anything older is copied, sharing all its other children.
         */
        private Entry write(Entry entry, String[] path, int depth) {
            if (depth == path.length) {
                Entry leaf = make(entry.name, entry.version + 1, null);
                leaf.node.note("v" + leaf.version);
                markFresh(leaf);
                return leaf;
            }
            int k = 0;
            while (!entry.children.get(k).name.equals(path[depth])) {
                k++;
            }
            Entry changed = write(entry.children.get(k), path, depth + 1);
            if (entry.madeIn == step) {
                if (changed != entry.children.get(k)) {
                    entry.children.set(k, changed);
                    entry.node.setChildren(pictures(entry.children));
                }
                return entry;
            }
            List<Entry> children = new ArrayList<>(entry.children);
            children.set(k, changed);
            Entry copy = make(entry.name, 0, children);
            markFresh(copy);
            return copy;
        }

        private void markFresh(Entry entry) {
            entry.node.mark("frontier");
            fresh.add(entry);
        }

        /**
         * Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree reaches
         * any more are released. Returns how many were.
         */
        public int rewind(int snapshot) {
            current = snapshots.get(snapshot);
            nodes.pointer("head", current.node);
            List<Entry> reached = new ArrayList<>();
            for (Entry root : snapshots) {
                reach(root, reached);
            }
            List<Entry> kept = new ArrayList<>();
            int released = 0;
            for (Entry entry : all) {
                if (holds(reached, entry)) {
                    kept.add(entry);
                } else {
                    nodes.free(entry.node);
                    released++;
                }
            }
            all = kept;
            List<Entry> stillFresh = new ArrayList<>();
            for (Entry entry : fresh) {
                if (holds(kept, entry)) {
                    stillFresh.add(entry);
                }
            }
            fresh = stillFresh;
            return released;
        }

        private void reach(Entry entry, List<Entry> reached) {
            if (holds(reached, entry)) {
                return;
            }
            reached.add(entry);
            if (entry.children != null) {
                for (Entry child : entry.children) {
                    reach(child, reached);
                }
            }
        }

        /** Every file under `entry` with the version of its content, untraced. */
        public void files(Entry entry, String path, List<FileVersion> found) {
            if (entry.children == null) {
                found.add(new FileVersion(path, entry.version));
                return;
            }
            for (Entry child : entry.children) {
                files(child, path.isEmpty() ? child.name : path + "/" + child.name, found);
            }
        }
    }

    /** Carry out the scripted steps. `outbox` may be null. */
    private static Totals runSteps(Workspace workspace, Json steps, TracedGrid cost, TracedGrid outbox, Tracer t) {
        int copiedTotal = 0;
        int fullTotal = 0;
        List<Integer> sentRows = new ArrayList<>(); // rows of the outbox
        List<Integer> sentAfter = new ArrayList<>(); // the snapshot each message was sent after
        int shown = 0; // the number of snapshots last shown
        for (Json step : steps.asList()) {
            String kind = step.get("do").asString();
            if (kind.equals("rewind")) {
                int to = step.get("to").asInt();
                boolean keep = step.get("keep").asBoolean();
                if (keep) {
                    int kept = workspace.snapshot();
                    t.note("Keep this attempt as snapshot s" + kept + ", then go back to s" + to + " to try another way");
                    shown = workspace.snapshots.size();
                    t.set("snapshots", shown);
                }
                int released = workspace.rewind(to);
                if (!keep) {
                    t.note("Rewind to s" + to + ": the pointer moves back, and the " + released
                            + " entries only the abandoned step made are released");
                }
                int stillSent = 0;
                for (int k = 0; k < sentRows.size(); k++) {
                    if (sentAfter.get(k) >= to && outbox != null) {
                        outbox.mark(sentRows.get(k), 0, "target");
                        stillSent++;
                    }
                }
                if (stillSent > 0) {
                    t.note("What was sent after that snapshot is not in the tree: the rewind restores every file and "
                            + "leaves the message sent");
                }
                continue;
            }
            int before = workspace.snapshot();
            if (workspace.snapshots.size() != shown) {
                shown = workspace.snapshots.size();
                t.set("snapshots", shown);
            }
            workspace.beginStep();
            if (kind.equals("send") && outbox != null) {
                int sentRow = outbox.addRow(step.get("text").asString());
                outbox.set(sentRow, 0, workspace.step);
                sentRows.add(sentRow);
                sentAfter.add(before);
                continue;
            }
            int full = workspace.count(workspace.current);
            Json paths = step.get("paths");
            for (Json path : paths.asList()) {
                workspace.write(path.asString().split("/"));
            }
            int copied = workspace.fresh.size();
            int row = cost.addRow("step " + workspace.step + ": " + step.get("what").asString());
            cost.set(row, FILES, paths.size());
            cost.set(row, COPIED, copied);
            cost.set(row, FULL, full);
            copiedTotal += copied;
            fullTotal += full;
            if (copied == full) {
                t.note("Every file changed, so every directory above them is copied too: " + copied
                        + " new entries, the same as a full copy. Nothing is shared with the snapshot");
            }
        }
        return new Totals(copiedTotal, fullTotal);
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "New in this step");
        t.legend("target", "Outside the workspace: a rewind cannot undo it");
        Workspace workspace = new Workspace(t, input.get("workspace"));
        TracedGrid cost = t.table("cost", List.of(), List.of("files written", "entries copied", "full copy"));
        boolean sends = false;
        for (Json step : input.get("steps").asList()) {
            sends = sends || step.get("do").asString().equals("send");
        }
        TracedGrid outbox = sends ? t.table("sent messages", List.of(), List.of("step")) : null;
        Totals totals = runSteps(workspace, input.get("steps"), cost, outbox, t);
        t.set("entries copied in all", totals.copied());
        t.set("full copies would be", totals.full());
        List<FileVersion> files = new ArrayList<>();
        workspace.files(workspace.current, "", files);
        List<String> changed = new ArrayList<>();
        for (FileVersion file : files) {
            if (file.version() > 1) {
                changed.add(file.path() + " v" + file.version());
            }
        }
        List<Entry> versions = new ArrayList<>(workspace.snapshots);
        if (!holds(versions, workspace.current)) {
            versions.add(workspace.current);
        }
        int held = 0;
        for (Entry root : versions) {
            held += workspace.count(root);
        }
        t.note("The workspace ends with " + (changed.isEmpty() ? "every file as it began" : String.join(", ", changed))
                + ". The " + versions.size()
                + " versions still kept (the snapshots and the workspace as it is now) are held in " + workspace.all.size()
                + " entries; as separate copies they would take " + held);
    }
}
