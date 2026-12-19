package algoviz

import (
	"iter"
	"slices"
)

// Edge is one edge of a Graph.
type Edge struct {
	U, V   int
	Weight float64
}

// Graph has nodes numbered from 0, built from the standard graph input shape or grown with
// AddNode and AddEdge.
type Graph struct {
	t        *Tracer
	id       string
	directed bool
	labels   []string
	adj      [][]int
	weight   map[[2]int]float64
	edges    []Edge
}

// Graph makes a graph from the standard input shape
// {"directed": false, "nodes": [{"label": "A", "x": 0.1, "y": 0.5}], "edges": [[0, 1, 2]]}.
// A layout of "layers", "layers-down", "layers-left" or "layers-up" draws a directed graph that
// flows one way in layers: t.Graph("g", spec, "layers").
func (t *Tracer) Graph(id string, spec JSON, layout ...string) *Graph {
	t.claim(id, "graph")
	g := &Graph{t: t, id: id, weight: map[[2]int]float64{}}
	g.directed = spec.Has("directed") && spec.Get("directed").Bool()
	var nodes []any
	for _, node := range spec.Get("nodes").Items() {
		label := node.Get("label")
		if label.IsString() {
			g.labels = append(g.labels, label.Str())
		} else {
			g.labels = append(g.labels, label.String())
		}
		nodes = append(nodes, Object{{"label", label}, {"x", node.Get("x")}, {"y", node.Get("y")}})
	}
	g.adj = make([][]int, len(g.labels))
	var edges []any
	for _, edge := range spec.Get("edges").Items() {
		u, v := edge.At(0).Int(), edge.At(1).Int()
		w := JSON{int64(1)}
		if edge.Len() > 2 {
			w = edge.At(2)
		}
		g.link(u, v, w.Float())
		edges = append(edges, []any{u, v, w})
	}
	fields := []any{"id", id, "directed", g.directed, "nodes", nodes, "edges", edges}
	if len(layout) > 0 {
		fields = append(fields, "layout", optional("Graph", layout, ""))
	}
	t.emit("graph.new", fields...)
	return g
}

// EmptyGraph makes a graph with no nodes yet, to be grown with AddNode and AddEdge. It takes
// a layout as Graph does: t.EmptyGraph("history", true, "layers-left").
func (t *Tracer) EmptyGraph(id string, directed bool, layout ...string) *Graph {
	spec := MustParseJSON(`{"nodes": [], "edges": []}`)
	if directed {
		spec = MustParseJSON(`{"directed": true, "nodes": [], "edges": []}`)
	}
	return t.Graph(id, spec, layout...)
}

func (g *Graph) link(u, v int, w float64) {
	g.edges = append(g.edges, Edge{u, v, w})
	g.adj[u] = append(g.adj[u], v)
	g.weight[[2]int{u, v}] = w
	if !g.directed {
		g.adj[v] = append(g.adj[v], u)
		g.weight[[2]int{v, u}] = w
	}
}

// Size returns the number of nodes.
func (g *Graph) Size() int { return len(g.labels) }

// Directed reports whether the edges have a direction.
func (g *Graph) Directed() bool { return g.directed }

// Label returns a node's label.
func (g *Graph) Label(node int) string { return g.labels[node] }

// Weight returns the weight of edge u-v (1 if the input gives none).
func (g *Graph) Weight(u, v int) float64 {
	w, ok := g.weight[[2]int{u, v}]
	if !ok {
		panic("there is no such edge")
	}
	return w
}

// Edges returns all edges in input order, untraced.
func (g *Graph) Edges() []Edge { return slices.Clone(g.edges) }

// Neighbors yields each neighbour of u in input order and records the edge inspection as it
// goes, just before the loop body sees the neighbour:
//
//	for v := range g.Neighbors(u) { ... }
func (g *Graph) Neighbors(u int) iter.Seq[int] {
	line := g.t.line()
	return func(yield func(int) bool) {
		for i := 0; i < len(g.adj[u]); i++ {
			v := g.adj[u][i]
			g.t.emitAt(line, "graph.inspect", "id", g.id, "u", u, "v", v)
			if !yield(v) {
				return
			}
		}
	}
}

