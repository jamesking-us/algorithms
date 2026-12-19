// Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a
// time.
package floydwarshall

import "algoviz"

// allPairs returns the length of a shortest route from each node to each node, and whether there
// is one at all.
func allPairs(g *algoviz.Graph, t *algoviz.Tracer) ([][]int, [][]bool) {
	n := g.Size()
	var labels []string
	for u := 0; u < n; u++ {
		labels = append(labels, g.Label(u))
	}
	dist := t.Table("dist", labels, labels) // row: from, column: to
	known := make([][]bool, n)              // known[i][j]: some route from i to j has been found
	for i := range known {
		known[i] = make([]bool, n)
	}

	for u := 0; u < n; u++ {
		for v := 0; v < n; v++ {
			if u == v {
				known[u][u] = true
				dist.Set(u, u, 0)
			} else {
				dist.SetText(u, v, "∞") // no route known yet
			}
		}
	}
	for _, edge := range g.Edges() {
		shorten(dist, known, edge.U, edge.V, int(edge.Weight))
		if !g.Directed() {
			shorten(dist, known, edge.V, edge.U, int(edge.Weight))
		}
	}

	for k := 0; k < n; k++ {
		g.MarkNode(k, "active") // from now on routes may also pass through k
		for i := 0; i < n; i++ {
			if i == k || !known[i][k] {
				continue // no route from i to k, so none from i through k
			}
			toK := dist.Get(i, k)
			for j := 0; j < n; j++ {
				if j == k || !known[k][j] {
					continue
				}
				fromK := dist.Get(k, j)
				shorten(dist, known, i, j, toK+fromK)
			}
		}
		g.MarkNode(k, "visited")
	}

	result := make([][]int, n)
	for i := 0; i < n; i++ {
		result[i] = make([]int, n)
		for j := 0; j < n; j++ {
			if known[i][j] {
				result[i][j] = dist.Value(i, j)
			}
		}
	}
	return result, known
}

// shorten records a route from i to j of this length if it beats the best one known.
func shorten(dist *algoviz.Grid, known [][]bool, i, j, length int) {
	if !known[i][j] || length < dist.Value(i, j) {
		known[i][j] = true
		dist.Set(i, j, length)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	allPairs(t.Graph("g", input.Get("graph")), t)
}
