// Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//
// An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
// each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
// reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
// A node used twice receives two contributions, and they add.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ReverseModeAutodiff {
    private ReverseModeAutodiff() {}

    /** Each node's operands: the nodes with an edge into it, in input order. */
    static List<List<Integer>> operandLists(TracedGraph graph) {
        List<List<Integer>> operands = new ArrayList<>();
        for (int node = 0; node < graph.size(); node++) {
            operands.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : graph.edges()) {
            operands.get(edge.v()).add(edge.u());
        }
        return operands;
    }

    /** The value of one operation. */
    static double evaluate(String op, double[] args) {
        switch (op) {
            case "add": {
                double total = 0.0;
                for (double a : args) {
                    total += a;
                }
                return total;
            }
            case "mul": {
                double product = 1.0;
                for (double a : args) {
                    product *= a;
                }
                return product;
            }
            case "tanh":
                return Fmath.tanh(args[0]);
            default:
                return Fmath.exp(args[0]);
        }
    }

    /** How fast one operation's result changes with its k-th operand, the others held still. */
    static double localSlope(String op, double[] args, double value, int k) {
        switch (op) {
            case "add":
                return 1.0;
            case "mul": {
                double product = 1.0; // the product of all the other operands
                for (int j = 0; j < args.length; j++) {
                    if (j != k) {
                        product *= args[j];
                    }
                }
                return product;
            }
            case "tanh":
                return 1.0 - value * value;
            default:
                return value; // exp is its own slope
        }
    }

    /** The node as a formula, such as "q = x + y". */
    private static String describe(TracedGraph graph, String op, int node, List<Integer> operands) {
        StringBuilder text = new StringBuilder(graph.label(node)).append(" = ");
        if (op.equals("add") || op.equals("mul")) {
            for (int k = 0; k < operands.size(); k++) {
                if (k > 0) {
                    text.append(op.equals("add") ? " + " : " * ");
                }
                text.append(graph.label(operands.get(k)));
            }
            return text.toString();
        }
        return text.append(op).append("(").append(graph.label(operands.get(0))).append(")").toString();
    }

    private static double[] gather(double[] values, List<Integer> operands) {
        double[] args = new double[operands.size()];
        for (int k = 0; k < args.length; k++) {
            args[k] = values[operands.get(k)];
        }
        return args;
    }

    /** Fill in every node's value. The nodes are listed in an order in which operands come first. */
    private static double[] forward(TracedGraph graph, List<String> ops, List<List<Integer>> operands, double[] inputs,
            Tracer t) {
        double[] values = new double[graph.size()];
        int nextInput = 0;
        for (int node = 0; node < graph.size(); node++) {
            graph.markNode(node, "active");
            if (ops.get(node).equals("input")) {
                values[node] = inputs[nextInput];
                nextInput++;
            } else {
                t.note(describe(graph, ops.get(node), node, operands.get(node)));
                for (int u : operands.get(node)) {
                    graph.inspect(u, node);
                }
                values[node] = evaluate(ops.get(node), gather(values, operands.get(node)));
            }
            graph.setValue(node, values[node]);
            graph.markNode(node, "done");
        }
        return values;
    }

    /** A number with at most three decimals, written out by hand so every language prints the same text. */
    static String brief(double x) {
        long scaled = (long) ((x >= 0.0 ? x : -x) * 1000.0 + 0.5);
        if (scaled == 0) {
            return "0";
        }
        String text = Long.toString(scaled / 1000);
        long fraction = scaled % 1000;
        if (fraction > 0) {
            String digits = Long.toString(1000 + fraction).substring(1);
            while (digits.endsWith("0")) {
                digits = digits.substring(0, digits.length() - 1);
            }
            text += "." + digits;
        }
        return x < 0.0 ? "-" + text : text;
    }

    /** The derivative of the last node with respect to every node, in one sweep from the output back. */
    private static double[] backward(TracedGraph graph, List<String> ops, List<List<Integer>> operands, double[] values) {
        double[] gradients = new double[graph.size()];
        boolean[] reached = new boolean[graph.size()];
        int output = graph.size() - 1;
        gradients[output] = 1.0; // the output changes one for one with itself
        reached[output] = true;
        graph.setValue(output, 1.0);
        for (int node = output; node >= 0; node--) {
            // Every node that uses this one has already been handled, so its gradient is complete.
            graph.markNode(node, "active");
            if (!reached[node]) {
                graph.setValue(node, 0.0); // the output does not depend on this node at all
            }
            double[] args = gather(values, operands.get(node));
            for (int k = 0; k < args.length; k++) {
                int u = operands.get(node).get(k);
                double slope = localSlope(ops.get(node), args, values[node], k);
                graph.labelEdge(u, node, brief(slope));
                gradients[u] += gradients[node] * slope;
                graph.setValue(u, gradients[u]);
                if (!reached[u]) {
                    graph.markNode(u, "frontier");
                    reached[u] = true;
                }
            }
            graph.markNode(node, "done");
        }
        return gradients;
    }

    public static void run(Json input, Tracer t) {
        List<String> ops = new ArrayList<>();
        for (Json op : input.get("ops").asList()) {
            ops.add(op.asString());
        }
        List<Json> given = input.get("inputs").asList();
        double[] inputs = new double[given.size()];
        for (int k = 0; k < inputs.length; k++) {
            inputs[k] = given.get(k).asDouble();
        }
        t.legend("frontier", "Gradient still collecting");
        TracedGraph valueGraph = t.graph("values", input.get("graph"));
        List<List<Integer>> operands = operandLists(valueGraph);
        double[] values = forward(valueGraph, ops, operands, inputs, t);
        t.set("output", values[values.length - 1]);

        t.note("Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge");
        TracedGraph gradientGraph = t.graph("gradients", input.get("graph"));
        double[] gradients = backward(gradientGraph, ops, operands, values);
        int output = gradientGraph.size() - 1;
        for (int node = 0; node < gradientGraph.size(); node++) {
            if (ops.get(node).equals("input")) {
                t.set("d" + gradientGraph.label(output) + "/d" + gradientGraph.label(node), gradients[node]);
            }
        }
    }
}
