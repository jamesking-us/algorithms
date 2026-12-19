// Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
// by passing messages along its edges. A message from i to j says, for each value of j, how well that value
// fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
// loop the same updates are simply repeated, and the answer is an approximation.
package beliefpropagation

import (
	"strconv"
	"strings"

	"algoviz"
)

// model has binary variables, each with its own evidence (a weight for 0 and for 1), and a table on
// every edge giving a weight to each pair of values of its two ends. The probability of a full
// assignment is proportional to the product of all those weights.
type model struct {
	graph    *algoviz.Graph
	evidence [][]float64
	count    int
	ends     [][2]int
	table    [][2][]float64 // table[e][value of first end][value of second end]
	source   []int
	target   []int
	message  [][]float64
	incoming [][]int // the messages that arrive at each variable
}

func newModel(evidenceList, edges algoviz.JSON, graph *algoviz.Graph) *model {
	md := &model{graph: graph}
	for _, pair := range evidenceList.Items() {
		md.evidence = append(md.evidence, pair.Floats())
	}
	md.count = len(md.evidence)
	list := edges.Items()
	md.ends = make([][2]int, len(list))
	md.table = make([][2][]float64, len(list))
	// Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
	md.source = make([]int, 2*len(list))
	md.target = make([]int, 2*len(list))
	for e, edge := range list {
		md.ends[e] = [2]int{edge.At(0).Int(), edge.At(1).Int()}
		md.table[e] = [2][]float64{edge.At(2).At(0).Floats(), edge.At(2).At(1).Floats()}
		md.source[2*e] = md.ends[e][0]
		md.target[2*e] = md.ends[e][1]
		md.source[2*e+1] = md.ends[e][1]
		md.target[2*e+1] = md.ends[e][0]
	}
	md.message = make([][]float64, len(md.source))
	for m := range md.message {
		md.message[m] = []float64{0.5, 0.5}
	}
	md.incoming = make([][]int, md.count)
	for m := range md.source {
		md.incoming[md.target[m]] = append(md.incoming[md.target[m]], m)
	}
	return md
}

func normalised(weights []float64) []float64 {
	total := weights[0] + weights[1]
	return []float64{weights[0] / total, weights[1] / total}
}

// twoPlaces writes a probability as text with two decimals, the same in every language.
func twoPlaces(p float64) string {
	hundredths := int(p*100.0 + 0.5)
	return strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths/10%10) + strconv.Itoa(hundredths%10)
}

// threePlaces rounds a probability to three decimals, for showing.
func threePlaces(p float64) float64 {
	return float64(int(p*1000.0+0.5)) / 1000.0
}

// cellText writes a probability as text with three decimals and no leading zero, short enough for a table cell.
func cellText(p float64) string {
	thousandths := int(p*1000.0 + 0.5)
	if thousandths >= 1000 {
		return "1"
	}
	return "." + strconv.Itoa(thousandths/100) + strconv.Itoa(thousandths/10%10) + strconv.Itoa(thousandths%10)
}

// compatibility is the edge's weight for the sender of message m having one value and the receiver another.
func (md *model) compatibility(m, fromValue, toValue int) float64 {
	weights := md.table[m/2]
	if m%2 == 0 {
		return weights[fromValue][toValue]
	}
	return weights[toValue][fromValue]
}

// computed works out message m from the messages given. For each value of the receiver: sum, over
// the sender's values, of the sender's evidence, times the edge's weight, times every message the
// sender has received except the one from the receiver.
func (md *model) computed(m int, messages [][]float64) []float64 {
	i := md.source[m]
	result := []float64{0.0, 0.0}
	for toValue := 0; toValue < 2; toValue++ {
		for fromValue := 0; fromValue < 2; fromValue++ {
			product := md.evidence[i][fromValue] * md.compatibility(m, fromValue, toValue)
			for _, other := range md.incoming[i] {
				if other != m^1 { // m ^ 1 is the message coming back along the same edge
					product *= messages[other][fromValue]
				}
			}
			result[toValue] += product
		}
	}
	return normalised(result)
}

