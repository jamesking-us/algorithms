// Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.
package graphrepresentations

import (
	"strings"

	"algoviz"
)

// buildMatrix makes one row and one column per node: matrix[u][v] is 1 when there is an edge
// from u to v.
func buildMatrix(g *algoviz.Graph, t *algoviz.Tracer) *algoviz.Grid {
	n := g.Size()
	var labels []string
	for u := 0; u < n; u++ {
		labels = append(labels, g.Label(u))
	}
	matrix := t.Table("matrix", labels, labels)
	for u := 0; u < n; u++ {
		for v := 0; v < n; v++ {
			matrix.Set(u, v, 0) // every pair of nodes gets a cell, edge or no edge
		}
	}
	return matrix
}

// buildLists makes one list per node, empty to begin with: lists[u] will hold the neighbours of u.
func buildLists(g *algoviz.Graph, t *algoviz.Tracer) *algoviz.Buckets {
	return t.Buckets("lists", g.Size())
}

// addEdge records the edge from u to v in both structures. An undirected edge is recorded both
// ways.
func addEdge(matrix *algoviz.Grid, lists *algoviz.Buckets, u, v int, directed bool) {
	matrix.Set(u, v, 1)
	lists.Put(u, v)
	if !directed {
		matrix.Set(v, u, 1)
		lists.Put(v, u)
	}
}

// matrixHasEdge reports whether there is an edge from u to v. One cell answers it.
func matrixHasEdge(matrix *algoviz.Grid, u, v int) bool {
	return matrix.Get(u, v) == 1
}

// listPosition returns where v is in the list of u, or -1 if there is no edge from u to v. It
// scans the list.
func listPosition(lists *algoviz.Buckets, u, v int) int {
	lists.Probe(u)
	for i := 0; i < lists.Size(u); i++ {
		if lists.Key(u, i) == v {
			return i
		}
	}
	return -1
}

// matrixNeighbours returns the neighbours of u: every column of row u has to be read.
func matrixNeighbours(matrix *algoviz.Grid, u int) []int {
	var neighbours []int
	for v := 0; v < matrix.Cols(); v++ {
		if matrix.Get(u, v) == 1 {
			neighbours = append(neighbours, v)
		}
	}
	return neighbours
}

// listNeighbours returns the neighbours of u: its list is the answer.
func listNeighbours(lists *algoviz.Buckets, u int) []int {
	lists.Probe(u)
	var neighbours []int
	for i := 0; i < lists.Size(u); i++ {
		neighbours = append(neighbours, lists.Key(u, i))
	}
	return neighbours
}

// names returns the labels of some nodes as one piece of text, for display.
func names(g *algoviz.Graph, nodes []int) string {
	var labels []string
	for _, v := range nodes {
		labels = append(labels, g.Label(v))
	}
	if len(labels) == 0 {
		return "none"
	}
	return strings.Join(labels, " ")
}

// askEdge answers "is there an edge from u to v?" with each structure and shows what each one
// read.
func askEdge(g *algoviz.Graph, matrix *algoviz.Grid, lists *algoviz.Buckets, t *algoviz.Tracer, u, v int) bool {
	t.Set("question", "edge "+g.Label(u)+" to "+g.Label(v)+"?")
	g.MarkNode(u, "active")
	g.MarkNode(v, "target")
	found := matrixHasEdge(matrix, u, v)
	t.Set("matrix cells read", 1)
	position := listPosition(lists, u, v)
	if position != -1 {
		t.Set("list entries read", position+1)
	} else {
		t.Set("list entries read", lists.Size(u))
	}
	if found {
		t.Set("answer", "yes")
	} else {
		t.Set("answer", "no")
	}
	g.MarkNode(u, "idle")
	g.MarkNode(v, "idle")
	return found
}

// askNeighbours answers "who are the neighbours of u?" with each structure and shows what each
// one read.
func askNeighbours(g *algoviz.Graph, matrix *algoviz.Grid, lists *algoviz.Buckets, t *algoviz.Tracer, u int) []int {
	t.Set("question", "neighbours of "+g.Label(u)+"?")
	g.MarkNode(u, "active")
	fromMatrix := matrixNeighbours(matrix, u)
	t.Set("matrix cells read", matrix.Cols())
	fromLists := listNeighbours(lists, u)
	t.Set("list entries read", len(fromLists))
	for _, v := range fromLists {
		g.MarkNode(v, "frontier")
	}
	t.Set("answer", names(g, fromLists))
	for _, v := range fromLists {
		g.MarkNode(v, "idle")
	}
	g.MarkNode(u, "idle")
	return fromMatrix
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	g := t.Graph("g", input.Get("graph"))
	matrix := buildMatrix(g, t)
	lists := buildLists(g, t)
	for _, edge := range g.Edges() {
		g.MarkEdge(edge.U, edge.V, "done")
		addEdge(matrix, lists, edge.U, edge.V, g.Directed())
	}
	for _, query := range input.Get("edge_queries").Items() {
		askEdge(g, matrix, lists, t, query.At(0).Int(), query.At(1).Int())
	}
	for _, query := range input.Get("neighbour_queries").Items() {
		askNeighbours(g, matrix, lists, t, query.Int())
	}
}