// Inspect records that edge u-v is being examined, for algorithms that walk the edge list.
func (g *Graph) Inspect(u, v int) {
	g.t.emit("graph.inspect", "id", g.id, "u", u, "v", v)
}

// MarkNode gives a node a state until it is marked again.
func (g *Graph) MarkNode(node int, state string) {
	g.t.emit("graph.node", "id", g.id, "node", node, "state", state)
}

// MarkEdge gives edge u-v a state until it is marked again.
func (g *Graph) MarkEdge(u, v int, state string) {
	g.t.emit("graph.edge", "id", g.id, "u", u, "v", v, "state", state)
}

// SetValue shows a number beside a node, such as a distance.
func (g *Graph) SetValue(node int, value float64) {
	g.t.emit("graph.value", "id", g.id, "node", node, "value", value)
}

// ClearValue removes the number beside a node.
func (g *Graph) ClearValue(node int) {
	g.t.emit("graph.value", "id", g.id, "node", node, "value", nil)
}

// SetWeight changes the weight of edge u-v (both ways if undirected), as Weight and Edges see it.
func (g *Graph) SetWeight(u, v int, weight float64) {
	g.weight[[2]int{u, v}] = weight
	if !g.directed {
		g.weight[[2]int{v, u}] = weight
	}
	for k, e := range g.edges {
		if g.same(e, u, v) {
			g.edges[k].Weight = weight
			break
		}
	}
	g.t.emit("graph.weight", "id", g.id, "u", u, "v", v, "weight", weight)
}

// LabelEdge shows text such as "3/5" on edge u-v in place of its weight.
func (g *Graph) LabelEdge(u, v int, text string) {
	g.t.emit("graph.label", "id", g.id, "u", u, "v", v, "text", text)
}

// ClearEdgeLabel shows the weight of edge u-v again.
func (g *Graph) ClearEdgeLabel(u, v int) {
	g.t.emit("graph.label", "id", g.id, "u", u, "v", v, "text", nil)
}

// AddNode adds a node and returns its number, the next one.
func (g *Graph) AddNode(label string) int { return g.grow(label, nil, nil) }

// AddNodeAt adds a node with layout hints x and y in 0..1 and returns its number.
func (g *Graph) AddNodeAt(label string, x, y float64) int { return g.grow(label, x, y) }

func (g *Graph) grow(label string, x, y any) int {
	g.labels = append(g.labels, label)
	g.adj = append(g.adj, nil)
	node := len(g.labels) - 1
	g.t.emit("graph.add_node", "id", g.id, "node", node, "label", label, "x", x, "y", y)
	return node
}

// AddEdge adds edge u-v, after every existing edge in Edges and in the neighbour lists. The
// weight is 1 unless given: g.AddEdge(u, v, 2.5).
func (g *Graph) AddEdge(u, v int, weight ...float64) {
	w := optional("AddEdge", weight, 1)
	g.link(u, v, w)
	if len(weight) == 0 {
		g.t.emit("graph.add_edge", "id", g.id, "u", u, "v", v, "weight", 1)
	} else {
		g.t.emit("graph.add_edge", "id", g.id, "u", u, "v", v, "weight", w)
	}
}

// RemoveEdge removes edge u-v (the first one, if there are several).
func (g *Graph) RemoveEdge(u, v int) {
	k := slices.IndexFunc(g.edges, func(e Edge) bool { return g.same(e, u, v) })
	if k < 0 {
		panic("there is no such edge")
	}
	a, b := g.edges[k].U, g.edges[k].V
	g.edges = slices.Delete(g.edges, k, k+1)
	g.unlink(a, b)
	if !g.directed {
		g.unlink(b, a)
	}
	if !slices.ContainsFunc(g.edges, func(e Edge) bool { return g.same(e, u, v) }) {
		delete(g.weight, [2]int{u, v})
		if !g.directed {
			delete(g.weight, [2]int{v, u})
		}
	}
	g.t.emit("graph.remove_edge", "id", g.id, "u", u, "v", v)
}

func (g *Graph) same(e Edge, u, v int) bool {
	return (e.U == u && e.V == v) || (!g.directed && e.U == v && e.V == u)
}

func (g *Graph) unlink(from, to int) {
	i := slices.Index(g.adj[from], to)
	g.adj[from] = slices.Delete(g.adj[from], i, i+1)
}
