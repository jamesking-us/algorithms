// Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
// a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
// a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class RetrievalAugmentedGeneration
{
    private const int Overlap = 0, Rank = 1, Tokens = 2, Prompt = 3;
    private const int PieceTokens = 0, Total = 1;
    private const int Source = 0, Correct = 1;
    private static readonly string[] Stopwords =
    [
        "a", "an", "the", "is", "are", "do", "does", "i", "my", "you", "your", "to", "of", "in", "on",
        "for", "and", "how", "what", "when", "can", "it", "be", "get",
    ];
    private const string NoAnswer = "I do not know.";

    /// <summary>The words of a text in lower case, with punctuation taken off.</summary>
    public static List<string> Words(string text)
    {
        var found = new List<string>();
        string word = "";
        foreach (char ch in text)
        {
            if (ch >= 'A' && ch <= 'Z')
            {
                word += (char)(ch + 32);
            }
            else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'))
            {
                word += ch;
            }
            else if (ch == ' ' && word != "")
            {
                found.Add(word);
                word = "";
            }
        }
        if (word != "")
        {
            found.Add(word);
        }
        return found;
    }

    /// <summary>How many whitespace-separated words the text has.</summary>
    public static int TokenCount(string text)
    {
        int count = 0;
        bool inside = false;
        foreach (char ch in text)
        {
            if (ch != ' ' && !inside)
            {
                count++;
            }
            inside = ch != ' ';
        }
        return count;
    }

    /// <summary>One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark.</summary>
    public static List<string> SplitIntoChunks(IEnumerable<string> documents)
    {
        var chunks = new List<string>();
        foreach (string document in documents)
        {
            string sentence = "";
            foreach (char ch in document)
            {
                if (ch == ' ' && sentence == "")
                {
                    continue;
                }
                sentence += ch;
                if (ch == '.' || ch == '?' || ch == '!')
                {
                    chunks.Add(sentence);
                    sentence = "";
                }
            }
            if (sentence != "")
            {
                chunks.Add(sentence);
            }
        }
        return chunks;
    }

    /// <summary>How many different words of the question, stopwords aside, occur in the text.</summary>
    public static int CountOverlap(List<string> question, string text)
    {
        List<string> textWords = Words(text);
        var counted = new List<string>();
        foreach (string word in question)
        {
            if (!Stopwords.Contains(word) && !counted.Contains(word) && textWords.Contains(word))
            {
                counted.Add(word);
            }
        }
        return counted.Count;
    }

    /// <summary>Do the words of the phrase occur in the text, in a row?</summary>
    public static bool Contains(string text, string phrase)
    {
        List<string> haystack = Words(text);
        List<string> needle = Words(phrase);
        if (needle.Count == 0)
        {
            return false;
        }
        for (int start = 0; start + needle.Count <= haystack.Count; start++)
        {
            if (haystack.GetRange(start, needle.Count).SequenceEqual(needle))
            {
                return true;
            }
        }
        return false;
    }

    /// <summary>The k chunks that share most words with the question, best first. Chunks that share none are left out.</summary>
    public static List<int> Retrieve(TracedGrid table, List<string> question, List<string> chunks, int k)
    {
        var scores = new List<int>();
        var ranked = new List<int>();
        for (int c = 0; c < chunks.Count; c++)
        {
            scores.Add(CountOverlap(question, chunks[c]));
            table.Set(c, Overlap, scores[c]);
            if (scores[c] == 0)
            {
                continue;
            }
            int place = ranked.Count;
            while (place > 0 && scores[c] > scores[ranked[place - 1]])
            {
                place--;
            }
            if (place < k)
            {
                ranked.Insert(place, c);
                if (ranked.Count > k)
                {
                    ranked.RemoveAt(ranked.Count - 1);
                }
            }
        }
        for (int position = 0; position < ranked.Count; position++)
        {
            table.Set(ranked[position], Rank, position + 1);
            table.Mark(ranked[position], Rank, "frontier");
        }
        return ranked;
    }

    /// <summary>
    /// Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.
    /// The instructions and the question always go in, so their tokens are set aside first. A chunk
    /// goes in whole or not at all. Returns the chunks that went in.
    /// </summary>
    public static List<int> Assemble(Tracer t, TracedGrid table, TracedGrid prompt, string instructions, string question,
        List<string> chunks, List<int> ranked, int budget)
    {
        int used = TokenCount(instructions);
        int row = prompt.AddRow("instructions");
        prompt.Set(row, PieceTokens, used);
        prompt.Set(row, Total, used);
        int room = budget - used - TokenCount(question);
        t.Set("room for chunks", room);
        var included = new List<int>();
        foreach (int c in ranked)
        {
            int cost = TokenCount(chunks[c]);
            table.Set(c, Tokens, cost);
            if (cost > room)
            {
                table.SetText(c, Prompt, "out");
                table.Mark(c, Prompt, "rejected");
                continue;
            }
            room -= cost;
            used += cost;
            included.Add(c);
            table.SetText(c, Prompt, "in");
            table.Mark(c, Prompt, "done");
            row = prompt.AddRow($"C{c + 1}");
            prompt.Set(row, PieceTokens, cost);
            prompt.Set(row, Total, used);
            t.Set("room for chunks", room);
        }
        used += TokenCount(question);
        row = prompt.AddRow("question");
        prompt.Set(row, PieceTokens, TokenCount(question));
        prompt.Set(row, Total, used);
        return included;
    }

    /// <summary>
    /// The stand-in for a language model. It knows nothing of its own: it picks the context sentence
    /// that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any.
    /// </summary>
    public static int ScriptedModel(List<string> context, string question)
    {
        List<string> asked = Words(question);
        int best = -1;
        int bestScore = 0;
        for (int i = 0; i < context.Count; i++)
        {
            int score = CountOverlap(asked, context[i]);
            if (score > bestScore)
            {
                best = i;
                bestScore = score;
            }
        }
        return best;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string question = input.GetProperty("question").GetString()!;
        string expected = input.GetProperty("expected").GetString()!;
        List<string> chunks = SplitIntoChunks(input.GetProperty("documents").EnumerateArray().Select(document => document.GetString()!));
        t.Legend("target", "Holds the answer");
        t.Legend("frontier", "Retrieved");
        t.Legend("done", "In the prompt");
        t.Legend("rejected", "Left out: no room");
        t.Legend("path", "Copied as the reply");
        List<string> rows = chunks.Select((chunk, c) => $"C{c + 1}: {chunk}").ToList();
        TracedGrid table = t.Table("chunks", rows, ["overlap", "rank", "tokens", "prompt"]);
        TracedGrid prompt = t.Table("prompt", [], ["tokens", "total"]);
        int k = input.GetProperty("k").GetInt32();
        int budget = input.GetProperty("budget").GetInt32();
        t.Set("question", question);
        t.Set("k", k);
        t.Set("token budget", budget);

        // Only the checker knows where the answer is; retrieval and the stand-in do not.
        int needed = -1;
        for (int c = 0; c < chunks.Count; c++)
        {
            if (needed < 0 && Contains(chunks[c], expected))
            {
                needed = c;
                table.Mark(c, Overlap, "target");
            }
        }

        List<int> ranked = Retrieve(table, Words(question), chunks, k);
        List<int> included = Assemble(t, table, prompt, input.GetProperty("instructions").GetString()!, question, chunks, ranked, budget);

        int choice = ScriptedModel(included.Select(c => chunks[c]).ToList(), question);
        string reply = choice < 0 ? NoAnswer : chunks[included[choice]];
        TracedGrid answer = t.Table("reply", [], ["source", "correct"]);
        int row = answer.AddRow(reply);
        if (choice >= 0)
        {
            answer.SetText(row, Source, $"C{included[choice] + 1}");
            table.Mark(included[choice], Prompt, "path");
        }
        else
        {
            answer.SetText(row, Source, "-");
        }
        bool correct = choice >= 0 && Contains(reply, expected);
        answer.SetText(row, Correct, correct ? "yes" : "no");
        if (correct)
        {
            answer.Mark(row, Correct, "target");
        }

        if (correct)
        {
            t.Note($"Grounded: the reply is copied from C{included[choice] + 1}, which is in the prompt and holds the fact");
        }
        else if (needed < 0)
        {
            t.Note("No chunk of the corpus holds the fact, so nothing retrieved could ground the reply");
        }
        else if (!ranked.Contains(needed))
        {
            t.Note($"C{needed + 1} holds the fact but was not retrieved, so the reply has nothing to ground it");
        }
        else if (!included.Contains(needed))
        {
            t.Note($"C{needed + 1} was retrieved but did not fit the token budget, so the reply has nothing to ground it");
        }
        else
        {
            t.Note($"C{needed + 1} was in the prompt, but the stand-in copied another sentence that matches the question at least as well");
        }
    }
}
