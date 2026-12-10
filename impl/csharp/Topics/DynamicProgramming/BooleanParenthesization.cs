// Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//
// Two tables over the stretches of the expression: the ways each stretch can be true, and false.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class BooleanParenthesization
{
    /// <summary>The expression alternates operands (T, F) and operators (&amp; | ^), starting and ending with an operand.</summary>
    public static int CountTrue(TracedText expression, Tracer t)
    {
        int n = (expression.Length + 1) / 2; // operand k is at position 2k, the operator after it at 2k + 1
        var names = Enumerable.Range(0, n).Select(k => $"{expression.Peek(2 * k)}{k + 1}").ToList();
        TracedGrid whenTrue = t.Table("true", names, names); // true[i][j]: the ways operands i..j can be bracketed to give T
        TracedGrid whenFalse = t.Table("false", names, names); // false[i][j]: the same for F

        for (int i = 0; i < n; i++)
        {
            if (expression.Get(2 * i) == 'T')
            {
                whenTrue.Set(i, i, 1);
                whenFalse.Set(i, i, 0);
            }
            else
            {
                whenTrue.Set(i, i, 0);
                whenFalse.Set(i, i, 1);
            }
        }

        for (int length = 2; length <= n; length++)
        {
            for (int i = 0; i + length <= n; i++)
            {
                int j = i + length - 1;
                expression.Range("stretch", 2 * i, 2 * j);
                int waysTrue = 0, waysFalse = 0;
                for (int k = i; k < j; k++)
                {
                    // The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
                    char op = expression.Get(2 * k + 1);
                    int leftTrue = whenTrue.Get(i, k);
                    int leftFalse = whenFalse.Get(i, k);
                    int rightTrue = whenTrue.Get(k + 1, j);
                    int rightFalse = whenFalse.Get(k + 1, j);
                    int both = (leftTrue + leftFalse) * (rightTrue + rightFalse); // every pairing of the two sides
                    if (op == '&')
                    {
                        waysTrue += leftTrue * rightTrue;
                        waysFalse += both - leftTrue * rightTrue;
                    }
                    else if (op == '|')
                    {
                        waysTrue += both - leftFalse * rightFalse;
                        waysFalse += leftFalse * rightFalse;
                    }
                    else // '^'
                    {
                        waysTrue += leftTrue * rightFalse + leftFalse * rightTrue;
                        waysFalse += leftTrue * rightTrue + leftFalse * rightFalse;
                    }
                }
                whenTrue.Set(i, j, waysTrue);
                whenFalse.Set(i, j, waysFalse);
            }
        }
        expression.Range("stretch", 1, 0);
        whenTrue.Mark(0, n - 1, "done");
        t.Set("ways to get true", whenTrue.Value(0, n - 1));
        return whenTrue.Value(0, n - 1);
    }

    public static void Run(JsonElement input, Tracer t) =>
        CountTrue(t.Text("expression", input.GetProperty("expression").GetString()!), t);
}
