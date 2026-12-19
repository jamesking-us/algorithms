// Dependency resolution: choose one version of every package that is needed so that each range
// written by a chosen version is met. Backtracking does it: take the next package something needs, try its
// versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
// write down which earlier choices caused it. Those choices can never appear together in a solution, so
// the search jumps straight back to one of them and never walks into the same dead end again.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class DependencyResolution
{
    /// <summary>What can be installed: packages, their versions (newest first), and for each version the
    /// packages it needs, each with the lowest and highest version it accepts.</summary>
    public sealed class Registry
    {
        public List<string> Names { get; }
        public List<List<int>> Versions { get; } = [];
        // Needs[p][i]: what version number i of package p needs
        public List<List<List<(int Package, int Lowest, int Highest)>>> Needs { get; } = [];

        public Registry(JsonElement packages)
        {
            Names = packages.EnumerateArray().Select(package => package.GetProperty("name").GetString()!).ToList();
            foreach (JsonElement package in packages.EnumerateArray())
            {
                List<int> versions = [];
                List<List<(int Package, int Lowest, int Highest)>> needs = [];
                foreach (JsonElement release in package.GetProperty("versions").EnumerateArray())
                {
                    List<(int Package, int Lowest, int Highest)> wants = release.GetProperty("needs").EnumerateArray()
                        .Select(need => (Names.IndexOf(need[0].GetString()!), need[1].GetInt32(), need[2].GetInt32()))
                        .ToList();
                    int version = release.GetProperty("version").GetInt32();
                    int at = 0; // keep the versions in falling order: an insertion sort
                    while (at < versions.Count && versions[at] > version)
                    {
                        at++;
                    }
                    versions.Insert(at, version);
                    needs.Insert(at, wants);
                }
                Versions.Add(versions);
                Needs.Add(needs);
            }
        }

        public int Newest() => Versions.Max(versions => versions[0]);
    }

    public sealed class Resolver(Registry registry, bool learn, TracedGrid table, TracedGrid? learned, Tracer t)
    {
        // For each package the place of its chosen version, or -1.
        private readonly int[] _chosen = Enumerable.Repeat(-1, registry.Names.Count).ToArray();

        // Learned: choices that cannot all be made together.
        private readonly List<List<(int Package, int Place)>> _conflicts = [];
        private readonly List<int> _used = []; // how often each learned conflict has ruled a version out

        /// <summary>The packages in the order they were chosen.</summary>
        public List<int> Order { get; } = [];
        public int Attempts { get; private set; }

        /// <summary>The column of the table that shows version number i of a package.</summary>
        private int Column(int package, int i) => registry.Newest() - registry.Versions[package][i];

        public int Version(int package) => registry.Versions[package][_chosen[package]];

        /// <summary>The first package that a chosen version needs and that has no version chosen yet,
        /// and the package that needs it; (-1, -1) when every need is met. The first package of all is the
        /// root.</summary>
        private (int Package, int WantedBy) NextNeeded()
        {
            if (Order.Count == 0)
            {
                return (0, -1);
            }
            foreach (int q in Order)
            {
                foreach ((int package, _, _) in registry.Needs[q][_chosen[q]])
                {
                    if (_chosen[package] < 0)
                    {
                        return (package, q);
                    }
                }
            }
            return (-1, -1);
        }

        /// <summary>A chosen package whose range version i of package p breaks, or that breaks a range
        /// of that version; -1 if it fits with every choice made so far.</summary>
        private int Clash(int p, int i)
        {
            int v = registry.Versions[p][i];
            foreach (int q in Order)
            {
                foreach ((int package, int lowest, int highest) in registry.Needs[q][_chosen[q]])
                {
                    if (package == p && (v < lowest || v > highest))
                    {
                        return q;
                    }
                }
                foreach ((int package, int lowest, int highest) in registry.Needs[p][i])
                {
                    if (package == q && (Version(q) < lowest || Version(q) > highest))
                    {
                        return q;
                    }
                }
            }
            return -1;
        }

        /// <summary>A learned conflict that choosing version i of package p would complete, or
        /// -1.</summary>
        private int RuledOut(int p, int i)
        {
            for (int k = 0; k < _conflicts.Count; k++)
            {
                if (_conflicts[k].All(choice => choice.Package == p ? choice.Place == i : _chosen[choice.Package] == choice.Place))
                {
                    return k;
                }
            }
            return -1;
        }

        /// <summary>Record that the choices blamed leave package p without a version.</summary>
        private void LearnConflict(bool[] blame, int p)
        {
            List<(int Package, int Place)> conflict = Order.Where(q => blame[q]).Select(q => (q, _chosen[q])).ToList();
            _conflicts.Add(conflict);
            _used.Add(0);
            string text = string.Join(" + ", conflict.Select(choice => registry.Names[choice.Package] + " " + Version(choice.Package)));
            if (learned is not null)
            {
                int row = learned.AddRow((text != "" ? text : "whatever is chosen") + ": no " + registry.Names[p]);
                learned.Set(row, 0, 0);
            }
        }

        /// <summary>Choose versions until nothing more is needed. Return null on success. On failure
        /// return the packages whose present choices are to blame: with those choices there is no
        /// solution.</summary>
        public bool[]? Solve()
        {
            (int p, int wantedBy) = NextNeeded();
            if (p < 0)
            {
                return null;
            }
            var blame = new bool[registry.Names.Count];
            if (wantedBy >= 0)
            {
                blame[wantedBy] = true;
            }
            for (int i = 0; i < registry.Versions[p].Count; i++)
            {
                int q = Clash(p, i);
                if (q >= 0)
                {
                    blame[q] = true;
                    table.Mark(p, Column(p, i), "target");
                    continue;
                }
                int known = learn ? RuledOut(p, i) : -1;
                if (known >= 0)
                {
                    foreach ((int package, _) in _conflicts[known])
                    {
                        if (package != p)
                        {
                            blame[package] = true;
                        }
                    }
                    table.Mark(p, Column(p, i), "visited");
                    _used[known]++;
                    learned?.Set(known, 0, _used[known]);
                    continue;
                }
                _chosen[p] = i;
                Order.Add(p);
                Attempts++;
                t.Set("versions tried", Attempts);
                table.Mark(p, Column(p, i), "done");
                bool[]? below = Solve();
                if (below is null)
                {
                    return null;
                }
                Order.RemoveAt(Order.Count - 1);
                _chosen[p] = -1;
                table.Mark(p, Column(p, i), "frontier");
                if (learn && !below[p])
                {
                    Forget(p);
                    return below; // the dead end did not depend on p at all: no other version of p can help
                }
                for (int other = 0; other < blame.Length; other++)
                {
                    if (below[other] && other != p)
                    {
                        blame[other] = true;
                    }
                }
            }
            Forget(p);
            if (learn)
            {
                LearnConflict(blame, p);
            }
            return blame;
        }

        /// <summary>Going back past package p: what was found out about its versions held only for the
        /// choices made before it.</summary>
        private void Forget(int p)
        {
            for (int i = 0; i < registry.Versions[p].Count; i++)
            {
                table.Mark(p, Column(p, i), "idle");
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Chosen");
        t.Legend("target", "Clashes with a choice already made");
        t.Legend("frontier", "Tried: led to a dead end");
        t.Legend("visited", "Skipped: a learned conflict rules it out");
        var registry = new Registry(input.GetProperty("packages"));
        bool learn = input.GetProperty("learn").GetBoolean();
        int newest = registry.Newest();
        TracedGrid table = t.Table("versions", registry.Names, Enumerable.Range(0, newest).Select(c => "v" + (newest - c)).ToList());
        for (int p = 0; p < registry.Names.Count; p++)
        {
            foreach (int v in registry.Versions[p])
            {
                table.Set(p, newest - v, v);
            }
        }
        TracedGrid? learned = learn ? t.Table("learned conflicts", [], ["times used"]) : null;
        var resolver = new Resolver(registry, learn, table, learned, t);
        t.Set("versions tried", 0);
        bool[]? failed = resolver.Solve();
        if (failed is null)
        {
            string picked = string.Join(", ", resolver.Order.Select(p => registry.Names[p] + " " + resolver.Version(p)));
            t.Note($"Solved after trying {resolver.Attempts} versions: {picked}");
        }
        else if (learn)
        {
            t.Note($"There is no solution, found after trying {resolver.Attempts} versions. The learned conflicts, read "
                + "from the top, are the explanation: each follows from the ranges and the lines above it");
        }
        else
        {
            t.Note($"There is no solution, found after trying {resolver.Attempts} versions");
        }
    }
}
