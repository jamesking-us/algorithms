// A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Stores words: non-empty strings of lowercase letters.
///
/// Every link carries one or more letters, and the links out of one node all begin with
/// different letters. Apart from the root, a node exists only where a word ends or where
/// two or more words part: no node is there just to pass one letter on.
/// </summary>
public sealed class RadixTree
{
    private const string Alphabet = "abcdefghijklmnopqrstuvwxyz";

    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<bool> _endsWord = [];  // does a word end at this node? By node id.
    private readonly List<string[]> _labels = [];  // by node id: the label of the link that starts with each letter, or ""
    private readonly List<TracedNode> _marked = [];  // word ends still marked by the last prefix query
    private string _inside = "";  // set by Walk: the label of the link that the text ended inside, or ""
    private string _beyond = "";  // set by Walk: the letters of that link that lie beyond the end of the text
    private readonly TracedNode _root;

    public RadixTree(Tracer t)
    {
        _t = t;
        _nodes = t.Nodes("tree", "tree");
        _root = Create();
    }

    /// <summary>How many leading letters two strings share.</summary>
    private static int CommonPrefix(string a, string b)
    {
        int count = 0;
        while (count < a.Length && count < b.Length && a[count] == b[count])
        {
            count++;
        }
        return count;
    }

    /// <summary>Add a word. Returns false if it was already there.</summary>
    public bool Insert(string word)
    {
        ClearMarks();
        _t.Note($"Insert \"{word}\"");
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        int done = 0;
        while (done < word.Length)
        {
            Progress(word, done);
            string rest = word[done..];
            string label = LabelFor(cur, rest[0]);
            if (label == "")
            {
                // Nothing below starts with the next letter: the whole rest becomes one new link.
                TracedNode leaf = Create();
                Link(cur, rest, leaf);
                cur = leaf;
                done = word.Length;
            }
            else
            {
                int shared = CommonPrefix(label, rest);
                TracedNode child = cur.Child(label)!;
                if (shared < label.Length)
                {
                    child = Split(cur, label, shared, rest);
                }
                cur = child;
                done += shared;
            }
            _nodes.Pointer("cur", cur);
        }
        Progress(word, done);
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

    /// <summary>Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node.</summary>
    private TracedNode Split(TracedNode above, string label, int shared, string rest)
    {
        string head = label[..shared];
        string tail = label[shared..];
        if (shared == rest.Length)
        {
            _t.Note($"\"{rest}\" ends inside the link \"{label}\": split it into \"{head}\" and \"{tail}\" " +
                    "to make a node where the word ends");
        }
        else
        {
            _t.Note($"The link \"{label}\" and \"{rest}\" part after \"{head}\": split it into \"{head}\" and \"{tail}\"");
        }
        TracedNode below = above.Child(label)!;
        TracedNode middle = Create();
        Link(middle, tail, below);
        above.SetChild(label, null);
        Link(above, head, middle);
        return middle;
    }

    /// <summary>Is exactly this word stored?</summary>
    public bool Contains(string word)
    {
        ClearMarks();
        _t.Note($"Search for the word \"{word}\"");
        TracedNode? end = Walk(word);
        bool found = false;
        if (end is not null)
        {
            if (_inside != "")
            {
                _t.Note($"\"{word}\" ends inside the link \"{_inside}\", where there is no node: it is not stored");
            }
            else if (_endsWord[end.Id])
            {
                found = true;
                _t.Note($"A word ends here: \"{word}\" is stored");
            }
            else
            {
                _t.Note($"No word ends here: \"{word}\" is only the start of longer words");
            }
        }
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>Every stored word that begins with this prefix, in alphabetical order.</summary>
    public List<string> StartsWith(string prefix)
    {
        ClearMarks();
        _t.Note($"Find the words that start with \"{prefix}\"");
        _t.Set("found", "nothing");
        var found = new List<string>();
        TracedNode? top = Walk(prefix);
        if (top is not null)
        {
            if (_inside != "")
            {
                _nodes.Pointer("cur", top);
                _t.Note($"\"{prefix}\" ended inside the link \"{_inside}\" above this node: every word at or below it " +
                        $"starts with \"{prefix}\"");
            }
            else
            {
                _t.Note($"Every word at or below this node starts with \"{prefix}\"");
            }
            Collect(top, prefix + _beyond, found);
        }
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>
    /// Follow the text down from the root.
    ///
    /// Returns the node where it ends. If it ends inside a link, returns the node below that
    /// link, and leaves the link's label in `_inside` and its unused letters in `_beyond`.
    /// Returns null if the tree parts from the text.
    /// </summary>
    private TracedNode? Walk(string text)
    {
        _inside = "";
        _beyond = "";
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        int done = 0;
        while (done < text.Length)
        {
            Progress(text, done);
            string rest = text[done..];
            string label = LabelFor(cur, rest[0]);
            if (label == "")
            {
                _t.Note($"No link below this node starts with \"{rest[0]}\": nothing stored starts with \"{text}\"");
                return null;
            }
            int shared = CommonPrefix(label, rest);
            if (shared < label.Length && shared < rest.Length)
            {
                _t.Note($"The link \"{label}\" and \"{rest}\" part after \"{label[..shared]}\": " +
                        $"nothing stored starts with \"{text}\"");
                return null;
            }
            cur = cur.Child(label)!;
            if (shared < label.Length)
            {
                _inside = label;
                _beyond = label[shared..];
                done = text.Length;
            }
            else
            {
                done += shared;
                _nodes.Pointer("cur", cur);
            }
        }
        Progress(text, done);
        return cur;
    }

    /// <summary>Visit the subtree under the node, whose path spells `text`, and add its words to `found` in order.</summary>
    private void Collect(TracedNode node, string text, List<string> found)
    {
        if (_endsWord[node.Id])
        {
            found.Add(text);
            node.Mark("path");
            _marked.Add(node);
            _t.Set("found", string.Join(", ", found));
        }
        foreach (char letter in Alphabet)
        {
            string label = LabelFor(node, letter);
            if (label != "")
            {
                TracedNode below = node.Child(label)!;
                _nodes.Pointer("cur", below);
                Collect(below, text + label, found);
            }
        }
    }

    /// <summary>A new node with no links.</summary>
    private TracedNode Create()
    {
        _endsWord.Add(false);
        var labels = new string[Alphabet.Length];
        Array.Fill(labels, "");
        _labels.Add(labels);
        return _nodes.Create(0, "·");
    }

    /// <summary>The label of the link below the node that starts with the letter, or "" if there is none.</summary>
    private string LabelFor(TracedNode node, char letter) => _labels[node.Id][letter - 'a'];

    /// <summary>Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter.</summary>
    private void Link(TracedNode above, string label, TracedNode below)
    {
        _labels[above.Id][label[0] - 'a'] = label;
        above.SetChild(label, below);
    }

    /// <summary>Show how much of the text has been matched: a bar stands between the matched letters and the rest.</summary>
    private void Progress(string text, int done)
    {
        _t.Set("matched", text[..done] + "|" + text[done..]);
    }

    /// <summary>Turn the word ends that the last prefix query marked back into plain word ends.</summary>
    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("done");
        }
        _marked.Clear();
    }

    /// <summary>Every stored word in alphabetical order, untraced.</summary>
    public List<string> Words()
    {
        var found = new List<string>();
        Gather(_root, "", found);
        return found;
    }

    private void Gather(TracedNode node, string text, List<string> found)
    {
        if (_endsWord[node.Id])
        {
            found.Add(text);
        }
        foreach (char letter in Alphabet)
        {
            string label = LabelFor(node, letter);
            if (label != "")
            {
                Gather(node.Child(label)!, text + label, found);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new RadixTree(t);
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
                case "starts_with":
                    tree.StartsWith(word);
                    break;
            }
        }
    }
}
