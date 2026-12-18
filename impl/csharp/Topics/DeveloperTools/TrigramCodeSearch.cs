// Trigram index for code search: to find a string in many files without reading them all, index every
// file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
// occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
// posting lists gives the only files that can match. They are candidates, not answers: each is then read
// to confirm, because the trigrams may all be there without being next to each other.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class TrigramCodeSearch
{
    /// <summary>The distinct three-character pieces of a text, in order of first appearance.</summary>
    public static List<string> Trigrams(string text)
    {
        var found = new List<string>();
        for (int i = 0; i + 3 <= text.Length; i++)
        {
            string piece = text.Substring(i, 3);
            if (!found.Contains(piece))
            {
                found.Add(piece);
            }
        }
        return found;
    }

    /// <summary>The posting list of every trigram: the numbers of the files that contain it,
    /// ascending.</summary>
    public static Dictionary<string, List<int>> BuildIndex(IReadOnlyList<string> contents)
    {
        var index = new Dictionary<string, List<int>>();
        for (int file = 0; file < contents.Count; file++)
        {
            foreach (string piece in Trigrams(contents[file]))
            {
                if (!index.TryGetValue(piece, out List<int>? posting))
                {
                    posting = [];
                    index[piece] = posting;
                }
                posting.Add(file);
            }
        }
        return index;
    }

    /// <summary>The numbers in both of two ascending lists, found by walking the two together.</summary>
    public static List<int> Intersect(IReadOnlyList<int> a, IReadOnlyList<int> b)
    {
        var both = new List<int>();
        int i = 0;
        int j = 0;
        while (i < a.Count && j < b.Count)
        {
            if (a[i] == b[j])
            {
                both.Add(a[i]);
                i++;
                j++;
            }
            else if (a[i] < b[j])
            {
                i++;
            }
            else
            {
                j++;
            }
        }
        return both;
    }

    /// <summary>Find the files that contain the query. Return the candidates the index gives and, of
    /// those, the files that really match.</summary>
    public static (List<int> Candidates, List<int> Matches) Search(string query, IReadOnlyList<string> contents,
        Dictionary<string, List<int>> index, TracedGrid lists, TracedGrid files, Tracer t)
    {
        List<int> candidates = Enumerable.Range(0, contents.Count).ToList(); // without a trigram to look up, every file is a candidate
        t.Set("candidates", candidates.Count);
        foreach (string piece in Trigrams(query))
        {
            int row = lists.AddRow("\"" + piece + "\"");
            List<int> posting = index.TryGetValue(piece, out List<int>? listed) ? listed : [];
            foreach (int file in posting)
            {
                lists.SetText(row, file, "x");
            }
            candidates = Intersect(candidates, posting);
            foreach (int file in candidates)
            {
                lists.Mark(row, file, "frontier");
            }
            t.Set("candidates", candidates.Count);
            if (candidates.Count == 0)
            {
                break; // no file has every trigram so far: nothing can match
            }
        }
        var matches = new List<int>();
        int scanned = 0;
        t.Set("files read", scanned);
        foreach (int file in candidates) // confirm each candidate by reading it
        {
            files.Mark(file, 0, "active");
            scanned++;
            t.Set("files read", scanned);
            if (contents[file].Contains(query, StringComparison.Ordinal))
            {
                matches.Add(file);
                files.SetText(file, 0, "yes");
                files.Mark(file, 0, "done");
            }
            else
            {
                files.SetText(file, 0, "no");
                files.Mark(file, 0, "path");
            }
        }
        return (candidates, matches);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Still a candidate");
        t.Legend("active", "Being read");
        t.Legend("done", "Contains the query");
        t.Legend("path", "Read for nothing");
        List<string> names = input.GetProperty("names").EnumerateArray().Select(n => n.GetString()!).ToList();
        List<string> contents = input.GetProperty("contents").EnumerateArray().Select(c => c.GetString()!).ToList();
        string query = input.GetProperty("query").GetString()!;
        Dictionary<string, List<int>> index = BuildIndex(contents);
        t.Set("query", "\"" + query + "\"");
        t.Set("trigrams in the index", index.Count);
        TracedGrid files = t.Table("files", names.Select((name, f) => name + ": " + contents[f]).ToList(), ["match"]);
        TracedGrid lists = t.Table("posting lists", [], names);
        if (query.Length < 3)
        {
            t.Note("The query is shorter than three characters and so has no trigram: the index cannot rule out "
                + "any file, and every file must be read");
        }
        (List<int> candidates, List<int> matches) = Search(query, contents, index, lists, files, t);
        if (query.Length >= 3 && matches.Count < candidates.Count)
        {
            t.Note($"{candidates.Count - matches.Count} of the {candidates.Count} candidates had every trigram of the "
                + "query but not the query: the trigrams were there, just not side by side");
        }
        t.Note($"{matches.Count} of {names.Count} files match, found by reading {candidates.Count} of them");
    }
}
