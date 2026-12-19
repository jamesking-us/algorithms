// Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.
package edmondskarpmaxflow

import (
	"slices"
	"strconv"

	"algoviz"
)

const flowRow, capacityRow = 0, 1 // the two rows of the table

// network is a directed graph whose edge weights are capacities, and the flow currently on each
// edge.
type network struct {
	g        *algoviz.Graph
	t        *algoviz.Tracer
	table    *algoviz.Grid
	tail     []int
	head     []int
	capacity []int
	flow     []int
	touching [][]int // the edges into and out of each node
}

func newNetwork(g *algoviz.Graph, t *algoviz.Tracer) *network {
	edges := g.Edges()
	n := &network{
		g:        g,
		t:        t,
		tail:     make([]int, len(edges)),
		head:     make([]int, len(edges)),
		capacity: make([]int, len(edges)),
		flow:     make([]int, len(edges)),
		touching: make([][]int, g.Size()),
	}
	var names []string
	for k := range edges {
		n.tail[k] = edges[k].U
		n.head[k] = edges[k].V
		n.capacity[k] = int(edges[k].Weight)
		names = append(names, g.Label(n.tail[k])+"→"+g.Label(n.head[k]))
	}
	n.table = t.Table("edges", []string{"flow", "limit"}, names)
	for k := range n.capacity {
		n.table.Set(capacityRow, k, n.capacity[k])
		n.table.Set(flowRow, k, 0)
		g.LabelEdge(n.tail[k], n.head[k], "0/"+strconv.Itoa(n.capacity[k]))
		n.touching[n.tail[k]] = append(n.touching[n.tail[k]], k)
		n.touching[n.head[k]] = append(n.touching[n.head[k]], k)
	}
	return n
}

func (n *network) otherEnd(k, u int) int {
	if n.tail[k] == u {
		return n.head[k]
	}
	return n.tail[k]
}

// room returns how much more can leave u along edge k: spare capacity forwards, or flow to cancel
// backwards.
func (n *network) room(k, u int) int {
	if n.tail[k] == u {
		return n.capacity[k] - n.flow[k]
	}
	return n.flow[k]
}

// search is breadth-first search using only edges with room. It returns, for every node reached,
// the edge it was reached by (-1 for the source and for nodes not reached). The search stops as
// soon as it reaches the sink.
func (n *network) search(source, sink int) []int {
	via := make([]int, n.g.Size())
	for i := range via {
		via[i] = -1
	}
	queue := []int{source}
	for next := 0; next < len(queue); next++ {
		u := queue[next]
		for _, k := range n.touching[u] {
			v := n.otherEnd(k, u)
			if n.room(k, u) > 0 && v != source && via[v] == -1 {
				n.g.Inspect(n.tail[k], n.head[k])
				via[v] = k
				queue = append(queue, v)
				if v == sink {
					return via
				}
			}
		}
	}
	return via
}

// push sends amount more out of u along edge k. Against the edge's direction, that removes flow.
func (n *network) push(k, u, amount int) {
	if n.tail[k] == u {
		n.flow[k] += amount
	} else {
		n.flow[k] -= amount
	}
	n.table.Set(flowRow, k, n.flow[k])
	n.g.LabelEdge(n.tail[k], n.head[k], strconv.Itoa(n.flow[k])+"/"+strconv.Itoa(n.capacity[k]))
	if n.flow[k] == n.capacity[k] {
		n.g.MarkEdge(n.tail[k], n.head[k], "rejected") // full: no room left forwards
	} else if n.flow[k] > 0 {
		n.g.MarkEdge(n.tail[k], n.head[k], "visited")
	} else {
		n.g.MarkEdge(n.tail[k], n.head[k], "idle")
	}
}

// maxFlow pushes flow until no path has room, then marks a minimum cut. It returns the value of
// the maximum flow.
func (n *network) maxFlow(source, sink int) int {
	g := n.g
	t := n.t
	g.MarkNode(sink, "target")
	total := 0
	t.Set("total flow", 0)

	via := n.search(source, sink)
	for via[sink] != -1 {
		// Walk back from the sink to recover the path: each step is {edge, the node the flow leaves}.
		var steps [][2]int
		v := sink
		for v != source {
			u := n.otherEnd(via[v], v)
			steps = append(steps, [2]int{via[v], u})
			v = u
		}
		slices.Reverse(steps)

		bottleneck := n.room(steps[0][0], steps[0][1])
		for _, step := range steps {
			bottleneck = min(bottleneck, n.room(step[0], step[1]))
		}
		for _, step := range steps {
			g.MarkEdge(n.tail[step[0]], n.head[step[0]], "path")
		}
		t.Set("bottleneck", bottleneck)
		for _, step := range steps {
			k := step[0]
			if n.tail[k] != step[1] {
				t.Note("The path runs backwards along " + g.Label(n.tail[k]) + " → " + g.Label(n.head[k]) + ": " +
					strconv.Itoa(bottleneck) + " of that edge's flow is sent another way")
			}
			n.push(k, step[1], bottleneck)
		}
		total += bottleneck
		t.Set("total flow", total)
		via = n.search(source, sink)
	}

	t.Note("The search no longer reaches the sink. What it did reach is the source's side of a minimum cut")
	sourceSide := make([]bool, g.Size())
	for u := 0; u < g.Size(); u++ {
		sourceSide[u] = u == source || via[u] != -1
		if sourceSide[u] {
			g.MarkNode(u, "visited")
		}
	}
	cut := 0
	for k := range n.capacity {
		if sourceSide[n.tail[k]] && !sourceSide[n.head[k]] {
			g.MarkEdge(n.tail[k], n.head[k], "target")
			cut += n.capacity[k]
		}
	}
	t.Set("cut capacity", cut)
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newNetwork(t.Graph("g", input.Get("graph")), t).maxFlow(input.Get("source").Int(), input.Get("sink").Int())
}
