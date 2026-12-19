// Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//
// The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
// component at a time, the corrupted run is repeated with that component's activation overwritten by its
// value from the clean run. How far the output moves back towards the clean output is that component's
// share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
package activationpatching

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// network is a feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's
// activation into v.
//
// Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every
// other node adds up what its edges bring and applies ReLU, except the last node, the output, which
// only adds.
type network struct {
	size     int
	incoming [][]algoviz.Edge
	inputs   []int
	output   int
}

func newNetwork(graph *algoviz.Graph) *network {
	n := &network{size: graph.Size()}
	n.incoming = make([][]algoviz.Edge, n.size)
	for _, edge := range graph.Edges() {
		n.incoming[edge.V] = append(n.incoming[edge.V], edge)
	}
	for v := 0; v < n.size; v++ {
		if len(n.incoming[v]) == 0 {
			n.inputs = append(n.inputs, v)
		}
	}
	n.output = n.size - 1
	return n
}

// components are the units that can be patched: everything between the inputs and the output.
func (n *network) components() []int {
	var units []int
	for v := 0; v < n.size; v++ {
		if len(n.incoming[v]) > 0 && v != n.output {
			units = append(units, v)
		}
	}
	return units
}

// run gives every node's activation for the given input values. A patched node takes the given value instead.
func (n *network) run(values []float64, patch map[int]float64) []float64 {
	activation := make([]float64, n.size)
	for k := range n.inputs {
		activation[n.inputs[k]] = values[k]
	}
	for v := 0; v < n.size; v++ {
		if patched, ok := patch[v]; ok {
			activation[v] = patched
		} else if len(n.incoming[v]) > 0 {
			total := 0.0
			for _, edge := range n.incoming[v] {
				total += edge.Weight * activation[edge.U]
			}
			if v == n.output || total > 0.0 {
				activation[v] = total
			} else {
				activation[v] = 0.0
			}
		}
	}
	return activation
}

// screen remembers the value shown beside each node, if any.
type screen struct {
	value []float64
	set   []bool
}

// showForward shows a run node by node: each node's incoming edges light up, then its activation appears.
func showForward(n *network, graph *algoviz.Graph, shown *screen, activation []float64) {
	for v := 0; v < n.size; v++ {
		for _, edge := range n.incoming[v] {
			graph.Inspect(edge.U, v)
		}
		graph.SetValue(v, activation[v])
		shown.value[v] = activation[v]
		shown.set[v] = true
	}
}

// display puts a run's activations beside the nodes, touching only those that differ from what is on screen.
func display(graph *algoviz.Graph, shown *screen, activation []float64) {
	for v := range activation {
		if !shown.set[v] || shown.value[v] != activation[v] {
			graph.SetValue(v, activation[v])
			shown.value[v] = activation[v]
			shown.set[v] = true
		}
	}
}

// percent writes a share as a whole percentage, rounded half away from zero.
func percent(share float64) int {
	scaled := share * 100.0
	if scaled >= 0.0 {
		return int(scaled + 0.5)
	}
	return -int(-scaled + 0.5)
}

// patchAndMeasure re-runs the corrupted input with these units held at their clean values and records the share restored.
func patchAndMeasure(n *network, graph *algoviz.Graph, table *algoviz.Grid, row int,
	units []int, clean, corrupted, corruptedInput []float64, shown *screen) int {
	patch := map[int]float64{}
	for _, v := range units {
		graph.MarkNode(v, "pivot")
		patch[v] = clean[v]
	}
	patched := n.run(corruptedInput, patch)
	display(graph, shown, patched)
	out := n.output
	table.SetReal(row, 2, patched[out])
	restored := percent((patched[out] - corrupted[out]) / (clean[out] - corrupted[out]))
	table.Set(row, 3, restored)
	for _, v := range units {
		graph.MarkNode(v, "idle")
	}
	display(graph, shown, corrupted)
	return restored
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	graph := t.Graph("network", input.Get("network"))
	n := newNetwork(graph)
	t.Legend("pivot", "Patched")
	components := n.components()
	var groups [][]int
	for _, group := range input.Get("together").Items() {
		groups = append(groups, group.Ints())
	}
	var rows []string
	for _, v := range components {
		rows = append(rows, graph.Label(v))
	}
	for _, group := range groups {
		var labels []string
		for _, v := range group {
			labels = append(labels, graph.Label(v))
		}
		rows = append(rows, strings.Join(labels, "+"))
	}
	table := t.Table("patching", rows, []string{"clean", "corrupted", "output", "restored %"})
	shown := &screen{value: make([]float64, n.size), set: make([]bool, n.size)}
	out := n.output

	clean := n.run(input.Get("clean").Floats(), nil)
	showForward(n, graph, shown, clean)
	for k := range components {
		table.SetReal(k, 0, clean[components[k]])
	}
	t.Set("clean output", clean[out])

	t.Note("The corrupted input: only the activations that change are rewritten")
	corruptedInput := input.Get("corrupted").Floats()
	corrupted := n.run(corruptedInput, nil)
	display(graph, shown, corrupted)
	for k := range components {
		table.SetReal(k, 1, corrupted[components[k]])
	}
	t.Set("corrupted output", corrupted[out])
	if clean[out] == corrupted[out] {
		t.Note("Both inputs give the same output: there is no difference for a patch to restore")
		return
	}

	var single []int
	for k := range components {
		single = append(single, patchAndMeasure(n, graph, table, k, []int{components[k]}, clean, corrupted,
			corruptedInput, shown))
	}
	best := 0
	for k := range components {
		if single[k] > single[best] {
			best = k
		}
	}
	if len(components) > 0 {
		t.Note("Patching " + rows[best] + " alone restores " + strconv.Itoa(single[best]) + "% of the clean output")
	}
	for k := range groups {
		row := len(components) + k
		together := patchAndMeasure(n, graph, table, row, groups[k], clean, corrupted, corruptedInput,
			shown)
		apart := 0
		for _, v := range groups[k] {
			apart += single[slices.Index(components, v)]
		}
		t.Note("Patched together, " + rows[row] + " restore " + strconv.Itoa(together) + "%; their single patches add up to " +
			strconv.Itoa(apart) + "%")
	}
}
