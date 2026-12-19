// Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.
package pushrelabelmaxflow

import (
	"strconv"

	"algoviz"
)

const (
	height = 0 // the two rows of the table
	excess = 1
)

// network is a directed graph whose edge weights are capacities, with a height and an excess at
// each node. The flow on an edge may leave a node holding more than it passes on: that surplus is
// its excess.
type network struct {
	g         *algoviz.Graph
	t         *algoviz.Tracer
	tail      []int
	head      []int
	capacity  []int
	flow      []int
	touching  [][]int // the edges into and out of each node
	height    []int
	excess    []int
	current   []int // where each node resumes in its list of edges
	table     *algoviz.Grid
	active    *algoviz.Queue[int]
	queued    []bool
	explained bool // whether the note about returning flow to the source has been shown
}

func newNetwork(g *algoviz.Graph, t *algoviz.Tracer) *network {
	f := &network{g: g, t: t}
	edges := g.Edges()
	f.tail = make([]int, len(edges))
	f.head = make([]int, len(edges))
	f.capacity = make([]int, len(edges))
	f.flow = make([]int, len(edges))
	for k := range edges {
		f.tail[k] = edges[k].U
		f.head[k] = edges[k].V
		f.capacity[k] = int(edges[k].Weight)
	}
	n := g.Size()
	var names []string
	for u := 0; u < n; u++ {
		f.touching = append(f.touching, nil)
		names = append(names, g.Label(u))
	}
	f.height = make([]int, n)
	f.excess = make([]int, n)
	f.current = make([]int, n)
	f.table = t.Table("nodes", []string{"height", "excess"}, names)
	f.active = t.Queue("active", "g")
	f.queued = make([]bool, n)
	for k := range f.capacity {
		g.LabelEdge(f.tail[k], f.head[k], "0/"+strconv.Itoa(f.capacity[k]))
		f.touching[f.tail[k]] = append(f.touching[f.tail[k]], k)
		f.touching[f.head[k]] = append(f.touching[f.head[k]], k)
	}
	for u := 0; u < n; u++ {
		f.table.Set(height, u, 0)
		f.table.Set(excess, u, 0)
	}
	return f
}

func (f *network) otherEnd(k, u int) int {
	if f.tail[k] == u {
		return f.head[k]
	}
	return f.tail[k]
}

// room is how much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
func (f *network) room(k, u int) int {
	if f.tail[k] == u {
		return f.capacity[k] - f.flow[k]
	}
	return f.flow[k]
}

// push moves amount of u's excess along edge k. Against the edge's direction, that removes flow.
func (f *network) push(k, u, amount int) {
	g := f.g
	v := f.otherEnd(k, u)
	if f.tail[k] == u {
		f.flow[k] += amount
	} else {
		f.flow[k] -= amount
	}
	g.LabelEdge(f.tail[k], f.head[k], strconv.Itoa(f.flow[k])+"/"+strconv.Itoa(f.capacity[k]))
	if f.flow[k] == f.capacity[k] {
		g.MarkEdge(f.tail[k], f.head[k], "rejected") // full: no room left forwards
	} else if f.flow[k] > 0 {
		g.MarkEdge(f.tail[k], f.head[k], "visited")
	} else {
		g.MarkEdge(f.tail[k], f.head[k], "idle")
	}
	f.excess[u] -= amount
	f.table.Set(excess, u, f.excess[u])
	f.excess[v] += amount
	f.table.Set(excess, v, f.excess[v])
}

func (f *network) setHeight(u, h int) {
	f.height[u] = h
	f.table.Set(height, u, h)
	f.g.SetValue(u, float64(h))
}

// relabel raises u to one above its lowest neighbour that it can still send to.
func (f *network) relabel(u int) {
	lowest := -1
	for _, k := range f.touching[u] {
		v := f.otherEnd(k, u)
		if f.room(k, u) > 0 && (lowest == -1 || f.height[v] < lowest) {
			lowest = f.height[v]
		}
	}
	f.setHeight(u, lowest+1)
}

func (f *network) activate(v int) {
	if !f.queued[v] {
		f.queued[v] = true
		f.active.Push(v)
		f.g.MarkNode(v, "frontier")
	}
}

// discharge pushes u's excess downhill, one step at a time, raising u whenever nothing below it has room.
func (f *network) discharge(u, source, sink int) {
	g := f.g
	g.MarkNode(u, "active")
	for f.excess[u] > 0 {
		if f.current[u] == len(f.touching[u]) {
			f.relabel(u)
			f.current[u] = 0
			continue
		}
		k := f.touching[u][f.current[u]]
		v := f.otherEnd(k, u)
		if f.room(k, u) > 0 {
			g.Inspect(f.tail[k], f.head[k])
			if f.height[u] == f.height[v]+1 {
				if v == source && !f.explained {
					f.explained = true
					f.t.Note(g.Label(u) + " is higher than the source: its surplus goes back where it came from")
				}
				f.push(k, u, min(f.excess[u], f.room(k, u)))
				if v != source && v != sink {
					f.activate(v)
				}
				continue
			}
		}
		f.current[u]++
	}
	g.MarkNode(u, "idle")
}

// maxFlow floods from the source until no node has excess, then marks a minimum cut. Returns the
// value of the maximum flow.
func (f *network) maxFlow(source, sink int) int {
	g, t := f.g, f.t
	n := g.Size()
	g.MarkNode(sink, "target")
	for u := 0; u < n; u++ {
		g.SetValue(u, 0)
	}
	f.setHeight(source, n)
	for _, k := range f.touching[source] {
		if f.tail[k] == source {
			f.push(k, source, f.capacity[k]) // fill every edge out of the source
			if f.head[k] != sink {
				f.activate(f.head[k])
			}
		}
	}

	for !f.active.Empty() {
		u := f.active.Pop()
		f.queued[u] = false
		f.discharge(u, source, sink)
	}

	total := f.excess[sink]
	t.Set("total flow", total)
	// Some height between 0 and n is empty, and flow never goes down more than one step:
	// nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
	gap := 1
	for f.atHeight(gap) {
		gap++
	}
	t.Note("No node has excess and none is at height " + strconv.Itoa(gap) +
		". The nodes above that gap are the source's side of a minimum cut")
	sourceSide := make([]bool, n)
	for u := 0; u < n; u++ {
		sourceSide[u] = f.height[u] > gap
		if sourceSide[u] {
			g.MarkNode(u, "visited")
		}
	}
	cut := 0
	for k := range f.capacity {
		if sourceSide[f.tail[k]] && !sourceSide[f.head[k]] {
			g.MarkEdge(f.tail[k], f.head[k], "target")
			cut += f.capacity[k]
		}
	}
	t.Set("cut capacity", cut)
	return total
}

func (f *network) atHeight(h int) bool {
	for _, x := range f.height {
		if x == h {
			return true
		}
	}
	return false
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	newNetwork(t.Graph("g", input.Get("graph")), t).
		maxFlow(input.Get("source").Int(), input.Get("sink").Int())
}
