// Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
// it and the text to put in its place. The edit is applied only if the search text occurs exactly
// once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
// which one was meant.
//
// No language model runs here: the edits are scripted, where a real agent's model would write them.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class SearchReplaceEdit
{
    public sealed record Edit(string Search, string Replace);

    /// <summary>Where the search text occurs in the file. Stops at the second match: two is already too many.</summary>
    public static List<int> FindMatches(TracedText file, TracedText search)
    {
        int n = file.Length;
        int m = search.Length;
        var matches = new List<int>();
        for (int start = 0; start <= n - m; start++)
        {
            search.Align(file, start);
            int matched = 0;
            while (matched < m && file.Equal(start + matched, search, matched))
            {
                matched++;
            }
            if (matched == m)
            {
                matches.Add(start);
                if (matches.Count == 2)
                {
                    break;
                }
            }
        }
        return matches;
    }

    /// <summary>Replace the one occurrence of the search text. Return where it matched (at most two places
    /// are reported); the file changes only if that is exactly one place.</summary>
    public static List<int> ApplyEdit(TracedText file, TracedText search, string replacement)
    {
        List<int> matches = FindMatches(file, search);
        if (matches.Count == 1)
        {
            int at = matches[0];
            search.Align(file, at);
            file.Splice(at, search.Length, replacement);
            for (int i = at; i < at + replacement.Length; i++)
            {
                file.Mark(i, "done");
            }
        }
        return matches;
    }

    /// <summary>Apply the edits one after another, each to the file the earlier ones left. Return the number
    /// of matches each edit found (2 stands for two or more).</summary>
    public static List<int> ApplyAll(TracedText file, List<Edit> edits, Tracer t)
    {
        TracedText search = t.Text("search", "");
        TracedText replace = t.Text("replace", "");
        var counts = new List<int>();
        int applied = 0;
        for (int k = 0; k < edits.Count; k++)
        {
            if (counts.Count > 0 && counts[^1] == 2)
            {
                file.Range("first match", 0, -1); // the refused edit's two matches are no longer shown
                file.Range("second match", 0, -1);
            }
            search.Splice(0, search.Length, edits[k].Search);
            replace.Splice(0, replace.Length, edits[k].Replace);
            List<int> matches = ApplyEdit(file, search, edits[k].Replace);
            if (matches.Count == 1)
            {
                applied++;
                t.Set($"edit {k + 1}", $"applied at position {matches[0]}");
            }
            else if (matches.Count == 0)
            {
                t.Set($"edit {k + 1}", "refused, no match");
                t.Note($"Edit {k + 1}: the search text is nowhere in the file. The file is not what the edit "
                    + "was written against, so the edit is refused and nothing changes");
            }
            else
            {
                file.Range("first match", matches[0], matches[0] + search.Length - 1);
                file.Range("second match", matches[1], matches[1] + search.Length - 1);
                t.Set($"edit {k + 1}", "refused, more than one match");
                t.Note($"Edit {k + 1}: the search text matches at position {matches[0]} and again at "
                    + $"{matches[1]}, and nothing says which was meant. The edit is refused and nothing changes");
            }
            counts.Add(matches.Count);
            t.Set("edits applied", $"{applied} of {k + 1}");
        }
        return counts;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Replaced");
        TracedText file = t.Text("file", input.GetProperty("file").GetString()!);
        List<Edit> edits = input.GetProperty("edits").EnumerateArray()
            .Select(item => new Edit(item.GetProperty("search").GetString()!, item.GetProperty("replace").GetString()!))
            .ToList();
        ApplyAll(file, edits, t);
    }
}
