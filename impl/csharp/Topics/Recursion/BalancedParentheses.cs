// Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//
// Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
// With `prune` false the second rule becomes "while fewer than n have been closed", and every
// complete string has to be checked at the end instead.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public sealed class BalancedParentheses(int n, bool prune, TracedText prefix, TracedNodes tree, Tracer t)
{
    // prefix: the string built so far, edited in place.
    // tree: one node per prefix tried, "(" to the left and ")" to the right.
    public List<string> Found { get; } = [];

    public void Generate(TracedNode node, int opened, int closed)
    {
        t.Enter("generate", [("open", opened), ("close", closed)]);
        if (opened + closed == 2 * n)
        {
            if (prune || Balanced())
            {
                node.Mark("done");
                Found.Add(prefix.ToString());
                t.Set("found", Found.Count);
            }
            else
            {
                node.Mark("rejected");
            }
            t.Exit();
            return;
        }
        if (opened < n)
        {
            Extend(node, '(', opened + 1, closed);
        }
        int limit = prune ? opened : n;
        if (closed < limit)
        {
            Extend(node, ')', opened, closed + 1);
        }
        t.Exit();
    }

    /// <summary>Append the bracket, explore everything that follows it, then take it off again.</summary>
    private void Extend(TracedNode node, char bracket, int opened, int closed)
    {
        TracedNode child = tree.Create(0, bracket.ToString());
        if (bracket == '(')
        {
            node.SetLeft(child);
        }
        else
        {
            node.SetRight(child);
        }
        prefix.Append(bracket.ToString());
        Generate(child, opened, closed);
        prefix.Remove(prefix.Length - 1); // backtrack
    }

    /// <summary>Read the string left to right: is no ")" ever without an earlier "(" to match?</summary>
    private bool Balanced()
    {
        int depth = 0;
        for (int i = 0; i < prefix.Length; i++)
        {
            depth += prefix.Get(i) == '(' ? 1 : -1;
            if (depth < 0) return false;
        }
        return true;
    }

    /// <summary>Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")").</summary>
    public static List<string> Solve(int n, bool prune, Tracer t)
    {
        TracedText prefix = t.Text("prefix", "");
        TracedNodes tree = t.Nodes("choices", "tree");
        var generator = new BalancedParentheses(n, prune, prefix, tree, t);
        generator.Generate(tree.Create(0, "*"), 0, 0);
        return generator.Found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        bool prune = !input.TryGetProperty("prune", out JsonElement flag) || flag.GetBoolean();
        Solve(input.GetProperty("n").GetInt32(), prune, t);
    }
}