// belief is a variable's marginal as the messages have it: its evidence times every incoming message.
func (md *model) belief(i int) []float64 {
	weights := []float64{md.evidence[i][0], md.evidence[i][1]}
	for _, m := range md.incoming[i] {
		weights[0] *= md.message[m][0]
		weights[1] *= md.message[m][1]
	}
	return normalised(weights)
}

// send computes one message from the current ones and shows it on its edge.
func (md *model) send(m int) {
	md.message[m] = md.computed(m, md.message)
	md.graph.LabelEdge(md.source[m], md.target[m], twoPlaces(md.message[m][1]))
}

func (md *model) showBeliefs() {
	for i := 0; i < md.count; i++ {
		md.graph.SetValue(i, threePlaces(md.belief(i)[1]))
	}
}

// isTree reports whether the graph is connected and has no loop: one edge fewer than it has variables.
func (md *model) isTree() bool {
	if len(md.ends) != md.count-1 {
		return false
	}
	reached := make([]bool, md.count)
	reached[0] = true
	stack := []int{0}
	for len(stack) > 0 {
		i := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		for _, m := range md.incoming[i] {
			if !reached[md.source[m]] {
				reached[md.source[m]] = true
				stack = append(stack, md.source[m])
			}
		}
	}
	for _, seen := range reached {
		if !seen {
			return false
		}
	}
	return true
}

// collect is the first sweep: every variable below i sends towards i, then i sends towards the root.
// `towards` is the message i sends upwards, or -1 at the root.
func (md *model) collect(i, towards int) {
	for _, m := range md.incoming[i] {
		if towards == -1 || m != towards^1 { // not the message from above
			md.collect(md.source[m], m)
		}
	}
	if towards != -1 {
		md.send(towards)
		md.graph.MarkEdge(md.source[towards], md.target[towards], "path")
	}
}

// distribute is the second sweep: i sends to every variable below it, and they pass it on downwards.
// `towards` is the message i sent upwards in the first sweep, or -1 at the root.
func (md *model) distribute(i, towards int) {
	for _, m := range md.incoming[i] {
		if towards == -1 || m != towards^1 {
			down := m ^ 1 // the answer to the message that came up this edge
			md.send(down)
			md.graph.MarkEdge(i, md.target[down], "path")
			md.distribute(md.target[down], m)
		}
	}
}

// exact is the true probability that each variable is 1, by adding up all 2^n assignments.
func (md *model) exact() []float64 {
	total := 0.0
	ones := make([]float64, md.count)
	for assignment := 0; assignment < 1<<md.count; assignment++ {
		weight := 1.0
		for i := 0; i < md.count; i++ {
			weight *= md.evidence[i][(assignment>>i)&1]
		}
		for e := range md.ends {
			weight *= md.table[e][(assignment>>md.ends[e][0])&1][(assignment>>md.ends[e][1])&1]
		}
		total += weight
		for i := 0; i < md.count; i++ {
			if (assignment>>i)&1 == 1 {
				ones[i] += weight
			}
		}
	}
	for i := 0; i < md.count; i++ {
		ones[i] = ones[i] / total
	}
	return ones
}

