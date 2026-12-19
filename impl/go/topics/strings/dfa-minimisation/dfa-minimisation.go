// DFA minimisation by Moore's partition refinement: split the states into blocks until no letter
// can tell two states of a block apart.
package dfaminimisation

import (
	"fmt"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// arrow is an arrow and its letters.
type arrow struct {
	u, v    int
	letters string
}

// addLetter adds a letter to the arrow u → v, or a new arrow; arrows keep the order in which they
// first appear.
func addLetter(arrows *[]arrow, u, v int, letter byte) {
	for k := range *arrows {
		a := &(*arrows)[k]
		if a.u == u && a.v == v {
			a.letters += string(letter)
			return
		}
	}
	*arrows = append(*arrows, arrow{u, v, string(letter)})
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// drawing is a directed graph in the standard shape. Arrows from a state to itself go in its label
// instead, since the drawing cannot show them.
func drawing(labels []string, places [][2]float64, arrows []arrow) algoviz.JSON {
	var nodes []string
	for s := 0; s < len(labels); s++ {
		loop := ""
		for _, a := range arrows {
			if a.u == s && a.v == s {
				loop = a.letters
			}
		}
		label := labels[s]
		if loop != "" {
			label += " ↺" + loop
		}
		nodes = append(nodes, "{\"label\": \""+label+"\", \"x\": "+number(places[s][0])+", \"y\": "+number(places[s][1])+"}")
	}
	var edges []string
	for _, a := range arrows {
		if a.u != a.v {
			edges = append(edges, "["+strconv.Itoa(a.u)+", "+strconv.Itoa(a.v)+"]")
		}
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

func labelArrows(graph *algoviz.Graph, arrows []arrow) {
	for _, a := range arrows {
		if a.u != a.v {
			var shown []string
			for k := 0; k < len(a.letters); k++ {
				shown = append(shown, a.letters[k:k+1])
			}
			graph.LabelEdge(a.u, a.v, strings.Join(shown, ","))
		}
	}
}

// minimiser holds a complete DFA: from every state, one transition on every letter. State 0 is the
// start.
type minimiser struct {
	t         *algoviz.Tracer
	places    [][2]float64
	accepting []bool
	alphabet  []byte
	delta     [][]int // delta[s][c]: where letter c leads from s
	graph     *algoviz.Graph
	table     *algoviz.Grid
	reachable []int
}

func newMinimiser(input algoviz.JSON, t *algoviz.Tracer) *minimiser {
	m := &minimiser{t: t}
	for _, place := range input.Get("nodes").Items() {
		m.places = append(m.places, [2]float64{place.At(0).Float(), place.At(1).Float()})
	}
	n := len(m.places)
	m.accepting = make([]bool, n)
	for _, s := range input.Get("accept").Ints() {
		m.accepting[s] = true
	}
	edges := input.Get("edges").Items()
	var seen []byte
	for _, edge := range edges {
		seen = append(seen, edge.At(2).Str()...)
	}
	slices.Sort(seen)
	m.alphabet = slices.Compact(seen)
	m.delta = make([][]int, n)
	for s := range m.delta {
		m.delta[s] = make([]int, len(m.alphabet))
	}
	var arrows []arrow
	for _, edge := range edges {
		u := edge.At(0).Int()
		v := edge.At(1).Int()
		letters := edge.At(2).Str()
		for k := 0; k < len(letters); k++ {
			addLetter(&arrows, u, v, letters[k])
			m.delta[u][slices.Index(m.alphabet, letters[k])] = v
		}
	}
	var labels []string
	for s := 0; s < n; s++ {
		labels = append(labels, strconv.Itoa(s))
	}
	m.graph = t.Graph("dfa", drawing(labels, m.places, arrows))
	labelArrows(m.graph, arrows)
	for s := 0; s < n; s++ {
		if m.accepting[s] {
			m.graph.MarkNode(s, "target")
		}
	}
	columns := []string{"block"}
	for _, c := range m.alphabet {
		columns = append(columns, string(c))
	}
	m.table = t.Table("blocks", labels, columns)
	return m
}

// findReachable: only states that some input can reach matter, so walk the transitions from the
// start.
func (m *minimiser) findReachable() {
	n := len(m.delta)
	seen := make([]bool, n)
	seen[0] = true
	m.reachable = append(m.reachable, 0)
	for head := 0; head < len(m.reachable); head++ {
		s := m.reachable[head]
		for c := 0; c < len(m.alphabet); c++ {
			v := m.delta[s][c]
			m.graph.Inspect(s, v)
			if !seen[v] {
				seen[v] = true
				m.reachable = append(m.reachable, v)
			}
		}
	}
	slices.Sort(m.reachable)
	for s := 0; s < n; s++ {
		if !seen[s] {
			m.graph.MarkNode(s, "rejected")
		}
	}
}

// blockOf numbers a signature: its block if it has been seen this round, else the next number.
func blockOf(numbers map[string]int, signature []int) int {
	key := fmt.Sprint(signature)
	block, ok := numbers[key]
	if !ok {
		block = len(numbers)
		numbers[key] = block
	}
	return block
}

// refine is Moore's algorithm. It returns the number of blocks in the final partition.
func (m *minimiser) refine() int {
	// Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
	numbers := map[string]int{}
	for _, s := range m.reachable {
		accepts := 0
		if m.accepting[s] {
			accepts = 1
		}
		block := blockOf(numbers, []int{accepts})
		m.table.Set(s, 0, block)
		m.graph.SetValue(s, float64(block))
	}
	count := len(numbers)
	m.t.Set("blocks", count)
	rounds := 0
	for {
		rounds++
		m.t.Set("round", rounds)
		// Where does each letter lead, block by block?
		for _, s := range m.reachable {
			for c := 0; c < len(m.alphabet); c++ {
				v := m.delta[s][c]
				m.graph.Inspect(s, v)
				block := m.table.Get(v, 0)
				m.table.Set(s, 1+c, block)
			}
		}
		// States stay together only if they agree on their own block and on every letter's.
		clear(numbers)
		for _, s := range m.reachable {
			var signature []int
			for col := 0; col < 1+len(m.alphabet); col++ {
				signature = append(signature, m.table.Get(s, col))
			}
			block := blockOf(numbers, signature)
			m.table.Set(s, 0, block)
			m.graph.SetValue(s, float64(block))
		}
		if len(numbers) == count {
			m.t.Note("Round " + strconv.Itoa(rounds) + " split no block: the " + strconv.Itoa(count) + " blocks are final")
			return count
		}
		m.t.Note("Round " + strconv.Itoa(rounds) + " split " + strconv.Itoa(count) + " blocks into " + strconv.Itoa(len(numbers)))
		count = len(numbers)
		m.t.Set("blocks", count)
	}
}

// buildMinimal makes one state per block, placed where its first state is, with the transitions of
// that state.
func (m *minimiser) buildMinimal(count int) {
	first := make([]int, count)
	for i := range first {
		first[i] = -1
	}
	members := make([]string, count)
	for _, s := range m.reachable {
		block := m.table.Value(s, 0)
		if members[block] != "" {
			members[block] += ","
		}
		members[block] += strconv.Itoa(s)
		if first[block] < 0 {
			first[block] = s
		}
	}
	var arrows []arrow
	for block := 0; block < count; block++ {
		for c := 0; c < len(m.alphabet); c++ {
			target := m.table.Value(m.delta[first[block]][c], 0)
			addLetter(&arrows, block, target, m.alphabet[c])
		}
	}
	var blockPlaces [][2]float64
	for _, s := range first {
		blockPlaces = append(blockPlaces, m.places[s])
	}
	minimal := m.t.Graph("minimal", drawing(members, blockPlaces, arrows))
	labelArrows(minimal, arrows)
	for block := 0; block < count; block++ {
		if m.accepting[first[block]] {
			minimal.MarkNode(block, "target")
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Accepting")
	t.Legend("rejected", "Unreachable")
	m := newMinimiser(input, t)
	m.findReachable()
	count := m.refine()
	m.buildMinimal(count)
}
