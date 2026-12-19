// Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//
// An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
// each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
// reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
// A node used twice receives two contributions, and they add.
package reversemodeautodiff

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// operandLists gives each node's operands: the nodes with an edge into it, in input order.
func operandLists(graph *algoviz.Graph) [][]int {
	operands := make([][]int, graph.Size())
	for _, edge := range graph.Edges() {
		operands[edge.V] = append(operands[edge.V], edge.U)
	}
	return operands
}

// evaluate is the value of one operation.
func evaluate(op string, args []float64) float64 {
	switch op {
	case "add":
		total := 0.0
		for _, a := range args {
			total += a
		}
		return total
	case "mul":
		product := 1.0
		for _, a := range args {
			product *= a
		}
		return product
	case "tanh":
		return fmath.Tanh(args[0])
	default:
		return fmath.Exp(args[0])
	}
}

// localSlope is how fast one operation's result changes with its k-th operand, the others held still.
func localSlope(op string, args []float64, value float64, k int) float64 {
	switch op {
	case "add":
		return 1.0
	case "mul":
		product := 1.0 // the product of all the other operands
		for j := range args {
			if j != k {
				product *= args[j]
			}
		}
		return product
	case "tanh":
		return 1.0 - value*value
	default:
		return value // exp is its own slope
	}
}

// describe writes the node as a formula, such as "q = x + y".
func describe(graph *algoviz.Graph, op string, node int, operands []int) string {
	var text strings.Builder
	text.WriteString(graph.Label(node) + " = ")
	if op == "add" || op == "mul" {
		for k := range operands {
			if k > 0 {
				if op == "add" {
					text.WriteString(" + ")
				} else {
					text.WriteString(" * ")
				}
			}
			text.WriteString(graph.Label(operands[k]))
		}
		return text.String()
	}
	text.WriteString(op + "(" + graph.Label(operands[0]) + ")")
	return text.String()
}

func gather(values []float64, operands []int) []float64 {
	args := make([]float64, len(operands))
	for k := range args {
		args[k] = values[operands[k]]
	}
	return args
}

// forward fills in every node's value. The nodes are listed in an order in which operands come first.
func forward(graph *algoviz.Graph, ops []string, operands [][]int, inputs []float64, t *algoviz.Tracer) []float64 {
	values := make([]float64, graph.Size())
	nextInput := 0
	for node := 0; node < graph.Size(); node++ {
		graph.MarkNode(node, "active")
		if ops[node] == "input" {
			values[node] = inputs[nextInput]
			nextInput++
		} else {
			t.Note(describe(graph, ops[node], node, operands[node]))
			for _, u := range operands[node] {
				graph.Inspect(u, node)
			}
			values[node] = evaluate(ops[node], gather(values, operands[node]))
		}
		graph.SetValue(node, values[node])
		graph.MarkNode(node, "done")
	}
	return values
}

// brief writes a number with at most three decimals, by hand so every language prints the same text.
func brief(x float64) string {
	magnitude := x
	if x < 0.0 {
		magnitude = -x
	}
	scaled := int64(magnitude*1000.0 + 0.5)
	if scaled == 0 {
		return "0"
	}
	text := strconv.FormatInt(scaled/1000, 10)
	fraction := scaled % 1000
	if fraction > 0 {
		digits := strconv.FormatInt(1000+fraction, 10)[1:]
		digits = strings.TrimRight(digits, "0")
		text += "." + digits
	}
	if x < 0.0 {
		return "-" + text
	}
	return text
}

// backward finds the derivative of the last node with respect to every node, in one sweep from the output back.
func backward(graph *algoviz.Graph, ops []string, operands [][]int, values []float64) []float64 {
	gradients := make([]float64, graph.Size())
	reached := make([]bool, graph.Size())
	output := graph.Size() - 1
	gradients[output] = 1.0 // the output changes one for one with itself
	reached[output] = true
	graph.SetValue(output, 1.0)
	for node := output; node >= 0; node-- {
		// Every node that uses this one has already been handled, so its gradient is complete.
		graph.MarkNode(node, "active")
		if !reached[node] {
			graph.SetValue(node, 0.0) // the output does not depend on this node at all
		}
		args := gather(values, operands[node])
		for k := range args {
			u := operands[node][k]
			slope := localSlope(ops[node], args, values[node], k)
			graph.LabelEdge(u, node, brief(slope))
			gradients[u] += gradients[node] * slope
			graph.SetValue(u, gradients[u])
			if !reached[u] {
				graph.MarkNode(u, "frontier")
				reached[u] = true
			}
		}
		graph.MarkNode(node, "done")
	}
	return gradients
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	ops := input.Get("ops").Strs()
	inputs := input.Get("inputs").Floats()
	t.Legend("frontier", "Gradient still collecting")
	valueGraph := t.Graph("values", input.Get("graph"))
	operands := operandLists(valueGraph)
	values := forward(valueGraph, ops, operands, inputs, t)
	t.Set("output", values[len(values)-1])

	t.Note("Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge")
	gradientGraph := t.Graph("gradients", input.Get("graph"))
	gradients := backward(gradientGraph, ops, operands, values)
	output := gradientGraph.Size() - 1
	for node := 0; node < gradientGraph.Size(); node++ {
		if ops[node] == "input" {
			t.Set("d"+gradientGraph.Label(output)+"/d"+gradientGraph.Label(node), gradients[node])
		}
	}
}
