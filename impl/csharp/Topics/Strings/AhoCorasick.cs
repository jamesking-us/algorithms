// Aho-Corasick: find every occurrence of several patterns in one pass over a text.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>
/// A trie of the patterns with a failure link at every node.
/// The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
/// string spelled on the way down to it, and its failure link leads to the node for the
/// longest proper suffix of that string that is also in the trie.
/// </summary>
public sealed class AhoCorasick
{
    private const string Alphabet = "abcdefghijklmnopqrstuvwxyz";

    private readonly Tracer _t;
    private readonly IReadOnlyList<string> _patterns;
    private readonly TracedNodes _nodes;
    private readonly TracedNode _root;
    // Four facts about every node, by node id.
    private readonly List<string> _spelled = [];  // the letters from the root to the node
    private readonly List<int> _ends = [];  // the pattern that ends at the node, or -1
    private readonly List<TracedNode?> _fail = [];  // where to carry on when no child fits
    private readonly List<TracedNode?> _output = [];  // the nearest node along the failure links where a pattern ends

    public AhoCorasick(IReadOnlyList<string> patterns, Tracer t)
    {
        _t = t;
        _patterns = patterns;
        _nodes = t.Nodes("trie", "tree");
        _root = Create("·", "");
        for (int index = 0; index < patterns.Count; index++)
        {
            Insert(index, patterns[index]);
        }
        Link();
    }

    private TracedNode Create(string label, string spelled)
    {
        TracedNode node = _nodes.Create(0, label);
        _spelled.Add(spelled);
        _ends.Add(-1);
        _fail.Add(null);
        _output.Add(null);
        return node;
    }

    /// <summary>Add one pattern to the trie, as in any trie.</summary>
    private void Insert(int index, string pattern)
    {
        _t.Note($"Insert \"{pattern}\"");
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        foreach (char ch in pattern)
        {
            string letter = ch.ToString();
            TracedNode? child = cur.Child(letter);
            if (child is null)
            {
                child = Create(letter, _spelled[cur.Id] + letter);
                cur.SetChild(letter, child);
            }
            cur = child;
            _nodes.Pointer("cur", cur);
        }
        _ends[cur.Id] = index;
        cur.Mark("done");
    }

    /// <summary>Give every node its failure link, level by level, so that shorter strings come first.</summary>
    private void Link()
    {
        _t.Note("Failure links, level by level. A node with no note falls back to the root");
        var queue = new List<TracedNode> { _root };
        for (int head = 0; head < queue.Count; head++)
        {
            TracedNode node = queue[head];
            foreach (char ch in Alphabet)
            {
                string letter = ch.ToString();
                TracedNode? child = node.Child(letter);
                if (child is null) continue;
                _nodes.Pointer("cur", child);
                TracedNode target;
                if (node == _root)
                {
                    target = _root;  // one letter has no proper suffix but the empty string
                    _nodes.Pointer("fall", target);
                }
                else
                {
                    // The child's string is the parent's plus a letter, so its suffixes are the
                    // parent's suffixes plus that letter: start from the parent's failure link.
                    _nodes.Pointer("fall", _fail[node.Id]);
                    target = Step(_fail[node.Id]!, letter, "fall");
                }
                _fail[child.Id] = target;
                if (target != _root)
                {
                    child.Note("→" + _spelled[target.Id]);
                }
                _output[child.Id] = _ends[target.Id] >= 0 ? target : _output[target.Id];
                queue.Add(child);
            }
        }
        _nodes.Drop("fall");
        _nodes.Drop("cur");
    }

    /// <summary>
    /// The node for the longest suffix of node's string plus the letter that is in the trie.
    /// Follows the child for the letter if there is one; otherwise falls back along failure
    /// links until there is one, or until the root. The pointer named by the tag shows the walk.
    /// </summary>
    private TracedNode Step(TracedNode node, string letter, string tag)
    {
        while (node != _root && node.Child(letter) is null)
        {
            node = _fail[node.Id]!;
            _nodes.Pointer(tag, node);
        }
        TracedNode? child = node.Child(letter);
        if (child is not null)
        {
            node = child;
            _nodes.Pointer(tag, node);
        }
        return node;
    }

    /// <summary>Every occurrence in the text, as (start position, index of the pattern), in the order found.</summary>
    public List<(int Start, int Pattern)> FindAll(TracedText text)
    {
        var found = new List<(int Start, int Pattern)>();
        var shown = new List<string>();
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        for (int i = 0; i < text.Length; i++)
        {
            text.Pointer("i", i);
            string letter = text.Get(i).ToString();
            cur = Step(cur, letter, "cur");
            // Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
            TracedNode? hit = _ends[cur.Id] >= 0 ? cur : _output[cur.Id];
            while (hit is not null)
            {
                string pattern = _patterns[_ends[hit.Id]];
                int start = i - pattern.Length + 1;
                found.Add((start, _ends[hit.Id]));
                shown.Add($"{pattern} at {start}");
                _nodes.Pointer("hit", hit);
                text.Range("match", start, i);
                _t.Set("matches", string.Join(", ", shown));
                hit = _output[hit.Id];
            }
            if (_ends[cur.Id] >= 0 || _output[cur.Id] is not null)
            {
                _nodes.Drop("hit");
            }
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        var patterns = input.GetProperty("patterns").EnumerateArray().Select(pattern => pattern.GetString()!).ToList();
        var automaton = new AhoCorasick(patterns, t);
        var found = automaton.FindAll(text);
        if (found.Count == 0) t.Note("None of the patterns occurs in the text");
    }
}
