// Dinic's maximum flow: layer the network by distance from the source, then fill every shortest
// path at once.
package dinicmaxflow

import (
	"strconv"

	"algoviz"
)

const flowRow, capacityRow = 0, 1 // the two rows of the table

// network is a directed graph whose edge weights are capacities, and the flow currently on each
// edge.
type network struct {
	g         *algoviz.Graph
	t         *algoviz.Tracer
	table     *algoviz.Grid
	tail      []int
	head      []int
	capacity  []int
	flow      []int
	touching  [][]int // the edges into and out of each node
	level     []int   // how many edges from the source, or -1 if out of reach
	nextEdge  []int   // where each node resumes in its list of edges
	deadEnd   []bool
	explained bool // whether the note about dead ends has been shown
	phases    int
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
		n.touching[n.tail[k]] = append(n.touching[n.tail[k]], k)
		n.touching[n.head[k]] = append(n.touching[n.head[k]], k)
	}
	n.level = make([]int, g.Size())
	for u := range n.level {
		n.level[u] = -1
	}
	n.nextEdge = make([]int, g.Size())
	n.deadEnd = make([]bool, g.Size())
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

// show colours edge k by how full it is.
func (n *network) show(k int) {
	if n.flow[k] == n.capacity[k] {
		n.g.MarkEdge(n.tail[k], n.head[k], "rejected") // full: no room left forwards
	} else if n.flow[k] > 0 {
		n.g.MarkEdge(n.tail[k], n.head[k], "visited")
	} else {
		n.g.MarkEdge(n.tail[k], n.head[k], "idle")
	}
}

// findLevels is breadth-first search using only edges with room: it gives every node it reaches
// its level. It returns whether the sink was reached, and stops there: nothing as far away as the
// sink can be on a shortest path to it. Each node's pointer goes back to its first edge.
func (n *network) findLevels(source, sink int) bool {
	g := n.g
	size := g.Size()
	for u := 0; u < size; u++ {
		if n.deadEnd[u] {
			n.deadEnd[u] = false
			g.MarkNode(u, "idle")
		}
	}
	shown := make([]bool, size)
	for u := 0; u < size; u++ {
		shown[u] = n.level[u] != -1
	}
	for u := 0; u < size; u++ {
		n.level[u] = -1
		n.nextEdge[u] = 0
	}
	n.level[source] = 0
	g.SetValue(source, 0)
	queue := []int{source}
	for next := 0; next < len(queue) && n.level[sink] == -1; next++ {
		u := queue[next]
		for _, k := range n.touching[u] {
			v := n.otherEnd(k, u)
			if n.room(k, u) > 0 && n.level[v] == -1 && n.level[sink] == -1 {
				g.Inspect(n.tail[k], n.head[k])
				n.level[v] = n.level[u] + 1
				g.SetValue(v, float64(n.level[v]))
				queue = append(queue, v)
			}
		}
	}
	for u := 0; u < size; u++ {
		if shown[u] && n.level[u] == -1 {
			g.ClearValue(u) // reached in the last phase, out of reach now
		}
	}
	return n.level[sink] != -1
}

// send is depth-first search: it sends up to limit from u to the sink along one path that gains a
// level at every step, and returns how much was sent. An edge that turns out to be useless is
// never looked at again in this phase, because the node's pointer has moved past it.
func (n *network) send(u, sink, limit int) int {
	g := n.g
	t := n.t
	if u == sink {
		t.Set("bottleneck", limit)
		return limit
	}
	t.Enter("send", "node", g.Label(u), "limit", limit)
	for n.nextEdge[u] < len(n.touching[u]) {
		k := n.touching[u][n.nextEdge[u]]
		v := n.otherEnd(k, u)
		if n.room(k, u) > 0 && n.level[v] == n.level[u]+1 && !n.deadEnd[v] {
			g.MarkEdge(n.tail[k], n.head[k], "path")
			sent := n.send(v, sink, min(limit, n.room(k, u)))
			if sent > 0 {
				n.push(k, u, sent)
				t.Exit()
				return sent // the pointer stays: this edge may have room for the next path too
			}
			n.show(k)
			if !n.explained {
				n.explained = true
				t.Note("Nothing more can leave " + g.Label(v) + " in this phase. " + g.Label(u) +
					"'s pointer moves on, so the phase never tries " + g.Label(n.tail[k]) + " → " +
					g.Label(n.head[k]) + " again")
			}
		}
		n.nextEdge[u]++
	}
	if n.level[u] > 0 {
		n.deadEnd[u] = true // nothing more can leave u in this phase
		g.MarkNode(u, "rejected")
	}
	t.Exit()
	return 0
}

// push sends amount more out of u along edge k. Against the edge's direction, that removes flow.
func (n *network) push(k, u, amount int) {
	if n.tail[k] != u {
		n.t.Note("The path runs backwards along " + n.g.Label(n.tail[k]) + " → " + n.g.Label(n.head[k]) + ": " +
			strconv.Itoa(amount) + " of that edge's flow is sent another way")
	}
	if n.tail[k] == u {
		n.flow[k] += amount
	} else {
		n.flow[k] -= amount
	}
	n.table.Set(flowRow, k, n.flow[k])
	n.show(k)
}

// maxFlow pushes flow phase by phase until the sink is out of reach, then marks a minimum cut. It
// returns the value of the maximum flow.
func (n *network) maxFlow(source, sink int) int {
	g := n.g
	t := n.t
	g.MarkNode(sink, "target")
	total := 0
	t.Set("total flow", 0)
	everything := 0 // no flow can exceed what leaves the source
	for k := range n.capacity {
		if n.tail[k] == source {
			everything += n.capacity[k]
		}
	}

	n.phases = 0
	for n.findLevels(source, sink) {
		n.phases++
		t.Set("phase", n.phases)
		// A blocking flow: keep sending along level-gaining paths until none is left.
		sent := n.send(source, sink, everything)
		for sent > 0 {
			total += sent
			t.Set("total flow", total)
			sent = n.send(source, sink, everything)
		}
	}

	t.Note("The sink has no level: no path with room is left. The nodes with a level are the source's side of a minimum cut")
	sourceSide := make([]bool, g.Size())
	for u := 0; u < g.Size(); u++ {
		sourceSide[u] = n.level[u] != -1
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
