// Ackermann function: a total, computable function that grows faster than any primitive recursive one.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is.</summary>
public sealed class AckermannFunction(TracedGrid values, TracedPlot depth, Tracer t)
{
    private int _calls;

    public int A(int m, int n, int level)
    {
        t.Enter("A", [("m", m), ("n", n)]);
        _calls++;
        t.Set("calls", _calls);
        depth.Add("stack depth", _calls, level);
        int result;
        if (m == 0)
        {
            result = n + 1;
        }
        else if (n == 0)
        {
            result = A(m - 1, 1, level + 1);
        }
        else
        {
            int inner = A(m, n - 1, level + 1); // the inner call must finish before the outer can start
            result = A(m - 1, inner, level + 1);
        }
        values.Set(m, n, result); // values[m][n] = A(m, n), written each time a call returns it
        t.Exit();
        return result;
    }

    /// <summary>A(m, n), untraced, keeping in widest the largest second argument of any call. It sizes the table.</summary>
    public static int WidestN(int m, int n, ref int widest)
    {
        widest = Math.Max(widest, n);
        if (m == 0) return n + 1;
        if (n == 0) return WidestN(m - 1, 1, ref widest);
        int inner = WidestN(m, n - 1, ref widest);
        return WidestN(m - 1, inner, ref widest);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int m = input.GetProperty("m").GetInt32();
        int n = input.GetProperty("n").GetInt32();
        int widest = 0;
        WidestN(m, n, ref widest);
        var rows = Enumerable.Range(0, m + 1).Select(r => $"m={r}").ToList();
        var cols = Enumerable.Range(0, widest + 1).Select(c => c.ToString()).ToList();
        TracedGrid values = t.Table("values", rows, cols);
        TracedPlot depth = t.Plot("depth", ["stack depth"], "call", "depth");
        var ackermann = new AckermannFunction(values, depth, t);
        int result = ackermann.A(m, n, 1);
        values.Mark(m, n, "done");
        t.Set("A", result);
    }
}
