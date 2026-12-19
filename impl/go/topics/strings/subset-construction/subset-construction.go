// Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be
// in.
package subsetconstruction

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

func setName(states []int) string {
	var parts []string
	for _, s := range states {
		parts = append(parts, strconv.Itoa(s))
	}
	return "{" + strings.Join(parts, ",") + "}"
}

// stateName is A, B, C, ... for the DFA's states, in the order they are found.
func stateName(k int) string {
	if k < 26 {
		return string(rune('A' + k))
	}
	return "S" + strconv.Itoa(k)
}

// arrow is an arrow of the NFA: where it leads, and its letters; no letters means ε.
type arrow struct {
	to      int
	letters string
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// construction holds the NFA and the DFA being built.
//
// The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
// Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition on a
// letter leads to the set the NFA can reach by reading that letter from any of them.
type construction struct {
	t         *algoviz.Tracer
	start     int
	accepting []bool
	arrows    [][]arrow
	alphabet  []byte
	nfa       *algoviz.Graph
	dfa       *algoviz.Nodes
	sets      [][]int        // the NFA states of each DFA state
	found     map[string]int // a set's name to its DFA state
	states    []*algoviz.Node
	loops     []string // the letters on which each DFA state stays where it is
}

func newConstruction(input algoviz.JSON, t *algoviz.Tracer) *construction {
	c := &construction{t: t, found: map[string]int{}}
	positions := input.Get("nodes").Items()
	n := len(positions)
	c.start = input.Get("start").Int()
	c.accepting = make([]bool, n)
	for _, s := range input.Get("accept").Ints() {
		c.accepting[s] = true
	}
	// The arrows out of each state, in input order.
	loopLetters := make([]string, n)
	c.arrows = make([][]arrow, n)
	var seen []byte
	edges := input.Get("edges").Items()
	for _, edge := range edges {
		u := edge.At(0).Int()
		v := edge.At(1).Int()
		letters := edge.At(2).Str()
		c.arrows[u] = append(c.arrows[u], arrow{v, letters})
		if u == v {
			if letters == "" {
				loopLetters[u] += "ε"
			} else {
				loopLetters[u] += letters
			}
		}
		seen = append(seen, letters...)
	}
	slices.Sort(seen)
	c.alphabet = slices.Compact(seen)

	// The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
	var nodes []string
	for s := 0; s < n; s++ {
		label := strconv.Itoa(s)
		if loopLetters[s] != "" {
			label += " ↺" + loopLetters[s]
		}
		nodes = append(nodes, "{\"label\": \""+label+"\", \"x\": "+number(positions[s].At(0).Float())+
			", \"y\": "+number(positions[s].At(1).Float())+"}")
	}
	var drawn []string
	for _, edge := range edges {
		if edge.At(0).Int() != edge.At(1).Int() {
			drawn = append(drawn, "["+strconv.Itoa(edge.At(0).Int())+", "+strconv.Itoa(edge.At(1).Int())+"]")
		}
	}
	c.nfa = t.Graph("nfa", algoviz.MustParseJSON("{\"directed\": true, \"nodes\": ["+strings.Join(nodes, ", ")+
		"], \"edges\": ["+strings.Join(drawn, ", ")+"]}"))
	for _, edge := range edges {
		u := edge.At(0).Int()
		v := edge.At(1).Int()
		if u != v {
			letters := edge.At(2).Str()
			if letters == "" {
				c.nfa.LabelEdge(u, v, "ε")
			} else {
				var shown []string
				for k := 0; k < len(letters); k++ {
					shown = append(shown, letters[k:k+1])
				}
				c.nfa.LabelEdge(u, v, strings.Join(shown, ","))
			}
		}
	}
	for s := 0; s < n; s++ {
		if c.accepting[s] {
			c.nfa.MarkNode(s, "target")
		}
	}
	c.dfa = t.Nodes("dfa", "tree")
	return c
}

// rest is how an NFA state is drawn when it is not in play: accepting states stay marked.
func (c *construction) rest(s int) string {
	if c.accepting[s] {
		return "target"
	}
	return "idle"
}

// move returns the NFA states one arrow labelled letter away from any of from.
func (c *construction) move(from []int, letter byte) []int {
	var reached []int
	for _, s := range from {
		for _, a := range c.arrows[s] {
			if strings.IndexByte(a.letters, letter) >= 0 {
				c.nfa.Inspect(s, a.to)
				if !slices.Contains(reached, a.to) {
					reached = append(reached, a.to)
					c.nfa.MarkNode(a.to, "frontier")
				}
			}
		}
	}
	return reached
}

// closure returns from and every NFA state reachable from them along ε-arrows alone, in increasing
// order.
func (c *construction) closure(from []int) []int {
	inside := make([]bool, len(c.arrows))
	for _, s := range from {
		inside[s] = true
	}
	stack := slices.Clone(from)
	for len(stack) > 0 {
		s := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		for _, a := range c.arrows[s] {
			if a.letters == "" {
				c.nfa.Inspect(s, a.to)
				if !inside[a.to] {
					inside[a.to] = true
					c.nfa.MarkNode(a.to, "frontier")
					stack = append(stack, a.to)
				}
			}
		}
	}
	var result []int
	for s := range inside {
		if inside[s] {
			result = append(result, s)
		}
	}
	return result
}

// stateFor returns the DFA state for a set of NFA states, made if the set has not been seen before.
func (c *construction) stateFor(members []int) int {
	name := setName(members)
	if known, ok := c.found[name]; ok {
		return known
	}
	k := len(c.sets)
	c.sets = append(c.sets, members)
	c.found[name] = k
	c.states = append(c.states, c.dfa.Create(k, stateName(k)))
	c.loops = append(c.loops, "")
	c.t.Set(stateName(k), name)
	c.states[k].Mark("frontier")
	return k
}

func (c *construction) build() {
	c.nfa.MarkNode(c.start, "frontier")
	c.stateFor(c.closure([]int{c.start}))
	for _, s := range c.sets[0] {
		c.nfa.MarkNode(s, c.rest(s))
	}
	// The states not yet processed are those from k on, in the order found.
	for k := 0; k < len(c.sets); k++ {
		current := c.sets[k]
		c.states[k].Mark("active")
		for _, s := range current {
			c.nfa.MarkNode(s, "active")
		}
		for _, letter := range c.alphabet {
			c.t.Set("letter", string(letter))
			reached := c.closure(c.move(current, letter))
			if len(reached) > 0 { // no arrow at all is left out, rather than leading to an empty set
				target := c.stateFor(reached)
				if target == k {
					c.loops[k] += string(letter)
					c.states[k].Note("↺" + c.loops[k])
				} else {
					c.states[k].SetChild(string(letter), c.states[target])
				}
			}
			for _, s := range reached {
				if slices.Contains(current, s) {
					c.nfa.MarkNode(s, "active")
				} else {
					c.nfa.MarkNode(s, c.rest(s))
				}
			}
		}
		for _, s := range current {
			c.nfa.MarkNode(s, c.rest(s))
		}
		c.states[k].Mark("done")
	}
	c.t.Set("letter", nil)
	for k := 0; k < len(c.sets); k++ {
		accepts := false
		for _, s := range c.sets[k] {
			accepts = accepts || c.accepting[s]
		}
		if accepts {
			c.states[k].Mark("target")
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Accepting")
	t.Legend("done", "Processed")
	newConstruction(input, t).build()
}
