// Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight
// non-negative and running Dijkstra from each node.
package johnsonallpairs

import (
	"strconv"
	"strings"

	"algoviz"
)

const wRow, newWRow = 0, 1 // the two rows of the weights table

// potentials is Bellman-Ford from the new node q: it returns h, the cost of the cheapest route
// from q to each node, or nil if the graph has a negative cycle. q reaches every node, so every h
// is known.
func potentials(g *algoviz.Graph, t *algoviz.Tracer, q int) []int {
	n := g.Size()
	h := make([]int, n)
	reached := make([]bool, n)
	parent := make([]int, n)
	for i := range parent {
		parent[i] = -1
	}
	reached[q] = true
	g.SetValue(q, 0)
	g.MarkNode(q, "active")

	for number := 1; number <= n; number++ {
		t.Set("pass", number)
		improved := false
		for _, edge := range g.Edges() {
			u := edge.U
			v := edge.V
			weight := int(edge.Weight)
			g.Inspect(u, v)
			if reached[u] && (!reached[v] || h[u]+weight < h[v]) {
				parent[v] = u
				if number == n {
					// A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
					markNegativeCycle(g, v, parent)
					t.Note("Negative cycle: every trip round it lowers the cost, so shortest paths do not exist")
					return nil
				}
				reached[v] = true
				h[v] = h[u] + weight
				g.SetValue(v, float64(h[v]))
				improved = true
			}
		}
		if !improved {
			break // a whole pass changed nothing, so no later pass can either
		}
	}
	g.MarkNode(q, "rejected") // q has done its work
	return h
}

// markNegativeCycle walks back from v along the edges that set each cost; after n steps the walk
// is inside the cycle.
func markNegativeCycle(g *algoviz.Graph, v int, parent []int) {
	start := v
	for step := 0; step < g.Size(); step++ {
		start = parent[start]
	}
	node := start
	for {
		g.MarkNode(node, "path")
		g.MarkEdge(parent[node], node, "path")
		node = parent[node]
		if node == start {
			break
		}
	}
}

// dijkstra returns the cost of the cheapest route from source to each node, or -1 where there is
// none. No weight may be negative.
func dijkstra(g *algoviz.Graph, frontier *algoviz.PriorityQueue[int], source int) []int {
	dist := make([]int, g.Size())
	for i := range dist {
		dist[i] = -1
	}
	done := make([]bool, g.Size())

	dist[source] = 0
	g.SetValue(source, 0)
	g.MarkNode(source, "frontier")
	frontier.Push(source, 0)

	for !frontier.Empty() {
		u := frontier.Pop()
		if done[u] {
			continue // a stale entry: u was settled earlier by a cheaper route
		}
		done[u] = true
		g.MarkNode(u, "active")
		for v := range g.Neighbors(u) {
			candidate := dist[u] + int(g.Weight(u, v))
			if dist[v] == -1 || candidate < dist[v] {
				dist[v] = candidate
				g.SetValue(v, float64(candidate))
				g.MarkNode(v, "frontier")
				frontier.Push(v, float64(candidate))
			}
		}
		g.MarkNode(u, "done")
	}
	return dist
}

