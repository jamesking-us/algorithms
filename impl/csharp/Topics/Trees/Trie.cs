// A trie: a tree of letters in which the path from the root to a node spells a prefix.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>Stores words: non-empty strings of lowercase letters.</summary>
public sealed class Trie
{
    private const string Alphabet = "abcdefghijklmnopqrstuvwxyz";

    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<bool> _endsWord = [];  // does a word end at this node? By node id.
    private readonly TracedNode _root;

    public Trie(Tracer t)
    {
        _t = t;
        _nodes = t.Nodes("trie", "tree");
        _root = _nodes.Create(0, "·");
        _endsWord.Add(false);
    }

    /// <summary>Add a word. Returns false if it was already there.</summary>
    public bool Insert(string word)
    {
        _t.Note($"Insert \"{word}\"");
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        foreach (char ch in word)
        {
            string letter = ch.ToString();
            TracedNode? child = cur.Child(letter);
            if (child is null)
            {
                child = _nodes.Create(0, letter);
                _endsWord.Add(false);
                cur.SetChild(letter, child);
            }
            cur = child;
            _nodes.Pointer("cur", cur);
        }
        bool added = !_endsWord[cur.Id];
        if (added)
        {
            _endsWord[cur.Id] = true;
            cur.Mark("done");
        }
        else
        {
            _t.Note($"\"{word}\" is already stored: nothing changes");
        }
        _nodes.Drop("cur");
        return added;
    }

    /// <summary>Is exactly this word stored?</summary>
    public bool Contains(string word)
    {
        _t.Note($"Search for the word \"{word}\"");
        TracedNode? end = Walk(word);
        bool found = end is not null && _endsWord[end.Id];
        if (found)
        {
            _t.Note($"A word ends here: \"{word}\" is stored");
        }
        else if (end is not null)
        {
            _t.Note($"No word ends here: \"{word}\" is only the start of longer words");
        }
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>Does any stored word begin with this prefix?</summary>
    public bool StartsWith(string prefix)
    {
        _t.Note($"Search for the prefix \"{prefix}\"");
        TracedNode? end = Walk(prefix);
        if (end is not null)
        {
            _t.Note($"Every letter was matched: at least one word starts with \"{prefix}\"");
        }
        _nodes.Drop("cur");
        return end is not null;
    }

    /// <summary>Follow the letters of the text down from the root. Returns the node reached, or null.</summary>
    private TracedNode? Walk(string text)
    {
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        foreach (char ch in text)
        {
            string letter = ch.ToString();
            TracedNode? child = cur.Child(letter);
            if (child is null)
            {
                _t.Note($"No \"{letter}\" below this node: nothing stored starts with \"{text}\"");
                return null;
            }
            cur = child;
            _nodes.Pointer("cur", cur);
        }
        return cur;
    }

    /// <summary>Every stored word in alphabetical order, untraced.</summary>
    public List<string> Words()
    {
        var found = new List<string>();
        Collect(_root, "", found);
        return found;
    }

    private void Collect(TracedNode node, string prefix, List<string> found)
    {
        if (_endsWord[node.Id])
        {
            found.Add(prefix);
        }
        foreach (char ch in Alphabet)
        {
            string letter = ch.ToString();
            TracedNode? child = node.Child(letter);
            if (child is not null)
            {
                Collect(child, prefix + letter, found);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var trie = new Trie(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            string word = operation[1].GetString()!;
            switch (name)
            {
                case "insert":
                    trie.Insert(word);
                    break;
                case "contains":
                    trie.Contains(word);
                    break;
                case "starts_with":
                    trie.StartsWith(word);
                    break;
            }
        }
    }
}
