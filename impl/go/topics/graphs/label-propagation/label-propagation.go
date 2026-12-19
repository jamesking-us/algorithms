// Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.
package labelpropagation

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const maxRounds = 10

// colours: how the communities are coloured at the end.
var colours = []string{"done", "path", "visited", "pivot", "frontier", "target"}

// mostCommon is the labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours.
func mostCommon(g *algoviz.Graph, label []int, u int) []int {
	count := make([]int, g.Size())
	for v := range g.Neighbors(u) {
		count[label[v]]++
	}
	best := 0
	for _, c := range count {
		best = max(best, c)
	}
	var result []int
	for l := 0; l < g.Size(); l++ {
		if best > 0 && count[l] == best {
			result = append(result, l)
		}
	}
	return result
}

// settled is whether every node already carries one of the labels most common among its
// neighbours. Untraced.
func settled(g *algoviz.Graph, label []int) bool {
	for u := 0; u < g.Size(); u++ {
		count := make([]int, g.Size())
		for _, e := range g.Edges() {
			if e.U == u {
				count[label[e.V]]++
			} else if e.V == u {
				count[label[e.U]]++
			}
		}
		best := 0
		for _, c := range count {
			best = max(best, c)
		}
		if best > 0 && count[label[u]] < best {
			return false
		}
	}
	return true
}

// labelPropagation returns a community label for every node of an undirected graph: the number of
// the node it came from.
func labelPropagation(g *algoviz.Graph, t *algoviz.Tracer, prng *algoviz.Prng) []int {
	n := g.Size()
	label := make([]int, n) // every node starts in a community of its own
	for v := 0; v < n; v++ {
		label[v] = v
		g.SetValue(v, float64(v))
	}
	edges := g.Edges()
	inside := make([]bool, len(edges)) // which edges are shown as joining two nodes of one community
	var order []int
	for v := 0; v < n; v++ {
		order = append(order, v)
	}
	stable := false
	for round := 1; round <= maxRounds; round++ {
		t.Set("round", round)
		algoviz.Shuffle(prng, order) // a fresh random order each round, so that no node always speaks last
		var names []string
		for _, u := range order {
			names = append(names, g.Label(u))
		}
		t.Set("order", strings.Join(names, " "))
		for _, u := range order {
			g.MarkNode(u, "active")
			best := mostCommon(g, label, u)
			if len(best) > 0 {
				choice := best[0]
				if len(best) != 1 {
					choice = best[prng.NextInt(len(best))] // a tie is settled at random
				}
				if choice != label[u] {
					label[u] = choice
					g.SetValue(u, float64(choice))
				}
			}
			g.MarkNode(u, "idle")
		}
		for k := range edges {
			u, v := edges[k].U, edges[k].V
			if inside[k] != (label[u] == label[v]) {
				inside[k] = label[u] == label[v]
				if inside[k] {
					g.MarkEdge(u, v, "tree")
				} else {
					g.MarkEdge(u, v, "idle")
				}
			}
		}
		if settled(g, label) {
			t.Note("After round " + strconv.Itoa(round) + " every node has a label that most of its neighbours share: stop")
			stable = true
			break
		}
	}
	if !stable {
		t.Note("Still not settled after " + strconv.Itoa(maxRounds) + " rounds: stop anyway")
	}
	colourCommunities(g, t, label)
	return label
}

// colourCommunities gives each community a colour, in order of its lowest-numbered node.
func colourCommunities(g *algoviz.Graph, t *algoviz.Tracer, label []int) {
	var seen []int
	for v := 0; v < g.Size(); v++ {
		if !slices.Contains(seen, label[v]) {
			seen = append(seen, label[v])
			if len(seen) <= len(colours) {
				t.Legend(colours[len(seen)-1], "Community "+strconv.Itoa(len(seen)))
			}
		}
		k := slices.Index(seen, label[v])
		if k < len(colours) {
			g.MarkNode(v, colours[k])
		}
	}
	t.Set("communities", len(seen))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "Inside a community")
	labelPropagation(t.Graph("g", input.Get("graph")), t, algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
