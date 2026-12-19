// Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.
package mincostmaxflow

import (
	"slices"
	"strconv"

	"algoviz"
)

// network is a directed graph whose edge weights are costs per unit of flow, with a capacity and
// a flow on each edge.
type network struct {
	g        *algoviz.Graph
	t        *algoviz.Tracer
	tail     []int
	head     []int
	cost     []int
	capacity []int
	flow     []int
	dist     []int // each node's cost from the source, where it has been reached
	via      []int // the edge each node was reached by, or -1
	cameFrom []int // the node at the far end of that edge, or -1
	reached  []bool
	spent    int
}

func newNetwork(g *algoviz.Graph, t *algoviz.Tracer, capacity []int) *network {
	f := &network{g: g, t: t}
	edges := g.Edges()
	f.tail = make([]int, len(edges))
	f.head = make([]int, len(edges))
	f.cost = make([]int, len(edges))
	f.capacity = slices.Clone(capacity)
	f.flow = make([]int, len(edges))
	f.reached = make([]bool, g.Size())
	for k := range edges {
		f.tail[k] = edges[k].U
		f.head[k] = edges[k].V
		f.cost[k] = int(edges[k].Weight)
	}
	for k := range f.capacity {
		g.LabelEdge(f.tail[k], f.head[k], "0/"+strconv.Itoa(f.capacity[k])+" $"+strconv.Itoa(f.cost[k]))
	}
	return f
}

// show writes flow/capacity and the cost on edge k, and colours it by how full it is.
func (f *network) show(k int) {
	g := f.g
	g.LabelEdge(f.tail[k], f.head[k], strconv.Itoa(f.flow[k])+"/"+strconv.Itoa(f.capacity[k])+" $"+strconv.Itoa(f.cost[k]))
	if f.flow[k] == f.capacity[k] {
		g.MarkEdge(f.tail[k], f.head[k], "rejected") // full: no room left forwards
	} else if f.flow[k] > 0 {
		g.MarkEdge(f.tail[k], f.head[k], "visited")
	} else {
		g.MarkEdge(f.tail[k], f.head[k], "idle")
	}
}

// cheapestPaths runs Bellman-Ford from the source over every direction that has room. Going
// forwards along an edge costs its cost; going backwards cancels flow and earns the cost back.
func (f *network) cheapestPaths(source int) {
	g := f.g
	n := g.Size()
	for u := 0; u < n; u++ {
		if f.reached[u] {
			f.reached[u] = false
			g.ClearValue(u)
		}
	}
	f.dist = make([]int, n)
	f.via = make([]int, n)
	f.cameFrom = make([]int, n)
	for i := 0; i < n; i++ {
		f.via[i] = -1
		f.cameFrom[i] = -1
	}
	f.reached[source] = true
	g.SetValue(source, 0)
	for round := 0; round < n-1; round++ {
		changed := false
		for k := range f.capacity {
			for _, forwards := range []bool{true, false} {
				u, v, price, room := f.head[k], f.tail[k], -f.cost[k], f.flow[k]
				if forwards {
					u, v, price, room = f.tail[k], f.head[k], f.cost[k], f.capacity[k]-f.flow[k]
				}
				if room > 0 && f.reached[u] && (!f.reached[v] || f.dist[u]+price < f.dist[v]) {
					g.Inspect(f.tail[k], f.head[k])
					f.reached[v] = true
					f.dist[v] = f.dist[u] + price
					f.via[v] = k
					f.cameFrom[v] = u
					g.SetValue(v, float64(f.dist[v]))
					changed = true
				}
			}
		}
		if !changed {
			break
		}
	}
}

// solve sends flow along cheapest paths until none has room. Returns the value of the maximum flow.
func (f *network) solve(source, sink int) int {
	g, t := f.g, f.t
	g.MarkNode(sink, "target")
	total := 0
	f.spent = 0
	t.Set("total flow", 0)
	t.Set("total cost", 0)

	f.cheapestPaths(source)
	for f.reached[sink] {
		// Walk back from the sink: each step is {edge, the node the flow leaves}.
		var steps [][2]int
		v := sink
		for v != source {
			steps = append(steps, [2]int{f.via[v], f.cameFrom[v]})
			v = f.cameFrom[v]
		}
		slices.Reverse(steps)

		bottleneck := -1
		for _, step := range steps {
			k := step[0]
			room := f.flow[k]
			if step[1] == f.tail[k] {
				room = f.capacity[k] - f.flow[k]
			}
			if bottleneck == -1 || room < bottleneck {
				bottleneck = room
			}
		}
		for _, step := range steps {
			g.MarkEdge(f.tail[step[0]], f.head[step[0]], "path")
		}
		t.Set("path cost", f.dist[sink])
		t.Set("bottleneck", bottleneck)
		for _, step := range steps {
			k := step[0]
			if f.tail[k] != step[1] {
				t.Note("The path runs backwards along " + g.Label(f.tail[k]) + " → " + g.Label(f.head[k]) + ": " +
					strconv.Itoa(bottleneck) + " of that edge's flow is taken off it, and its cost of " + strconv.Itoa(f.cost[k]) +
					" a unit is refunded")
				f.flow[k] -= bottleneck
			} else {
				f.flow[k] += bottleneck
			}
			f.show(k)
		}
		total += bottleneck
		f.spent += bottleneck * f.dist[sink]
		t.Set("total flow", total)
		t.Set("total cost", f.spent)
		f.cheapestPaths(source)
	}

	t.Note("No path with room is left: the flow is as large as it can be, and no maximum flow costs less")
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newNetwork(t.Graph("g", input.Get("graph")), t, input.Get("capacity").Ints()).
		solve(input.Get("source").Int(), input.Get("sink").Int())
}
