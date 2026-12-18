// Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
// suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
// `width` states go on to the next level. A greedy chain is the same search with a width of one. The
// proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
// letters already in place, with optional noise.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class TreeOfThoughts
{
    /// <summary>A partial solution: the word reached, how it was scored, and the thought it came from.</summary>
    public sealed class Thought(int word, int score, Thought? parent, TracedNode view)
    {
        public int Word { get; } = word;
        public int Score { get; } = score;
        public Thought? Parent { get; } = parent;
        public TracedNode View { get; } = view;
    }

    public static bool OneLetterApart(string a, string b)
    {
        if (a.Length != b.Length)
        {
            return false;
        }
        int different = 0;
        for (int k = 0; k < a.Length; k++)
        {
            if (a[k] != b[k])
            {
                different++;
            }
        }
        return different == 1;
    }

    /// <summary>A stand-in for asking a model for next steps: the first `branch` words of the dictionary
    /// that are one letter away from this word and not in the tree yet.</summary>
    public static List<int> Propose(string[] words, int word, bool[] used, int branch)
    {
        var found = new List<int>();
        for (int other = 0; other < words.Length; other++)
        {
            if (found.Count < branch && !used[other] && OneLetterApart(words[word], words[other]))
            {
                found.Add(other);
            }
        }
        return found;
    }

    /// <summary>A stand-in for asking a model how promising a partial solution is: 10 points for every
    /// letter already in its final place, moved up or down by as much as `noise`.</summary>
    public static int Evaluate(string word, string target, int noise, Prng prng)
    {
        int score = 0;
        for (int k = 0; k < word.Length; k++)
        {
            if (k < target.Length && word[k] == target[k])
            {
                score += 10;
            }
        }
        if (noise > 0)
        {
            score += prng.NextInt(2 * noise + 1) - noise;
        }
        return score;
    }

    /// <summary>Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored
    /// thoughts of each level. Return the words from start to target (none if the search fails) and the
    /// number of model calls made: one for each state expanded and one for each proposal scored.</summary>
    public static (List<int> Path, int Calls) Search(TracedNodes tree, Tracer t, string[] words, int start, int target,
        int width, int branch, int depth, int noise, Prng prng)
    {
        var used = new bool[words.Length];
        used[start] = true;
        var root = new Thought(start, 0, null, tree.Create(0, words[start]));
        root.View.Mark("active");
        var beam = new List<Thought> { root };
        int calls = 0;
        for (int level = 1; level <= depth; level++)
        {
            t.Set("level", level);
            var candidates = new List<Thought>();
            foreach (Thought thought in beam)
            {
                calls++;
                List<int> proposals = Propose(words, thought.Word, used, branch);
                thought.View.Mark("visited");
                foreach (int word in proposals)
                {
                    used[word] = true;
                    calls++;
                    int score = Evaluate(words[word], words[target], noise, prng);
                    var child = new Thought(word, score, thought, tree.Create(score, words[word]));
                    List<TracedNode> children = thought.View.Children();
                    children.Add(child.View);
                    thought.View.SetChildren(children);
                    child.View.Note(score.ToString());
                    child.View.Mark("frontier");
                    candidates.Add(child);
                    if (word == target) // a finished ladder can be checked for certain, whatever its score
                    {
                        t.Set("model calls", calls);
                        return (Solution(child), calls);
                    }
                }
            }
            t.Set("model calls", calls);
            if (candidates.Count == 0)
            {
                t.Note($"Dead end at level {level}: no state in the beam has a next step");
                return ([], calls);
            }
            // Keep the best `width`: a stable insertion sort, highest score first.
            for (int i = 1; i < candidates.Count; i++)
            {
                Thought moving = candidates[i];
                int j = i;
                while (j > 0 && candidates[j - 1].Score < moving.Score)
                {
                    candidates[j] = candidates[j - 1];
                    j--;
                }
                candidates[j] = moving;
            }
            beam = [];
            for (int rank = 0; rank < candidates.Count; rank++)
            {
                if (rank < width)
                {
                    beam.Add(candidates[rank]);
                    candidates[rank].View.Mark("active");
                }
                else
                {
                    candidates[rank].View.Mark("rejected");
                }
            }
        }
        t.Note($"No solution within {depth} levels");
        return ([], calls);
    }

    /// <summary>Walk back from the target to the start, marking the chain of thoughts that solved the
    /// puzzle.</summary>
    private static List<int> Solution(Thought last)
    {
        var path = new List<int>();
        for (Thought? thought = last; thought != null; thought = thought.Parent)
        {
            thought.View.Mark("path");
            path.Add(thought.Word);
        }
        path.Reverse();
        return path;
    }

    private static string Outcome((List<int> Path, int Calls) found) =>
        found.Path.Count == 0
            ? $"fails after {found.Calls} model calls"
            : $"solves it in {found.Path.Count - 1} steps with {found.Calls} model calls";

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Proposed and scored");
        t.Legend("active", "Kept");
        t.Legend("visited", "Expanded");
        t.Legend("rejected", "Pruned");
        t.Legend("path", "Solution");
        string[] words = input.GetProperty("words").EnumerateArray().Select(word => word.GetString()!).ToArray();
        int start = Array.IndexOf(words, input.GetProperty("start").GetString());
        int target = Array.IndexOf(words, input.GetProperty("target").GetString());
        int width = input.GetProperty("width").GetInt32();
        int branch = input.GetProperty("branch").GetInt32();
        int depth = input.GetProperty("depth").GetInt32();
        int noise = input.GetProperty("noise").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        t.Set("target", input.GetProperty("target").GetString());
        var greedy = Search(t.Nodes("greedy chain", "tree"), t, words, start, target, 1, branch, depth, noise, prng);
        t.Note($"The greedy chain {Outcome(greedy)}. Now the same puzzle keeping {width} states a level");
        var wide = Search(t.Nodes("tree of thoughts", "tree"), t, words, start, target, width, branch, depth, noise,
            prng);
        t.Note($"Width 1 {Outcome(greedy)}; width {width} {Outcome(wide)}");
    }
}
