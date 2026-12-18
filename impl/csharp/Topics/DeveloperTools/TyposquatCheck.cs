// Typosquat check: before installing a package, compare its name with the names in a registry of known
// packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
// one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
// near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
// bounds on it, from the lengths and from the letter counts, skip most of the registry without it.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class TyposquatCheck
{
    private const int LengthGapColumn = 0; // the columns of the registry table
    private const int LetterGapColumn = 1;
    private const int DistanceColumn = 2;

    /// <summary>The difference in length. Every insertion or deletion changes the length by one, so the
    /// edit distance is at least this.</summary>
    public static int LengthGap(string a, string b) => Math.Abs(a.Length - b.Length);

    /// <summary>Count the letters that `a` has too many of and the letters it has too few of, compared
    /// with `b`. One edit can fix at most one of each, so the edit distance is at least the larger
    /// count.</summary>
    public static int LetterGap(string a, string b)
    {
        int[] counts = new int[128]; // one counter per ASCII character
        foreach (char ch in a)
        {
            counts[ch]++;
        }
        foreach (char ch in b)
        {
            counts[ch]--;
        }
        int tooMany = 0;
        int tooFew = 0;
        foreach (int count in counts)
        {
            if (count > 0)
            {
                tooMany += count;
            }
            else
            {
                tooFew -= count;
            }
        }
        return Math.Max(tooMany, tooFew);
    }

    /// <summary>The fewest single-letter insertions, deletions and substitutions that turn `a` into `b`.
    /// Cell (i, j) holds the distance between the first i letters of `a` and the first j of `b`.</summary>
    public static int EditDistance(string a, string b, TracedGrid table)
    {
        for (int i = 0; i <= a.Length; i++)
        {
            table.Set(i, 0, i);
        }
        for (int j = 1; j <= b.Length; j++)
        {
            table.Set(0, j, j);
        }
        for (int i = 1; i <= a.Length; i++)
        {
            for (int j = 1; j <= b.Length; j++)
            {
                int change = a[i - 1] == b[j - 1] ? 0 : 1;
                int best = table.Value(i - 1, j - 1) + change; // keep or substitute a letter
                best = Math.Min(best, table.Value(i - 1, j) + 1); // delete a letter of a
                best = Math.Min(best, table.Value(i, j - 1) + 1); // insert a letter of b
                table.Set(i, j, best);
            }
        }
        return table.Value(a.Length, b.Length);
    }

    /// <summary>The row and column headings of a distance table: an empty one, then each letter.</summary>
    private static List<string> Letters(string name) => ["", .. name.Select(ch => ch.ToString())];

    /// <summary>Decide whether to trust a package name. Return the verdict, "known", "near" or "unknown",
    /// the registry entry it is or is nearest to (-1 if none is within `limit` edits), and the
    /// distance.</summary>
    public static (string Verdict, int Nearest, int Distance) Check(string proposed, IReadOnlyList<string> registry,
        int limit, TracedGrid board, Tracer t)
    {
        int nearest = -1;
        int best = limit + 1;
        int computed = 0; // how many edit distances had to be worked out in full
        for (int k = 0; k < registry.Count; k++)
        {
            string name = registry[k];
            if (name == proposed)
            {
                board.Set(k, DistanceColumn, 0);
                board.Mark(k, DistanceColumn, "done");
                return ("known", k, 0);
            }
            int gap = LengthGap(proposed, name);
            board.Set(k, LengthGapColumn, gap);
            if (gap > limit)
            {
                board.Mark(k, LengthGapColumn, "rejected");
                continue;
            }
            gap = LetterGap(proposed, name);
            board.Set(k, LetterGapColumn, gap);
            if (gap > limit)
            {
                board.Mark(k, LetterGapColumn, "rejected");
                continue;
            }
            TracedGrid table = t.Table("distance to " + name, Letters(proposed), Letters(name));
            int distance = EditDistance(proposed, name, table);
            computed++;
            t.Set("edit distances computed", computed);
            board.Set(k, DistanceColumn, distance);
            if (distance <= limit)
            {
                table.Mark(proposed.Length, name.Length, "target");
                board.Mark(k, DistanceColumn, "target");
            }
            else
            {
                table.Mark(proposed.Length, name.Length, "visited");
                board.Mark(k, DistanceColumn, "visited");
            }
            if (distance < best)
            {
                best = distance;
                nearest = k;
            }
        }
        return nearest >= 0 ? ("near", nearest, best) : ("unknown", -1, best);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "The same name");
        t.Legend("rejected", "Too far already: skipped");
        t.Legend("target", "Near: probably the name that was meant");
        t.Legend("visited", "Not near");
        string proposed = input.GetProperty("proposed").GetString()!;
        List<string> registry = input.GetProperty("registry").EnumerateArray().Select(n => n.GetString()!).ToList();
        int limit = input.GetProperty("max_distance").GetInt32();
        t.Set("proposed name", proposed);
        t.Set("edit distances computed", 0);
        TracedGrid board = t.Table("registry", registry, ["length gap", "letter gap", "distance"]);
        (string verdict, int nearest, int distance) = Check(proposed, registry, limit, board, t);
        if (verdict == "known")
        {
            t.Set("verdict", "known");
            t.Note($"{proposed} is in the registry: install it");
        }
        else if (verdict == "near")
        {
            t.Set("verdict", "likely typosquat");
            t.Note($"{proposed} is not in the registry, but {registry[nearest]} is, {distance} "
                + $"edit{(distance > 1 ? "s" : "")} away. Do not install it: this is what a typo, or a package "
                + "planted to catch one, looks like");
        }
        else
        {
            t.Set("verdict", "unknown name");
            t.Note($"{proposed} is not in the registry and is not within {limit} edits of any name in it: "
                + "it may have been made up. Do not install it without checking where the name came from");
        }
    }
}
