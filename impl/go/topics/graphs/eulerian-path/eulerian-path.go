// Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the
// edges it missed.
package eulerianpath

import (
	"strconv"

	"algoviz"
)

// eulerianTrail returns the nodes of a walk that uses every edge exactly once, or nothing if there
// is no such walk.
func eulerianTrail(g *algoviz.Graph, t *algoviz.Tracer) []int {
	n := g.Size()
	ends := g.Edges()
	touching := make([][]int, n) // the edges at each node
	for k := range ends {
		touching[ends[k].U] = append(touching[ends[k].U], k)
		touching[ends[k].V] = append(touching[ends[k].V], k)
	}

	// A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
	unused := make([]int, n) // edges at each node that the walk has not used yet
	var odd []int
	for u := 0; u < n; u++ {
		unused[u] = len(touching[u])
		g.SetValue(u, float64(unused[u]))
		if unused[u]%2 == 1 {
			odd = append(odd, u)
		}
	}
	for _, u := range odd {
		g.MarkNode(u, "target")
	}
	t.Set("odd nodes", len(odd))
	if len(odd) > 2 {
		t.Note(strconv.Itoa(len(odd)) + " nodes have an odd number of edges. A walk uses up the edges of every node " +
			"it passes through two at a time, so only its two ends can be odd: no walk uses every edge once")
		return nil
	}
	start := 0
	if len(odd) == 2 {
		t.Note("Two nodes are odd, so the walk must start at one and end at the other. Start at " +
			g.Label(odd[0]))
		start = odd[0]
	} else {
		t.Note("No node is odd, so the walk can start anywhere and will end where it started")
		for start < n-1 && unused[start] == 0 {
			start++
		}
	}

	used := make([]bool, len(ends))
	looked := make([]int, n) // how many of each node's edges the walk has already looked at
	stack := t.Stack("stack", "g")
	trail := t.List("trail", "g")
	stack.Push(start)
	g.MarkNode(start, "active")
	for !stack.Empty() {
		u := stack.Top()
		here := touching[u]
		for looked[u] < len(here) && used[here[looked[u]]] {
			looked[u]++
		}
		if looked[u] < len(here) {
			// Walk on along an unused edge.
			k := here[looked[u]]
			v := ends[k].U
			if ends[k].U == u {
				v = ends[k].V
			}
			used[k] = true
			g.MarkEdge(u, v, "tree")
			unused[u]--
			g.SetValue(u, float64(unused[u]))
			unused[v]--
			g.SetValue(v, float64(unused[v]))
			g.MarkNode(u, "frontier")
			stack.Push(v)
			g.MarkNode(v, "active")
		} else {
			// Stuck: every edge here is used, so this node's place in the trail is settled.
			stack.Pop()
			g.MarkNode(u, "done")
			if !trail.Empty() {
				g.MarkEdge(trail.Get(trail.Len()-1), u, "path")
			}
			trail.Append(u)
		}
	}

	if trail.Len() != len(ends)+1 {
		t.Note("The walk is over but some edges were never reached: the graph is in separate pieces, so no walk " +
			"uses them all")
		return nil
	}
	return trail.Values()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	eulerianTrail(t.Graph("g", input.Get("graph")), t)
}
