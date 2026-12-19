// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class LogTemplateMining
{
    private const string Wildcard = "<*>";
    private const int LineRow = 0, TemplateRow = 1; // the rows of the comparison table

    private static bool HasDigit(string token) => token.Any(ch => ch >= '0' && ch <= '9');

    private static List<string> Split(string line) => line.Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();

    /// <summary>How many positions agree, and how many of the template's tokens are wildcards.</summary>
    private static (int Same, int Wildcards) Similarity(List<string> template, List<string> tokens)
    {
        int same = 0, wildcards = 0;
        for (int k = 0; k < Math.Min(template.Count, tokens.Count); k++)
        {
            if (template[k] == Wildcard) wildcards++;
            else if (template[k] == tokens[k]) same++;
        }
        return (same, wildcards);
    }

    private sealed class Miner
    {
        private readonly int _depth; // how many leading tokens route a line
        private readonly int _threshold; // in percent
        private readonly Tracer _t;
        private readonly TracedGraph _tree;
        private readonly int _root;
        private readonly Dictionary<int, Dictionary<string, int>> _children = []; // tree node -> key -> child
        private readonly Dictionary<int, List<int>> _groups = []; // leaf node -> the templates in it
        public readonly List<List<string>> Templates = [];
        public readonly List<int> Counts = [];
        private readonly List<int> _templateNode = []; // the tree node drawn for each template
        private readonly TracedGrid _compare;
        private readonly string[][] _shown;
        private readonly string[][] _marks;
        private readonly List<int> _lit = []; // the tree nodes marked for the current line
        private bool _splitNoted;
        private string? _shownTemplate; // the template the variables show

        public Miner(int depth, int threshold, int width, Tracer t)
        {
            _depth = depth;
            _threshold = threshold;
            _t = t;
            _tree = t.EmptyGraph("parse tree", true, "layers-down");
            _root = _tree.AddNode("root");
            _children[_root] = [];
            _compare = t.Table("compare", ["line", "template"], Enumerable.Range(1, width).Select(k => k.ToString()).ToList());
            _shown = [Enumerable.Repeat("", width).ToArray(), Enumerable.Repeat("", width).ToArray()];
            _marks = [Enumerable.Repeat("idle", width).ToArray(), Enumerable.Repeat("idle", width).ToArray()];
        }

        /// <summary>Put tokens in one row of the comparison table, changing only cells that differ.</summary>
        private void ShowRow(int row, List<string> tokens)
        {
            for (int k = 0; k < _shown[row].Length; k++)
            {
                string text = k < tokens.Count ? tokens[k] : "";
                if (text != _shown[row][k])
                {
                    if (text == "") _compare.Clear(row, k);
                    else _compare.SetText(row, k, text);
                    _shown[row][k] = text;
                }
                if (text == "") MarkCell(row, k, "idle");
            }
        }

        /// <summary>Show template <paramref name="number"/> (-1 for none) in the variables, if it changes.</summary>
        private void ShowTemplate(int number)
        {
            string? text = number < 0 ? null : $"T{number + 1}: {string.Join(" ", Templates[number])}";
            if (text == _shownTemplate) return;
            _t.Set("template", text);
            _shownTemplate = text;
        }

        private void MarkCell(int row, int k, string state)
        {
            if (_marks[row][k] == state) return;
            _compare.Mark(row, k, state);
            _marks[row][k] = state;
        }

        private void Light(int node)
        {
            _tree.MarkNode(node, "active");
            _lit.Add(node);
        }

        /// <summary>The child of a tree node under the key, made if it is new.</summary>
        private int Child(int node, string key)
        {
            if (!_children[node].TryGetValue(key, out int made))
            {
                made = _tree.AddNode(key);
                _tree.AddEdge(node, made);
                _children[node][key] = made;
                _children[made] = [];
            }
            return made;
        }

        /// <summary>Walk from the root to the leaf for these tokens, making nodes as needed.</summary>
        private int Route(List<string> tokens)
        {
            string key = $"len {tokens.Count}";
            if (!_children[_root].ContainsKey(key) && Templates.Count > 0)
            {
                _t.Note($"The first line with {tokens.Count} tokens: it can only join a template of the same length");
            }
            int node = Child(_root, key);
            Light(node);
            foreach (string token in tokens.Take(_depth))
            {
                node = Child(node, HasDigit(token) ? Wildcard : token);
                Light(node);
            }
            if (!_groups.ContainsKey(node)) _groups[node] = [];
            return node;
        }

        /// <summary>Parse one line and return the number of the template it joins.</summary>
        public int Add(string line)
        {
            foreach (int node in _lit) _tree.MarkNode(node, "idle");
            _lit.Clear();
            List<string> tokens = Split(line);
            int n = tokens.Count;
            ShowRow(LineRow, tokens);
            for (int k = 0; k < n; k++) MarkCell(LineRow, k, k < _depth ? "active" : "idle");
            int leaf = Route(tokens);
            if (_groups[leaf].Count == 0)
            {
                ShowRow(TemplateRow, []);
                ShowTemplate(-1);
                _t.Set("similarity", "no template in this leaf yet");
            }
            int best = -1, bestSame = -1, bestWildcards = -1;
            foreach (int number in _groups[leaf])
            {
                List<string> template = Templates[number];
                ShowRow(TemplateRow, template);
                ShowTemplate(number);
                for (int k = 0; k < template.Count; k++)
                {
                    if (template[k] == Wildcard) MarkCell(TemplateRow, k, "frontier");
                    else MarkCell(TemplateRow, k, template[k] == tokens[k] ? "done" : "rejected");
                }
                (int same, int wildcards) = Similarity(template, tokens);
                _t.Set("similarity", $"T{number + 1}: {same}/{n} = {same * 100 / n}%");
                if (same > bestSame || (same == bestSame && wildcards > bestWildcards))
                {
                    (best, bestSame, bestWildcards) = (number, same, wildcards);
                }
            }
            if (best >= 0 && bestSame * 100 >= _threshold * n)
            {
                Counts[best]++;
                List<string> template = Templates[best];
                bool changed = false;
                for (int k = 0; k < template.Count; k++)
                {
                    if (template[k] != Wildcard && template[k] != tokens[k])
                    {
                        template[k] = Wildcard;
                        changed = true;
                    }
                }
                if (changed)
                {
                    ShowRow(TemplateRow, template);
                    for (int k = 0; k < template.Count; k++)
                    {
                        if (template[k] == Wildcard) MarkCell(TemplateRow, k, "frontier");
                    }
                    _t.Note($"T{best + 1} absorbs the line: the positions that differ become {Wildcard}");
                }
            }
            else
            {
                if (best >= 0 && !_splitNoted)
                {
                    _splitNoted = true;
                    _t.Note($"No template in this leaf reaches {_threshold}%: the line starts a new one");
                }
                best = Templates.Count;
                Templates.Add([.. tokens]);
                Counts.Add(1);
                _groups[leaf].Add(best);
                int node = _tree.AddNode($"T{best + 1}");
                _tree.AddEdge(leaf, node);
                _templateNode.Add(node);
            }
            ShowTemplate(best);
            _tree.SetValue(_templateNode[best], Counts[best]);
            Light(_templateNode[best]);
            return best;
        }
    }

    /// <summary>Parse every line; return the template each line joined.</summary>
    private static List<int> Mine(List<string> lines, int depth, int threshold, Tracer t)
    {
        int width = lines.Max(line => Split(line).Count);
        var miner = new Miner(depth, threshold, width, t);
        t.Set("threshold", $"{threshold}%");
        var joined = new List<int>();
        for (int k = 0; k < lines.Count; k++)
        {
            t.Set("line", $"{k + 1} of {lines.Count}: {string.Join(" ", Split(lines[k]))}");
            joined.Add(miner.Add(lines[k]));
        }
        TracedSymbolList listing = t.SymbolList("templates");
        for (int k = 0; k < miner.Templates.Count; k++)
        {
            listing.Append($"T{k + 1} ({miner.Counts[k]}): {string.Join(" ", miner.Templates[k])}");
        }
        t.Note($"{lines.Count} lines, {miner.Templates.Count} templates at a threshold of {threshold}%");
        return joined;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Route");
        t.Legend("done", "Agrees");
        t.Legend("rejected", "Differs");
        t.Legend("frontier", "Wildcard");
        List<string> lines = input.GetProperty("lines").EnumerateArray().Select(l => l.GetString()!).ToList();
        Mine(lines, input.GetProperty("depth").GetInt32(), input.GetProperty("threshold").GetInt32(), t);
    }
}
