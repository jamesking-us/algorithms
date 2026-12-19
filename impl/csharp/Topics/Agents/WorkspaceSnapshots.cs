// Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
// once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
// root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
// taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
// branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
// not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class WorkspaceSnapshots
{
    private const int Files = 0, Copied = 1, Full = 2; // the columns of the cost table

    /// <summary>A file or a directory in one or more versions of the workspace. Never changed once the
    /// step that made it is over.</summary>
    public sealed class Entry(string name, int version, List<Entry>? children, int madeIn, TracedNode node)
    {
        public string Name { get; } = name;
        public int Version { get; } = version; // of a file's content; 0 for a directory
        public List<Entry>? Children { get; } = children; // null for a file
        public int MadeIn { get; } = madeIn; // the step that made this entry
        public TracedNode Node { get; } = node; // its picture
    }

    public sealed class Workspace
    {
        private readonly TracedNodes _nodes;

        /// <summary>Every entry that still exists, in the order made.</summary>
        public List<Entry> All { get; private set; } = [];
        public int Step { get; private set; }

        /// <summary>The entries the last step made.</summary>
        public List<Entry> Fresh { get; private set; } = [];
        public Entry Current { get; private set; }
        public List<Entry> Snapshots { get; } = [];

        public Workspace(Tracer t, JsonElement spec)
        {
            _nodes = t.Nodes("workspace", "tree");
            Current = Build(spec);
            _nodes.Pointer("head", Current.Node);
        }

        private Entry Make(string name, int version, List<Entry>? children)
        {
            var entry = new Entry(name, version, children, Step, _nodes.Create(version, name));
            if (children is not null)
            {
                entry.Node.SetChildren(children.Select(child => child.Node));
            }
            All.Add(entry);
            return entry;
        }

        private Entry Build(JsonElement spec)
        {
            string name = spec.GetProperty("name").GetString()!;
            if (!spec.TryGetProperty("children", out JsonElement children))
            {
                return Make(name, 1, null);
            }
            var built = new List<Entry>();
            foreach (JsonElement child in children.EnumerateArray())
            {
                built.Add(Build(child));
            }
            return Make(name, 0, built);
        }

        /// <summary>The number of entries in the tree under `entry`: what a full copy would have to
        /// make.</summary>
        public int Count(Entry entry)
        {
            int total = 1;
            if (entry.Children is not null)
            {
                foreach (Entry child in entry.Children)
                {
                    total += Count(child);
                }
            }
            return total;
        }

        /// <summary>Remember the current tree. Nothing is copied: a snapshot is its root. Returns its
        /// number; if nothing has changed since the last snapshot, that one is returned.</summary>
        public int Snapshot()
        {
            for (int k = 0; k < Snapshots.Count; k++)
            {
                if (ReferenceEquals(Snapshots[k], Current))
                {
                    return k;
                }
            }
            Snapshots.Add(Current);
            Current.Node.Note($"s{Snapshots.Count - 1}");
            return Snapshots.Count - 1;
        }

        public void BeginStep()
        {
            foreach (Entry entry in Fresh)
            {
                entry.Node.Mark("idle");
            }
            Fresh = [];
            Step++;
        }

        /// <summary>Give the file at `path` new content, in a new version of the tree.</summary>
        public void Write(string[] path)
        {
            Entry root = Write(Current, path, 0);
            if (!ReferenceEquals(root, Current))
            {
                Current = root;
                _nodes.Pointer("head", root.Node);
            }
        }

        /// <summary>A version of `entry` in which the file at path[depth..] is new. Entries this step has
        /// already made are its own to change; anything older is copied, sharing all its other
        /// children.</summary>
        private Entry Write(Entry entry, string[] path, int depth)
        {
            if (depth == path.Length)
            {
                Entry leaf = Make(entry.Name, entry.Version + 1, null);
                leaf.Node.Note($"v{leaf.Version}");
                MarkFresh(leaf);
                return leaf;
            }
            List<Entry> children = entry.Children!;
            int k = 0;
            while (children[k].Name != path[depth])
            {
                k++;
            }
            Entry changed = Write(children[k], path, depth + 1);
            if (entry.MadeIn == Step)
            {
                if (!ReferenceEquals(changed, children[k]))
                {
                    children[k] = changed;
                    entry.Node.SetChildren(children.Select(child => child.Node));
                }
                return entry;
            }
            var copied = new List<Entry>(children) { [k] = changed };
            Entry copy = Make(entry.Name, 0, copied);
            MarkFresh(copy);
            return copy;
        }

        private void MarkFresh(Entry entry)
        {
            entry.Node.Mark("frontier");
            Fresh.Add(entry);
        }

        /// <summary>Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree
        /// reaches any more are released. Returns how many were.</summary>
        public int Rewind(int snapshot)
        {
            Current = Snapshots[snapshot];
            _nodes.Pointer("head", Current.Node);
            var reached = new List<Entry>();
            foreach (Entry root in Snapshots)
            {
                Reach(root, reached);
            }
            var kept = new List<Entry>();
            int released = 0;
            foreach (Entry entry in All)
            {
                if (Holds(reached, entry))
                {
                    kept.Add(entry);
                }
                else
                {
                    _nodes.Free(entry.Node);
                    released++;
                }
            }
            All = kept;
            Fresh = Fresh.Where(entry => Holds(kept, entry)).ToList();
            return released;
        }

        private static void Reach(Entry entry, List<Entry> reached)
        {
            if (Holds(reached, entry))
            {
                return;
            }
            reached.Add(entry);
            if (entry.Children is not null)
            {
                foreach (Entry child in entry.Children)
                {
                    Reach(child, reached);
                }
            }
        }

        /// <summary>Every file under `entry` with the version of its content, untraced.</summary>
        public void FilesUnder(Entry entry, string path, List<(string Path, int Version)> found)
        {
            if (entry.Children is null)
            {
                found.Add((path, entry.Version));
                return;
            }
            foreach (Entry child in entry.Children)
            {
                FilesUnder(child, path == "" ? child.Name : $"{path}/{child.Name}", found);
            }
        }
    }

    private static bool Holds(List<Entry> entries, Entry entry) => entries.Any(other => ReferenceEquals(other, entry));

    /// <summary>Carry out the scripted steps. Return the entries copied in all and what full copies would
    /// have cost.</summary>
    private static (int Copied, int Full) RunSteps(Workspace workspace, JsonElement steps, TracedGrid cost,
        TracedGrid? outbox, Tracer t)
    {
        int copiedTotal = 0;
        int fullTotal = 0;
        var sentRows = new List<int>(); // rows of the outbox
        var sentAfter = new List<int>(); // the snapshot each message was sent after
        int shown = 0; // the number of snapshots last shown
        foreach (JsonElement step in steps.EnumerateArray())
        {
            string kind = step.GetProperty("do").GetString()!;
            if (kind == "rewind")
            {
                int to = step.GetProperty("to").GetInt32();
                bool keep = step.GetProperty("keep").GetBoolean();
                if (keep)
                {
                    int kept = workspace.Snapshot();
                    t.Note($"Keep this attempt as snapshot s{kept}, then go back to s{to} to try another way");
                    shown = workspace.Snapshots.Count;
                    t.Set("snapshots", shown);
                }
                int released = workspace.Rewind(to);
                if (!keep)
                {
                    t.Note($"Rewind to s{to}: the pointer moves back, and the {released} entries only the "
                        + "abandoned step made are released");
                }
                int stillSent = 0;
                for (int k = 0; k < sentRows.Count; k++)
                {
                    if (sentAfter[k] >= to && outbox is not null)
                    {
                        outbox.Mark(sentRows[k], 0, "target");
                        stillSent++;
                    }
                }
                if (stillSent > 0)
                {
                    t.Note("What was sent after that snapshot is not in the tree: the rewind restores every file and "
                        + "leaves the message sent");
                }
                continue;
            }
            int before = workspace.Snapshot();
            if (workspace.Snapshots.Count != shown)
            {
                shown = workspace.Snapshots.Count;
                t.Set("snapshots", shown);
            }
            workspace.BeginStep();
            if (kind == "send" && outbox is not null)
            {
                int sentRow = outbox.AddRow(step.GetProperty("text").GetString()!);
                outbox.Set(sentRow, 0, workspace.Step);
                sentRows.Add(sentRow);
                sentAfter.Add(before);
                continue;
            }
            int full = workspace.Count(workspace.Current);
            JsonElement paths = step.GetProperty("paths");
            foreach (JsonElement path in paths.EnumerateArray())
            {
                workspace.Write(path.GetString()!.Split('/'));
            }
            int copied = workspace.Fresh.Count;
            int row = cost.AddRow($"step {workspace.Step}: {step.GetProperty("what").GetString()}");
            cost.Set(row, Files, paths.GetArrayLength());
            cost.Set(row, Copied, copied);
            cost.Set(row, Full, full);
            copiedTotal += copied;
            fullTotal += full;
            if (copied == full)
            {
                t.Note($"Every file changed, so every directory above them is copied too: {copied} new entries, the "
                    + "same as a full copy. Nothing is shared with the snapshot");
            }
        }
        return (copiedTotal, fullTotal);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "New in this step");
        t.Legend("target", "Outside the workspace: a rewind cannot undo it");
        var workspace = new Workspace(t, input.GetProperty("workspace"));
        TracedGrid cost = t.Table("cost", [], ["files written", "entries copied", "full copy"]);
        JsonElement steps = input.GetProperty("steps");
        bool sends = steps.EnumerateArray().Any(step => step.GetProperty("do").GetString() == "send");
        TracedGrid? outbox = sends ? t.Table("sent messages", [], ["step"]) : null;
        var (copied, full) = RunSteps(workspace, steps, cost, outbox, t);
        t.Set("entries copied in all", copied);
        t.Set("full copies would be", full);
        var files = new List<(string Path, int Version)>();
        workspace.FilesUnder(workspace.Current, "", files);
        List<string> changed = files.Where(file => file.Version > 1).Select(file => $"{file.Path} v{file.Version}").ToList();
        var versions = new List<Entry>(workspace.Snapshots);
        if (!Holds(versions, workspace.Current))
        {
            versions.Add(workspace.Current);
        }
        int held = versions.Sum(root => workspace.Count(root));
        t.Note($"The workspace ends with {(changed.Count > 0 ? string.Join(", ", changed) : "every file as it began")}. The "
            + $"{versions.Count} versions still kept (the snapshots and the workspace as it is now) are held in "
            + $"{workspace.All.Count} entries; as separate copies they would take {held}");
    }
}
