// Git object store: every object is kept under the hash of its own content. A blob is the content of
// one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
// parent commits and a message. Writing content that is already there finds the same hash and stores
// nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class GitObjectStore
{
    /// <summary>32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32
    /// bits.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619); // unsigned arithmetic keeps the low 32 bits
        }
        return h;
    }

    /// <summary>Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show
    /// it.</summary>
    public static int Fold16(uint h) => (int)((h >> 16) ^ (h % 65536));

    /// <summary>A 16-bit hash as four hexadecimal digits.</summary>
    public static string Hex4(int h)
    {
        const string digits = "0123456789abcdef";
        string result = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            result += digits[(h >> shift) % 16];
        }
        return result;
    }

    /// <summary>One step of the history: a commit to make.</summary>
    public sealed record Step(string Name, string Branch, List<string> Parents, List<(string Name, string Content)> Files);

    /// <summary>The objects, each found by the hash of its content. With a picture, every write is shown
    /// on it.</summary>
    public sealed class Store(TracedGraph? picture, Tracer t)
    {
        public List<int> Hashes { get; } = [];
        public List<string> Contents { get; } = [];
        public List<(int Source, int Target, string Name)> Links { get; } = []; // object, the object it names, and under which name
        public int Found { get; private set; } // how many writes found their object already stored
        private readonly List<int> _touched = []; // the objects the commit being made has written or found

        /// <summary>Store this content under its hash, unless an object with that hash is already there.
        /// Return the object's number.</summary>
        public int Put(string content)
        {
            int h = Fold16(Fnv1a(content));
            t.Set("content", content);
            t.Set("hash", Hex4(h));
            for (int k = 0; k < Hashes.Count; k++)
            {
                if (Hashes[k] == h)
                {
                    Found++;
                    Show(k, "path");
                    return k;
                }
            }
            Hashes.Add(h);
            Contents.Add(content);
            Show(Hashes.Count - 1, "done");
            return Hashes.Count - 1;
        }

        /// <summary>Record that object `source` names object `target`. This is already said by the
        /// content of `source`; the list is kept for the picture.</summary>
        public void Link(int source, int target, string name)
        {
            Links.Add((source, target, name));
            if (picture is not null)
            {
                picture.MarkEdge(source, target, "visited");
                picture.LabelEdge(source, target, name);
            }
        }

        private void Show(int k, string state)
        {
            _touched.Add(k);
            picture?.MarkNode(k, state);
        }

        /// <summary>The commit is made: what it wrote or found is now simply in the store.</summary>
        public void Settle()
        {
            if (picture is not null)
            {
                foreach (int k in _touched)
                {
                    picture.MarkNode(k, "visited");
                }
            }
            _touched.Clear();
        }
    }

    /// <summary>The files in order of name (an insertion sort), so that one directory always gives one
    /// listing.</summary>
    public static List<(string Name, string Content)> ByName(IReadOnlyList<(string Name, string Content)> files)
    {
        List<(string Name, string Content)> ordered = [.. files];
        for (int i = 1; i < ordered.Count; i++)
        {
            int j = i;
            while (j > 0 && string.CompareOrdinal(ordered[j].Name, ordered[j - 1].Name) < 0)
            {
                (ordered[j], ordered[j - 1]) = (ordered[j - 1], ordered[j]);
                j--;
            }
        }
        return ordered;
    }

    /// <summary>Write a snapshot: a blob for each file, a tree that lists them, and a commit that names
    /// the tree and the parent commits. Return the commit object's number.</summary>
    public static int Commit(Store store, string message, IReadOnlyList<(string Name, string Content)> files,
        IReadOnlyList<int> parents)
    {
        string listing = "tree";
        List<string> names = []; // for each different blob in the tree, the file names it is listed under
        List<int> blobs = [];
        foreach ((string name, string content) in ByName(files))
        {
            int blob = store.Put("blob " + content);
            listing += " " + name + "=" + Hex4(store.Hashes[blob]);
            int seen = blobs.IndexOf(blob);
            if (seen >= 0)
            {
                names[seen] += ", " + name; // two files with the same content are one blob
            }
            else
            {
                blobs.Add(blob);
                names.Add(name);
            }
        }
        int stored = store.Hashes.Count;
        int tree = store.Put(listing);
        if (tree == stored) // a new tree
        {
            for (int k = 0; k < blobs.Count; k++)
            {
                store.Link(tree, blobs[k], names[k]);
            }
        }
        string text = "commit " + message + " tree=" + Hex4(store.Hashes[tree]);
        foreach (int parent in parents)
        {
            text += " parent=" + Hex4(store.Hashes[parent]);
        }
        stored = store.Hashes.Count;
        int made = store.Put(text);
        if (made == stored)
        {
            store.Link(made, tree, "tree");
            foreach (int parent in parents)
            {
                store.Link(made, parent, "parent");
            }
        }
        return made;
    }

    /// <summary>Make every commit of the history, in order. Return the object number of each
    /// commit.</summary>
    public static List<int> Play(IReadOnlyList<Step> history, Store store, Tracer t)
    {
        List<int> made = [];
        List<string> names = history.Select(step => step.Name).ToList();
        foreach (Step step in history)
        {
            List<int> parents = step.Parents.Select(parent => made[names.IndexOf(parent)]).ToList();
            int before = store.Hashes.Count;
            int found = store.Found;
            t.Set("commit", step.Name);
            made.Add(Commit(store, step.Name, step.Files, parents));
            t.Set("objects stored", store.Hashes.Count);
            int wrote = store.Hashes.Count - before;
            if (store.Found > found)
            {
                t.Note($"{step.Name} wrote {wrote} new object{(wrote != 1 ? "s" : "")} and found "
                    + $"{store.Found - found} already stored");
            }
            else
            {
                t.Note($"{step.Name} wrote {wrote} new objects: nothing it needed was stored yet");
            }
            store.Settle();
        }
        return made;
    }

    /// <summary>Where each object goes in the picture: commits in a row at the top, the tree of each
    /// under its first commit, blobs along the bottom.</summary>
    private static JsonElement Drawing(IReadOnlyList<Step> history, Store plan, IReadOnlyList<int> commits)
    {
        int count = plan.Hashes.Count;
        var x = new double[count];
        var y = new double[count];
        var isCommit = new bool[count];
        var isTree = new bool[count];
        for (int i = 0; i < commits.Count; i++)
        {
            isCommit[commits[i]] = true;
            x[commits[i]] = (2.0 * i + 1) / (2.0 * commits.Count);
            y[commits[i]] = history[i].Branch == "main" ? 0.08 : 0.3;
        }
        int trees = 0;
        foreach ((int source, int target, string name) in plan.Links)
        {
            if (name == "tree" && !isTree[target])
            {
                isTree[target] = true;
                trees++;
                x[target] = x[source];
                y[target] = 0.62;
            }
        }
        int blobs = count - commits.Count - trees;
        int seen = 0;
        var nodes = new List<object>();
        for (int k = 0; k < count; k++)
        {
            if (!isCommit[k] && !isTree[k])
            {
                x[k] = (2.0 * seen + 1) / (2.0 * blobs);
                y[k] = 0.94;
                seen++;
            }
            nodes.Add(new { label = Hex4(plan.Hashes[k]), x = x[k], y = y[k] });
        }
        List<int[]> edges = plan.Links.Select(link => new[] { link.Source, link.Target }).ToList();
        return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
    }

    private static List<Step> Read(JsonElement input)
    {
        List<Step> history = [];
        foreach (JsonElement entry in input.GetProperty("commits").EnumerateArray())
        {
            List<string> parents = entry.GetProperty("parents").EnumerateArray().Select(p => p.GetString()!).ToList();
            List<(string Name, string Content)> files = entry.GetProperty("files").EnumerateArray()
                .Select(file => (file[0].GetString()!, file[1].GetString()!)).ToList();
            history.Add(new Step(entry.GetProperty("name").GetString()!, entry.GetProperty("branch").GetString()!,
                parents, files));
        }
        return history;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Not written yet");
        t.Legend("done", "Written by this commit");
        t.Legend("path", "Already stored: found by its hash, not written again");
        t.Legend("visited", "In the store");
        List<Step> history = Read(input);
        // A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
        var plan = new Store(null, Tracer.None());
        List<int> commits = Play(history, plan, Tracer.None());
        TracedGraph picture = t.Graph("objects", Drawing(history, plan, commits));
        for (int k = 0; k < picture.Size; k++)
        {
            picture.MarkNode(k, "rejected");
        }
        var store = new Store(picture, t);
        Play(history, store, t);
        int whole = history.Sum(step => 2 + step.Files.Count);
        t.Note($"{history.Count} snapshot{(history.Count != 1 ? "s" : "")} stored whole would be {whole} objects. "
            + $"Stored by content they are {store.Hashes.Count}");
    }
}
