// Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>
/// States joined by transitions, each labelled with a character.
/// A state stands for a set of substrings that end at the same places in the text. <c>len</c> is
/// the length of the longest of them, and the suffix <c>link</c> leads to the state of the longest
/// suffix that ends at more places. Reading a substring from state 0 along the transitions
/// always ends in a state; reading anything else falls off.
/// </summary>
public sealed class SuffixAutomaton
{
    private const int Len = 0; // the columns of the table of states
    private const int Link = 1;

    private readonly Tracer _t;
    private readonly char[] _alphabet;
    private readonly TracedGrid _table;
    private readonly List<TracedNode> _nodes = []; // node s is state s
    private int _last;

    public TracedNodes Graph { get; }

    public SuffixAutomaton(TracedText text, Tracer t)
    {
        _t = t;
        _alphabet = [.. text.ToString().Distinct().Order()];
        int rows = Math.Max(text.Length + 1, 2 * text.Length - 1); // the most states a text of n characters can need
        _table = t.Table("states", [.. Enumerable.Range(0, rows).Select(s => s.ToString())], ["len", "link"]);
        Graph = t.Nodes("automaton", "tree");
        _last = NewState(0); // state 0 stands for the empty string
        _table.Set(0, Link, -1);
    }

    private int NewState(int length)
    {
        TracedNode node = Graph.Create(_nodes.Count);
        _nodes.Add(node);
        _table.Set(node.Id, Len, length);
        return node.Id;
    }

    /// <summary>The suffix link of state p, shown by moving the pointer <paramref name="name"/> there (-1 from state 0).</summary>
    private int Follow(int p, string name)
    {
        p = _table.Get(p, Link);
        if (p >= 0)
        {
            Graph.Pointer(name, _nodes[p]);
        }
        return p;
    }

    /// <summary>Add one character to the end of the text read so far.</summary>
    public void Extend(char ch)
    {
        string letter = ch.ToString();
        int lastLen = _table.Get(_last, Len);
        int cur = NewState(lastLen + 1);
        Graph.Pointer("cur", _nodes[cur]);
        // Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
        int p = _last;
        Graph.Pointer("p", _nodes[p]);
        while (p >= 0 && _nodes[p].Child(letter) == null)
        {
            _nodes[p].SetChild(letter, _nodes[cur]);
            p = Follow(p, "p");
        }
        if (p < 0)
        {
            _table.Set(cur, Link, 0); // no shorter suffix occurred before: link to the empty string
        }
        else
        {
            int q = _nodes[p].Child(letter)!.Id;
            Graph.Pointer("q", _nodes[q]);
            int pLen = _table.Get(p, Len);
            int qLen = _table.Get(q, Len);
            if (pLen + 1 == qLen)
            {
                _table.Set(cur, Link, q); // q's longest string is exactly the suffix: link to it
            }
            else
            {
                // q also holds longer strings that do not end here: split off a clone for the shorter ones.
                int clone = NewState(pLen + 1);
                Graph.Pointer("clone", _nodes[clone]);
                int qLink = _table.Get(q, Link);
                _table.Set(clone, Link, qLink);
                foreach (char c in _alphabet)
                {
                    TracedNode? target = _nodes[q].Child(c.ToString());
                    if (target != null)
                    {
                        _nodes[clone].SetChild(c.ToString(), target);
                    }
                }
                while (p >= 0 && _nodes[p].Child(letter) == _nodes[q])
                {
                    _nodes[p].SetChild(letter, _nodes[clone]);
                    p = Follow(p, "p");
                }
                _table.Set(q, Link, clone);
                _table.Set(cur, Link, clone);
                Graph.Drop("clone");
            }
            Graph.Drop("q");
        }
        Graph.Drop("p");
        _last = cur;
        Graph.Pointer("last", _nodes[cur]);
    }

    /// <summary>The states of the text's suffixes: last, and everything along its suffix links.</summary>
    public void MarkSuffixes()
    {
        int p = _last;
        while (p > 0)
        {
            _nodes[p].Mark("done");
            p = _table.Get(p, Link);
        }
    }

    /// <summary>Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one.</summary>
    public int CountDistinct()
    {
        int total = 0;
        for (int s = 1; s < _nodes.Count; s++)
        {
            int longest = _table.Get(s, Len);
            int link = _table.Get(s, Link);
            int shortest = _table.Get(link, Len) + 1;
            total += longest - shortest + 1;
            _t.Set("distinct substrings", total);
        }
        return total;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        var automaton = new SuffixAutomaton(text, t);
        for (int i = 0; i < text.Length; i++)
        {
            text.Pointer("i", i);
            automaton.Extend(text.Get(i));
            text.Range("read", 0, i);
        }
        text.Pointer("i", -1);
        automaton.Graph.Drop("cur");
        t.Note("Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in");
        automaton.MarkSuffixes();
        automaton.CountDistinct();
    }
}
