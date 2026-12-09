// A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Stores words: non-empty strings of lowercase letters.
/// Each node holds one letter (its value is the letter's character code). Along the
/// <c>&lt;</c> and <c>&gt;</c> links the letters of one position form a binary search tree; following
/// <c>=</c> moves on to the next position. A word is stored if its walk ends at a marked node.
/// </summary>
public sealed class TernarySearchTree(Tracer t)
{
    private const string Less = "<";  // to letters that come before this one, in the same position of a word
    private const string Match = "="; // to the next letter of the words that have this letter here
    private const string More = ">";  // to letters that come after this one, in the same position

    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<bool> _endsWord = []; // does a word end at this node? By node id.
    private readonly List<TracedNode> _marked = []; // word ends the last prefix search marked as found
    private TracedNode? _root;

    /// <summary>Add a word, creating the nodes its walk is missing. Returns false if it was already there.</summary>
    public bool Insert(string word)
    {
        ClearMarks();
        _t.Note($"Insert \"{word}\"");
        if (_root is null)
        {
            _root = Create(word[0]);
            _nodes.Pointer("root", _root);
        }
        TracedNode cur = _root;
        int i = 0;
        _t.Set("letter", word[i].ToString());
        while (true)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            int letter = word[i];
            string side;
            if (letter < here)
            {
                side = Less;
            }
            else if (letter > here)
            {
                side = More;
            }
            else if (i == word.Length - 1)
            {
                break; // the last letter matches: the word ends at this node
            }
            else
            {
                side = Match;
                i++;
                _t.Set("letter", word[i].ToString());
            }
            TracedNode? child = cur.Child(side);
            if (child is null)
            {
                child = Create(word[i]);
                cur.SetChild(side, child);
            }
            cur = child;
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
        ClearMarks();
        _t.Note($"Search for \"{word}\"");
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
        if (_root is not null)
        {
            _nodes.Drop("cur");
        }
        return found;
    }

    /// <summary>Every stored word that starts with <c>prefix</c>, in alphabetical order.</summary>
    public List<string> WithPrefix(string prefix)
    {
        ClearMarks();
        _t.Note($"Find the words that start with \"{prefix}\"");
        var found = new List<string>();
        TracedNode? end = Walk(prefix);
        if (end is not null)
        {
            _t.Note($"Every word that starts with \"{prefix}\" ends at this node or below its \"=\" link");
            if (_endsWord[end.Id])
            {
                AddFound(end, prefix, found);
            }
            Collect(end.Child(Match), prefix, found);
        }
        _t.Set("found", found.Count > 0 ? string.Join(", ", found) : "none");
        if (_root is not null)
        {
            _nodes.Drop("cur");
        }
        return found;
    }

    /// <summary>Follow the letters of <c>text</c> down from the root. Returns the node of its last letter, or null.</summary>
    private TracedNode? Walk(string text)
    {
        TracedNode? cur = _root;
        int i = 0;
        _t.Set("letter", text[i].ToString());
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            int letter = text[i];
            string side;
            if (letter < here)
            {
                side = Less;
            }
            else if (letter > here)
            {
                side = More;
            }
            else if (i == text.Length - 1)
            {
                return cur;
            }
            else
            {
                side = Match;
                i++;
                _t.Set("letter", text[i].ToString());
            }
            TracedNode? child = cur.Child(side);
            if (child is null)
            {
                _t.Note($"No \"{side}\" link here: nothing stored starts with \"{text[..(i + 1)]}\"");
            }
            cur = child;
        }
        return null;
    }

    /// <summary>Add every word in this subtree to <c>found</c>, in alphabetical order: &lt; side, this node, = side, &gt; side.</summary>
    private void Collect(TracedNode? node, string prefix, List<string> found)
    {
        if (node is null)
        {
            return;
        }
        Collect(node.Child(Less), prefix, found);
        _nodes.Pointer("cur", node);
        string word = prefix + (char)node.Peek();
        if (_endsWord[node.Id])
        {
            AddFound(node, word, found);
        }
        Collect(node.Child(Match), word, found);
        Collect(node.Child(More), prefix, found);
    }

    private void AddFound(TracedNode node, string word, List<string> found)
    {
        found.Add(word);
        node.Mark("path");
        _marked.Add(node);
    }

    private TracedNode Create(char letter)
    {
        _endsWord.Add(false);
        return _nodes.Create(letter, letter.ToString());
    }

    /// <summary>Found words go back to being plain word ends.</summary>
    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("done");
        }
        _marked.Clear();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new TernarySearchTree(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            string word = operation[1].GetString()!;
            switch (name)
            {
                case "insert":
                    tree.Insert(word);
                    break;
                case "contains":
                    tree.Contains(word);
                    break;
                case "with_prefix":
                    tree.WithPrefix(word);
                    break;
            }
        }
    }
}