// allPairs returns the cost of the cheapest route from each node to each node, and whether there
// is one. The graph is a directed graph in the standard input shape; its weights may be negative.
// It returns nil if it has a negative cycle.
func allPairs(graph, newNode algoviz.JSON, t *algoviz.Tracer) ([][]int, [][]bool) {
	nodes := graph.Get("nodes").Items()
	n := len(nodes)
	var edges [][]int
	for _, edge := range graph.Get("edges").Items() {
		edges = append(edges, edge.Ints())
	}

	// 1. Add a node with an edge of weight 0 to every other node, and measure from it.
	g := t.Graph("g", withNewNode(nodes, edges, newNode))
	h := potentials(g, t, n)
	if h == nil {
		return nil, nil
	}

	// 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
	allZero := true
	for v := 0; v < n; v++ {
		allZero = allZero && h[v] == 0
	}
	if allZero {
		t.Note("No edge is negative, so every h is 0 and reweighting changes nothing")
	}
	var names []string
	for _, edge := range edges {
		names = append(names, g.Label(edge[0])+"→"+g.Label(edge[1]))
	}
	weights := t.Table("weights", []string{"w", "w'"}, names)
	var newEdges [][]int
	for k := range edges {
		u := edges[k][0]
		v := edges[k][1]
		weight := edges[k][2]
		weights.Set(wRow, k, weight)
		weights.Set(newWRow, k, weight+h[u]-h[v])
		newEdges = append(newEdges, []int{u, v, weight + h[u] - h[v]})
	}
	reweighted := t.Graph("reweighted", graphSpec(nodes, newEdges))

	// 3. Dijkstra from every node of the reweighted graph, and take the change back out of each
	// distance.
	frontier := t.PriorityQueue("frontier", "reweighted")
	var labels []string
	for v := 0; v < n; v++ {
		labels = append(labels, g.Label(v))
	}
	dist := t.Table("dist", labels, labels) // row: from, column: to
	result := make([][]int, n)
	known := make([][]bool, n)
	shown := make([]bool, n)
	for source := 0; source < n; source++ {
		result[source] = make([]int, n)
		known[source] = make([]bool, n)
		t.Set("source", labels[source])
		if source == 1 {
			t.Note("The other sources run Dijkstra in the same way: from here on only its results are shown")
		}
		if source >= 1 {
			t.Pause()
		}
		reached := dijkstra(reweighted, frontier, source)
		if source >= 1 {
			t.Resume()
			for v := 0; v < n; v++ {
				if reached[v] != -1 {
					reweighted.SetValue(v, float64(reached[v]))
					if !shown[v] {
						reweighted.MarkNode(v, "done")
					}
				} else if shown[v] {
					reweighted.ClearValue(v)
					reweighted.MarkNode(v, "idle")
				}
			}
		}
		if source == 0 {
			t.Note("Every route from u to v changed by the same amount, h(u) − h(v). " +
				"Take it back out: distance = reweighted distance − h(u) + h(v)")
		}
		for v := 0; v < n; v++ {
			shown[v] = reached[v] != -1
			if reached[v] != -1 {
				known[source][v] = true
				result[source][v] = reached[v] - h[source] + h[v]
				dist.Set(source, v, reached[v]-h[source]+h[v])
			}
		}
	}
	return result, known
}

// withNewNode returns the graph and one more node, which has an edge of weight 0 to every other
// node.
func withNewNode(nodes []algoviz.JSON, edges [][]int, newNode algoviz.JSON) algoviz.JSON {
	n := len(nodes)
	allNodes := append(append([]algoviz.JSON{}, nodes...), newNode)
	var allEdges [][]int
	for v := 0; v < n; v++ {
		allEdges = append(allEdges, []int{n, v, 0})
	}
	allEdges = append(allEdges, edges...)
	return graphSpec(allNodes, allEdges)
}

// graphSpec returns a directed graph in the standard input shape, which is what the tracer builds
// graphs from. It is written out as JSON text and parsed; labels must not contain quotes or
// backslashes.
func graphSpec(nodes []algoviz.JSON, edges [][]int) algoviz.JSON {
	var text strings.Builder
	text.WriteString("{\"directed\": true, \"nodes\": [")
	for k, node := range nodes {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString("{\"label\": \"" + node.Get("label").Str() + "\"")
		if node.Has("x") && node.Has("y") {
			text.WriteString(", \"x\": " + strconv.FormatFloat(node.Get("x").Float(), 'g', -1, 64))
			text.WriteString(", \"y\": " + strconv.FormatFloat(node.Get("y").Float(), 'g', -1, 64))
		}
		text.WriteString("}")
	}
	text.WriteString("], \"edges\": [")
	for k, edge := range edges {
		if k > 0 {
			text.WriteString(", ")
		}
		text.WriteString("[" + strconv.Itoa(edge[0]) + ", " + strconv.Itoa(edge[1]) + ", " + strconv.Itoa(edge[2]) + "]")
	}
	text.WriteString("]}")
	return algoviz.MustParseJSON(text.String())
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	allPairs(input.Get("graph"), input.Get("new_node"), t)
}
