// LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class Lz78Compression
{
    public const int Index = 0, Char = 1; // the rows of the output table: one column for each pair sent
    public const string None = "-"; // the character of a last pair that has none: the input ended inside a known phrase

    /// <summary>
    /// The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.
    /// Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
    /// reached through a link named by that character.
    /// </summary>
    public sealed class Dictionary
    {
        public readonly TracedNodes Nodes;
        public readonly TracedNode Root;
        public readonly List<string> Phrases = [""]; // by number
        public readonly List<TracedNode> ByIndex = [];

        public Dictionary(Tracer t)
        {
            Nodes = t.Nodes("dictionary", "tree");
            Root = Nodes.Create(0, "·");
            Root.Note("0");
            ByIndex.Add(Root);
        }

        /// <summary>Give the phrase of parent followed by ch the next number.</summary>
        public TracedNode Add(TracedNode parent, char ch)
        {
            int index = Phrases.Count;
            string phrase = Phrases[parent.Peek()] + ch;
            TracedNode node = Nodes.Create(index, phrase);
            node.Note(index.ToString());
            parent.SetChild(ch.ToString(), node);
            Phrases.Add(phrase);
            ByIndex.Add(node);
            return node;
        }
    }

    /// <summary>Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary.</summary>
    public static List<(int Index, string Char)> Compress(TracedText source, Dictionary dictionary, TracedGrid output)
    {
        TracedNodes nodes = dictionary.Nodes;
        var pairs = new List<(int Index, string Char)>();
        int n = source.Length;
        int start = 0; // where the current phrase begins
        TracedNode node = dictionary.Root;
        nodes.Pointer("phrase", node);
        for (int i = 0; i < n; i++)
        {
            char ch = source.Get(i);
            TracedNode? longer = node.Child(ch.ToString());
            if (longer is not null)
            {
                node = longer; // the phrase so far, one character longer, is known: keep going
                nodes.Pointer("phrase", node);
                source.Range("phrase", start, i);
                continue;
            }
            // The longest known phrase followed by ch is new: send it as a pair and learn it.
            int index = node.Value();
            output.Set(Index, pairs.Count, index);
            output.SetText(Char, pairs.Count, ch.ToString());
            pairs.Add((index, ch.ToString()));
            dictionary.Add(node, ch);
            source.Range("encoded part", 0, i);
            if (i > start)
            {
                source.Range("phrase", 0, -1);
            }
            start = i + 1;
            node = dictionary.Root;
            nodes.Pointer("phrase", node);
        }
        if (node != dictionary.Root)
        {
            // The input ended inside a phrase that is already known: send its number with no character.
            int index = node.Value();
            output.Set(Index, pairs.Count, index);
            output.SetText(Char, pairs.Count, None);
            pairs.Add((index, ""));
            source.Range("encoded part", 0, n - 1);
            source.Range("phrase", 0, -1);
        }
        nodes.Drop("phrase");
        return pairs;
    }

    /// <summary>Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase index plus the character.</summary>
    public static string Decompress(TracedGrid output, List<(int Index, string Char)> pairs, Dictionary dictionary, TracedText decoded, Tracer t)
    {
        TracedNodes nodes = dictionary.Nodes;
        dictionary.Root.Mark("visited");
        for (int k = 0; k < pairs.Count; k++)
        {
            int index = output.Get(Index, k);
            output.Get(Char, k);
            string ch = pairs[k].Char; // the table shows the character; the pairs keep it
            nodes.Pointer("pair", dictionary.ByIndex[index]);
            decoded.Append(dictionary.Phrases[index] + ch);
            if (ch != "")
            {
                dictionary.ByIndex[k + 1].Mark("visited"); // learned: phrase index followed by ch
            }
        }
        nodes.Drop("pair");
        t.Note($"The decoder rebuilt the text and learned the same {dictionary.Phrases.Count - 1} phrases");
        return decoded.ToString();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string text = input.GetProperty("text").GetString()!;
        t.Legend("visited", "Learned");
        TracedText source = t.Text("input", text);
        var dictionary = new Dictionary(t);
        // At most one pair per character, so the output has room for as many pairs as the input has characters.
        TracedGrid output = t.Table("output", ["index", "char"], Enumerable.Range(1, text.Length).Select(k => k.ToString()).ToList());
        var pairs = Compress(source, dictionary, output);
        t.Note($"{text.Length} characters became {pairs.Count} pairs");
        TracedText decoded = t.Text("decoded", "");
        Decompress(output, pairs, dictionary, decoded, t);
    }
}
