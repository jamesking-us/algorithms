// Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//
// One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
// with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
// rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
// labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
package graphneuralnetwork

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// layer holds the three numbers every node uses: for its own state, for the mean of its neighbours, and a bias.
type layer struct {
	own, neighbours, bias float64
}

func (l layer) update(state, message float64) float64 {
	return fmath.Tanh(l.own*state + l.neighbours*message + l.bias)
}

// neighbourLists gives each node's neighbours, in input order, for the rounds that are not shown edge by edge.
func neighbourLists(graph *algoviz.Graph) [][]int {
	lists := make([][]int, graph.Size())
	for _, edge := range graph.Edges() {
		lists[edge.U] = append(lists[edge.U], edge.V)
		lists[edge.V] = append(lists[edge.V], edge.U)
	}
	return lists
}

// messageRound is one round. Every node reads the states of the round before; none sees a neighbour's new state.
func messageRound(graph *algoviz.Graph, adjacent [][]int, l layer, states []float64, detailed bool) []float64 {
	fresh := make([]float64, graph.Size())
	for v := 0; v < graph.Size(); v++ {
		total := 0.0
		if detailed {
			for u := range graph.Neighbors(v) {
				total += states[u]
			}
		} else {
			for _, u := range adjacent[v] {
				total += states[u]
			}
		}
		count := len(adjacent[v])
		message := 0.0
		if count > 0 {
			message = total / float64(count)
		}
		fresh[v] = l.update(states[v], message)
	}
	return fresh
}

// readOut is the class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call.
func readOut(state, margin float64) int {
	if state > margin {
		return 0
	}
	if state < -margin {
		return 1
	}
	return -1
}

// show writes every node's state beside it and colours the node by what the readout would say now.
func show(graph *algoviz.Graph, states []float64, shown []int, margin float64) {
	for v := 0; v < graph.Size(); v++ {
		graph.SetValue(v, states[v])
		label := readOut(states[v], margin)
		if label != shown[v] {
			switch label {
			case 0:
				graph.MarkNode(v, "done")
			case 1:
				graph.MarkNode(v, "target")
			default:
				graph.MarkNode(v, "idle")
			}
			shown[v] = label
		}
	}
}

// spread is the smallest and the largest state.
func spread(states []float64) (float64, float64) {
	low := states[0]
	high := states[0]
	for _, s := range states {
		if s < low {
			low = s
		}
		if s > high {
			high = s
		}
	}
	return low, high
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	graph := t.Graph("graph", input.Get("graph"))
	weights := input.Get("weights")
	l := layer{weights.Get("self").Float(), weights.Get("neighbours").Float(), weights.Get("bias").Float()}
	margin := input.Get("margin").Float()
	states := input.Get("features").Floats()
	truth := input.Get("truth").Ints()
	adjacent := neighbourLists(graph)
	t.Legend("done", "Class A")
	t.Legend("target", "Class B")
	chart := t.Plot("states", []string{"largest", "smallest"}, "round", "state")

	shown := make([]int, graph.Size())
	for v := range shown {
		shown[v] = -1
	}
	t.Set("round", 0)
	show(graph, states, shown, margin)
	low, high := spread(states)
	chart.Add("largest", 0, high)
	chart.Add("smallest", 0, low)

	rounds := input.Get("rounds").Int()
	detail := input.Get("detail").Int()
	for r := 1; r <= rounds; r++ {
		t.Set("round", r)
		states = messageRound(graph, adjacent, l, states, r <= detail)
		if r == detail && rounds > detail {
			t.Note("Later rounds repeat exactly these steps: from here on only the new states are shown")
		}
		show(graph, states, shown, margin)
		low, high = spread(states)
		chart.Add("largest", float64(r), high)
		chart.Add("smallest", float64(r), low)
		t.Set("spread", high-low)
	}

	correct := 0
	undecided := 0
	for v := 0; v < graph.Size(); v++ {
		label := readOut(states[v], margin)
		switch label {
		case -1:
			undecided++
		case truth[v]:
			correct++
		}
	}
	t.Set("correct", correct)
	t.Set("undecided", undecided)
	wrong := graph.Size() - correct - undecided
	if undecided > 0 {
		t.Note("After " + strconv.Itoa(rounds) + " rounds " + strconv.Itoa(undecided) +
			" nodes are still undecided: nothing has reached them, or it has faded")
	} else if wrong > 0 {
		t.Note("After " + strconv.Itoa(rounds) + " rounds the states are nearly equal and " + strconv.Itoa(wrong) +
			" nodes carry the other community's label")
	} else {
		t.Note("After " + strconv.Itoa(rounds) + " rounds every node carries its own community's label")
	}
}
