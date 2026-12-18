// Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//
// An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
// each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
// reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
// A node used twice receives two contributions, and they add.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ReverseModeAutodiff
{
    /// <summary>Each node's operands: the nodes with an edge into it, in input order.</summary>
    public static List<int>[] OperandLists(TracedGraph graph)
    {
        var operands = new List<int>[graph.Size];
        for (int node = 0; node < graph.Size; node++)
        {
            operands[node] = [];
        }
        foreach (var (u, v, _) in graph.Edges)
        {
            operands[v].Add(u);
        }
        return operands;
    }

    /// <summary>The value of one operation.</summary>
    public static double Evaluate(string op, double[] args)
    {
        switch (op)
        {
            case "add":
                double total = 0.0;
                foreach (double a in args)
                {
                    total += a;
                }
                return total;
            case "mul":
                double product = 1.0;
                foreach (double a in args)
                {
                    product *= a;
                }
                return product;
            case "tanh":
                return Fmath.Tanh(args[0]);
            default:
                return Fmath.Exp(args[0]);
        }
    }

    /// <summary>How fast one operation's result changes with its k-th operand, the others held still.</summary>
    public static double LocalSlope(string op, double[] args, double value, int k)
    {
        switch (op)
        {
            case "add":
                return 1.0;
            case "mul":
                double product = 1.0; // the product of all the other operands
                for (int j = 0; j < args.Length; j++)
                {
                    if (j != k)
                    {
                        product *= args[j];
                    }
                }
                return product;
            case "tanh":
                return 1.0 - value * value;
            default:
                return value; // exp is its own slope
        }
    }

    /// <summary>The node as a formula, such as "q = x + y".</summary>
    private static string Describe(TracedGraph graph, string op, int node, List<int> operands)
    {
        string result = graph.Label(node);
        if (op == "add" || op == "mul")
        {
            string sign = op == "add" ? " + " : " * ";
            return result + " = " + string.Join(sign, operands.Select(graph.Label));
        }
        return result + " = " + op + "(" + graph.Label(operands[0]) + ")";
    }

    private static double[] Gather(double[] values, List<int> operands) => operands.Select(u => values[u]).ToArray();

    /// <summary>Fill in every node's value. The nodes are listed in an order in which operands come first.</summary>
    private static double[] Forward(TracedGraph graph, string[] ops, List<int>[] operands, double[] inputs, Tracer t)
    {
        double[] values = new double[graph.Size];
        int nextInput = 0;
        for (int node = 0; node < graph.Size; node++)
        {
            graph.MarkNode(node, "active");
            if (ops[node] == "input")
            {
                values[node] = inputs[nextInput];
                nextInput++;
            }
            else
            {
                t.Note(Describe(graph, ops[node], node, operands[node]));
                foreach (int u in operands[node])
                {
                    graph.Inspect(u, node);
                }
                values[node] = Evaluate(ops[node], Gather(values, operands[node]));
            }
            graph.SetValue(node, values[node]);
            graph.MarkNode(node, "done");
        }
        return values;
    }

    /// <summary>A number with at most three decimals, written out by hand so every language prints the same text.</summary>
    public static string Brief(double x)
    {
        long scaled = (long)((x >= 0.0 ? x : -x) * 1000.0 + 0.5);
        if (scaled == 0)
        {
            return "0";
        }
        string text = (scaled / 1000).ToString();
        long fraction = scaled % 1000;
        if (fraction > 0)
        {
            text += "." + (1000 + fraction).ToString()[1..].TrimEnd('0');
        }
        return x < 0.0 ? "-" + text : text;
    }

    /// <summary>The derivative of the last node with respect to every node, in one sweep from the output back.</summary>
    private static double[] Backward(TracedGraph graph, string[] ops, List<int>[] operands, double[] values)
    {
        double[] gradients = new double[graph.Size];
        bool[] reached = new bool[graph.Size];
        int output = graph.Size - 1;
        gradients[output] = 1.0; // the output changes one for one with itself
        reached[output] = true;
        graph.SetValue(output, 1.0);
        for (int node = output; node >= 0; node--)
        {
            // Every node that uses this one has already been handled, so its gradient is complete.
            graph.MarkNode(node, "active");
            if (!reached[node])
            {
                graph.SetValue(node, 0.0); // the output does not depend on this node at all
            }
            double[] args = Gather(values, operands[node]);
            for (int k = 0; k < operands[node].Count; k++)
            {
                int u = operands[node][k];
                double slope = LocalSlope(ops[node], args, values[node], k);
                graph.LabelEdge(u, node, Brief(slope));
                gradients[u] += gradients[node] * slope;
                graph.SetValue(u, gradients[u]);
                if (!reached[u])
                {
                    graph.MarkNode(u, "frontier");
                    reached[u] = true;
                }
            }
            graph.MarkNode(node, "done");
        }
        return gradients;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string[] ops = input.GetProperty("ops").EnumerateArray().Select(op => op.GetString()!).ToArray();
        double[] inputs = input.GetProperty("inputs").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        t.Legend("frontier", "Gradient still collecting");
        TracedGraph valueGraph = t.Graph("values", input.GetProperty("graph"));
        List<int>[] operands = OperandLists(valueGraph);
        double[] values = Forward(valueGraph, ops, operands, inputs, t);
        t.Set("output", values[^1]);

        t.Note("Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge");
        TracedGraph gradientGraph = t.Graph("gradients", input.GetProperty("graph"));
        double[] gradients = Backward(gradientGraph, ops, operands, values);
        int output = gradientGraph.Size - 1;
        for (int node = 0; node < gradientGraph.Size; node++)
        {
            if (ops[node] == "input")
            {
                t.Set("d" + gradientGraph.Label(output) + "/d" + gradientGraph.Label(node), gradients[node]);
            }
        }
    }
}