// loopy repeats the message update on every edge, all messages at once from the round before, until
// no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled.
func loopy(md *model, maxRounds int, tolerance float64, watch int, truth float64, t *algoviz.Tracer) int {
	chart := t.Plot("belief", []string{"loopy belief", "exact"}, "round",
		"P("+md.graph.Label(watch)+" = 1)")
	chart.Add("loopy belief", 0, md.belief(watch)[1])
	chart.Add("exact", 0, truth)
	for round := 1; round <= maxRounds; round++ {
		t.Set("round", round)
		fresh := make([][]float64, len(md.message))
		for m := range fresh {
			fresh[m] = md.computed(m, md.message)
		}
		change := 0.0
		for m := range fresh {
			moved := fresh[m][1] - md.message[m][1]
			if moved < 0.0 {
				moved = -moved
			}
			if moved > change {
				change = moved
			}
			text := twoPlaces(fresh[m][1])
			if round == 1 || text != twoPlaces(md.message[m][1]) {
				md.graph.LabelEdge(md.source[m], md.target[m], text)
			}
		}
		md.message = fresh
		md.showBeliefs()
		chart.Add("loopy belief", float64(round), md.belief(watch)[1])
		chart.Add("exact", float64(round), truth)
		if change < tolerance {
			return round
		}
	}
	return -1
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Message sent")
	t.Legend("done", "Agrees with the exact answer")
	t.Legend("target", "Differs from the exact answer")
	var names []string
	var nodes []string
	for _, variable := range input.Get("variables").Items() {
		names = append(names, variable.Get("label").Str())
		nodes = append(nodes, "{\"label\": \""+variable.Get("label").Str()+"\", \"x\": "+number(variable.Get("x").Float())+
			", \"y\": "+number(variable.Get("y").Float())+"}")
	}
	var arcs []string
	for _, edge := range input.Get("edges").Items() {
		arcs = append(arcs, "["+strconv.Itoa(edge.At(0).Int())+", "+strconv.Itoa(edge.At(1).Int())+"]")
		arcs = append(arcs, "["+strconv.Itoa(edge.At(1).Int())+", "+strconv.Itoa(edge.At(0).Int())+"]")
	}
	graph := t.Graph("model", algoviz.MustParseJSON("{\"directed\": true, \"nodes\": ["+strings.Join(nodes, ", ")+
		"], \"edges\": ["+strings.Join(arcs, ", ")+"]}"))
	md := newModel(input.Get("evidence"), input.Get("edges"), graph)
	marginals := t.Table("marginals", names, []string{"evidence", "belief", "exact"})
	for i := 0; i < md.count; i++ {
		marginals.SetText(i, 0, cellText(normalised(md.evidence[i])[1]))
	}
	truth := md.exact()
	var summary string
	if md.isTree() {
		t.Note("The graph is a tree. First sweep: every variable sends towards " + names[0] + ", leaves first")
		md.collect(0, -1)
		t.Note("Second sweep: " + names[0] + " sends back out, and each variable passes it on")
		md.distribute(0, -1)
		md.showBeliefs()
		summary = "Two sweeps, one message each way on every edge"
	} else {
		t.Note("The graph has a loop, so no order of sending finishes the job. Every edge starts with " +
			"0.50 each way and all messages are updated together, round after round")
		maxRounds := input.Get("max_rounds").Int()
		watch := input.Get("watch").Int()
		rounds := loopy(md, maxRounds, input.Get("tolerance").Float(), watch, truth[watch], t)
		if rounds != -1 {
			summary = "The messages settled after " + strconv.Itoa(rounds) + " rounds"
		} else {
			summary = "The messages were still moving after " + strconv.Itoa(maxRounds) + " rounds"
		}
	}
	worst := 0.0
	for i := 0; i < md.count; i++ {
		belief := md.belief(i)[1]
		marginals.SetText(i, 1, cellText(belief))
		marginals.SetText(i, 2, cellText(truth[i]))
		gap := truth[i] - belief
		if belief > truth[i] {
			gap = belief - truth[i]
		}
		if gap < 0.0005 {
			marginals.Mark(i, 1, "done")
		} else {
			marginals.Mark(i, 1, "target")
		}
		if gap > worst {
			worst = gap
		}
	}
	assignments := 1 << md.count
	if worst < 0.0005 {
		t.Note(summary + ". Every belief equals the marginal found by adding up all " + strconv.Itoa(assignments) + " assignments")
	} else if worst < 0.01 {
		t.Note(summary + ". Every belief is within 0.01 of the marginal found by adding up all " + strconv.Itoa(assignments) +
			" assignments: close, but not exact")
	} else {
		t.Note(summary + ". The beliefs are off by up to " + twoPlaces(worst) + " from the marginals found by " +
			"adding up all " + strconv.Itoa(assignments) + " assignments")
	}
}
