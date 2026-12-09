// LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class LzwCompression
{
    /// <summary>
    /// The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.
    /// The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
    /// one character longer is a child of it, reached through a link named by that character.
    /// </summary>
    public sealed class Dictionary
    {
        public readonly TracedNodes Nodes;
        public readonly TracedNode Root;
        public readonly List<string> Phrases = []; // by code
        public readonly List<TracedNode> ByCode = [];

        public Dictionary(string alphabet, Tracer t)
        {
            Nodes = t.Nodes("dictionary", "tree");
            Root = Nodes.Create(-1, "·");
            foreach (char ch in alphabet) Add(Root, ch);
        }

        /// <summary>Give the phrase of parent followed by ch the next free code.</summary>
        public TracedNode Add(TracedNode parent, char ch)
        {
            int code = Size;
            string phrase = (parent == Root ? "" : Phrases[parent.Peek()]) + ch;
            TracedNode node = Nodes.Create(code, phrase);
            node.Note(code.ToString());
            parent.SetChild(ch.ToString(), node);
            Phrases.Add(phrase);
            ByCode.Add(node);
            return node;
        }

        public int Size => Phrases.Count;
    }

    /// <summary>Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character.</summary>
    public static int[] Compress(TracedText source, Dictionary dictionary, TracedList output)
    {
        TracedNodes nodes = dictionary.Nodes;
        int n = source.Length;
        int start = 0; // where the current phrase begins
        char first = source.Get(0);
        TracedNode node = dictionary.Root.Child(first.ToString())!;
        nodes.Pointer("phrase", node);
        source.Range("phrase", 0, 0);
        for (int i = 1; i < n; i++)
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
            output.Append(node.Value()); // the longest known phrase ends before i: send its code
            source.Range("sent", 0, i - 1);
            dictionary.Add(node, ch);
            start = i;
            node = dictionary.Root.Child(ch.ToString())!;
            nodes.Pointer("phrase", node);
            source.Range("phrase", i, i);
        }
        output.Append(node.Value());
        source.Range("sent", 0, n - 1);
        source.Range("phrase", 0, -1);
        nodes.Drop("phrase");
        return output.ToArray();
    }

    /// <summary>
    /// Rebuild the text and, one step behind the encoder, the same dictionary.
    /// The decoder starts knowing only the single characters, marked as learned. Each code
    /// teaches it one more phrase: the phrase before followed by the first character of this one.
    /// </summary>
    public static string Decompress(TracedList codes, Dictionary dictionary, int alphabetSize, TracedText decoded, Tracer t)
    {
        TracedNodes nodes = dictionary.Nodes;
        for (int code = 0; code < alphabetSize; code++) dictionary.ByCode[code].Mark("visited");
        int known = alphabetSize;
        string previous = "";
        for (int k = 0; k < codes.Count; k++)
        {
            int code = codes.Get(k);
            t.Set("code", code);
            string phrase;
            if (code < known)
            {
                phrase = dictionary.Phrases[code];
            }
            else
            {
                // The encoder added this code just before sending it: the phrase before, plus its own first character.
                t.Note($"Code {code} is not known yet: it can only be {previous} plus its own first character, {previous[0]}");
                phrase = previous + previous[0];
            }
            nodes.Pointer("code", dictionary.ByCode[code]);
            decoded.Append(phrase);
            if (previous != "")
            {
                dictionary.ByCode[known].Mark("visited"); // learned: the phrase before plus the first character of this one
                known++;
            }
            previous = phrase;
        }
        nodes.Drop("code");
        t.Set("code", null);
        t.Note($"The decoder rebuilt the text and learned the same {dictionary.Size} phrases");
        return decoded.ToString();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string text = input.GetProperty("text").GetString()!;
        // A real coder starts with all 256 byte values.
        string alphabet = new string(text.Distinct().OrderBy(ch => ch, Comparer<char>.Default).ToArray());
        t.Legend("visited", "Learned");
        TracedText source = t.Text("input", text);
        var dictionary = new Dictionary(alphabet, t);
        TracedList output = t.List("output");
        int[] codes = Compress(source, dictionary, output);
        t.Note($"{text.Length} characters became {codes.Length} codes");
        TracedText decoded = t.Text("decoded", "");
        Decompress(output, dictionary, alphabet.Length, decoded, t);
    }
}
