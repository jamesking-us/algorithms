// Recursion and the call stack: two small recursive functions, watched one call at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class CallStack
{
    /// <summary>n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned.</summary>
    public static int Factorial(int n, TracedArray results, Tracer t)
    {
        t.Enter("factorial", [("n", n)]);
        results.Pointer("n", n);
        int result;
        if (n == 0)
        {
            result = 1; // the base case: no further call
        }
        else
        {
            int smaller = Factorial(n - 1, results, t);
            results.Pointer("n", n);
            result = n * smaller; // this multiplication had to wait for the call to return
        }
        results.Set(n, result);
        t.Exit();
        return result;
    }

    /// <summary>The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned.</summary>
    public static int SumFrom(TracedArray values, int i, TracedArray sums, Tracer t)
    {
        t.Enter("sum_from", [("i", i)]);
        sums.Pointer("i", i);
        int result;
        if (i == values.Length)
        {
            result = 0; // the base case: nothing is left to add
        }
        else
        {
            int first = values.Get(i);
            int rest = SumFrom(values, i + 1, sums, t);
            sums.Pointer("i", i);
            result = first + rest; // this addition had to wait for the call to return
        }
        sums.Set(i, result);
        t.Exit();
        return result;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.TryGetProperty("n", out JsonElement number))
        {
            int n = number.GetInt32();
            int answer = Factorial(n, t.Array("results", new int[n + 1]), t);
            t.Set("factorial", answer);
        }
        if (input.TryGetProperty("values", out JsonElement list))
        {
            TracedArray values = t.Array("values", list);
            int answer = SumFrom(values, 0, t.Array("sums", new int[values.Length + 1]), t);
            t.Set("sum", answer);
        }
    }
}
