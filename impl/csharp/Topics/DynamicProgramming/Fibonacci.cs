// Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class Fibonacci
{
    /// <summary>A memo slot whose answer has not been computed yet.</summary>
    public const int Unknown = -1;

    /// <summary>Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly.</summary>
    public static int Naive(int n, TracedArray calls, Tracer t)
    {
        t.Enter("fib", [("n", n)]);
        calls.Set(n, calls.ToArray()[n] + 1); // tally how often each subproblem is solved
        int result;
        if (n < 2)
        {
            result = n;
        }
        else
        {
            int a = Naive(n - 1, calls, t);
            int b = Naive(n - 2, calls, t);
            result = a + b;
        }
        t.Exit();
        return result;
    }

    /// <summary>The same recursion, but each answer is written in the memo and looked up from then on.</summary>
    public static int Memoized(int n, TracedArray memo, Tracer t)
    {
        t.Enter("fib_memo", [("n", n)]);
        int result = memo.Get(n);
        if (result == Unknown)
        {
            if (n < 2)
            {
                result = n;
            }
            else
            {
                int a = Memoized(n - 1, memo, t);
                int b = Memoized(n - 2, memo, t);
                result = a + b;
            }
            memo.Set(n, result);
        }
        t.Exit();
        return result;
    }

    /// <summary>No recursion: fill the table from the smallest subproblems upwards.</summary>
    public static int Tabulated(int n, Tracer t)
    {
        TracedArray table = t.Array("table", new int[n + 1]);
        table.Set(0, 0);
        if (n >= 1)
        {
            table.Set(1, 1);
        }
        for (int i = 2; i <= n; i++)
        {
            int a = table.Get(i - 1);
            int b = table.Get(i - 2);
            table.Set(i, a + b);
        }
        int answer = table.Get(n);
        table.Mark(n, "path");
        return answer;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int n = input.GetProperty("n").GetInt32();
        TracedArray calls = t.Array("calls", new int[n + 1]);
        Naive(n, calls, t);
        t.Note("Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.");
        TracedArray memo = t.Array("memo", Enumerable.Repeat(Unknown, n + 1));
        Memoized(n, memo, t);
        t.Note("Last: no recursion at all. Fill a table from the smallest subproblem up.");
        int answer = Tabulated(n, t);
        t.Set("answer", answer);
    }
}
