// Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to
// another component.
package boruvka

import (
	"strconv"

	"algoviz"
)

// spanningForest returns the edges of a minimum spanning forest, in the order they were added,
// and the number of rounds.
func spanningForest(g *algoviz.Graph, t *algoviz.Tracer) ([]algoviz.Edge, int) {
	edges := g.Edges()
	leader := make([]int, g.Size()) // union-find: follow leader[] upwards to reach a component's root
	size := make([]int, g.Size())
	for x := 0; x < g.Size(); x++ {
		leader[x] = x
		size[x] = 1
	}
	settled := make([]bool, len(edges)) // in the forest, or known to have both ends in one component
	var chosen []algoviz.Edge
	total := 0.0
	components := g.Size()
	rounds := 0
	t.Set("components", components)

	for components > 1 {
		rounds++
		t.Set("round", rounds)
		cheapest := make([]int, g.Size()) // for each component's root, its cheapest edge out so far
		for i := range cheapest {
			cheapest[i] = -1
		}
		picks := make([]int, len(edges)) // how many components have each edge as their cheapest
		for k := range edges {
			if settled[k] {
				continue
			}
			edge := edges[k]
			g.Inspect(edge.U, edge.V)
			rootU := find(leader, edge.U)
			rootV := find(leader, edge.V)
			if rootU == rootV {
				settled[k] = true
				g.MarkEdge(edge.U, edge.V, "rejected") // both ends are in one component now: never useful again
				continue
			}
			for _, root := range []int{rootU, rootV} {
				best := cheapest[root]
				// Edges come in input order, so on equal weights the earlier edge stays: every
				// component breaks ties alike.
				if best == -1 || edge.Weight < edges[best].Weight {
					if best != -1 {
						picks[best]--
						if picks[best] == 0 {
							g.MarkEdge(edges[best].U, edges[best].V, "idle")
						}
					}
					cheapest[root] = k
					picks[k]++
					if picks[k] == 1 {
						g.MarkEdge(edge.U, edge.V, "frontier")
					}
				}
			}
		}

		none := true
		for _, best := range cheapest {
			if best != -1 {
				none = false
			}
		}
		if none {
			t.Note("No edge leaves any component: the graph is in " + strconv.Itoa(components) +
				" pieces, and each now has a spanning tree")
			break
		}
		for root := 0; root < g.Size(); root++ {
			k := cheapest[root]
			if k == -1 {
				continue
			}
			edge := edges[k]
			rootU := find(leader, edge.U)
			rootV := find(leader, edge.V)
			if rootU == rootV {
				continue // the component at the other end picked this edge too, and it is already in
			}
			union(leader, size, rootU, rootV)
			settled[k] = true
			chosen = append(chosen, edge)
			g.MarkEdge(edge.U, edge.V, "tree")
			total += edge.Weight
			t.Set("total weight", total)
			components--
			t.Set("components", components)
		}
	}
	return chosen, rounds
}

// find returns the root of x's tree, pointing everything on the way straight at it.
func find(leader []int, x int) int {
	if leader[x] != x {
		leader[x] = find(leader, leader[x])
	}
	return leader[x]
}

// union joins the trees rooted at a and b, hanging the smaller under the larger.
func union(leader, size []int, a, b int) {
	if size[a] < size[b] {
		a, b = b, a
	}
	leader[b] = a
	size[a] += size[b]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	spanningForest(t.Graph("g", input.Get("graph")), t)
}
