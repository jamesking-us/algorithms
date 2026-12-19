// Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.
package centroiddecomposition

import (
	"strconv"

	"algoviz"
)

const none = -1

// decomposition builds the centroid tree of a tree.
//
// A centroid of a tree of total nodes is a node whose removal leaves no piece of more than
// total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
// centroid tree: its root is the first centroid and the children of a centroid are the
// centroids of the pieces it left. Every piece is at most half the size of the one before, so
// the centroid tree is at most log2(n) + 1 levels deep.
type decomposition struct {
	t         *algoviz.Tracer
	tree      *algoviz.Graph
	n         int
	removed   []bool
	size      []int
	centroids *algoviz.Nodes
	order     []int // the centroids in the order they are found
}

func newDecomposition(t *algoviz.Tracer, tree *algoviz.Graph) *decomposition {
	n := tree.Size()
	d := &decomposition{t: t, tree: tree, n: n, removed: make([]bool, n), size: make([]int, n)}
	d.centroids = t.Nodes("centroid tree", "tree")
	t.Legend("done", "Removed centroid")
	t.Legend("rejected", "Cut")
	return d
}

// decompose builds the centroid tree of the piece that contains entry and hangs it from above
// on field.
func (d *decomposition) decompose(entry int, above *algoviz.Node, field string) *algoviz.Node {
	total := d.sizes(entry, none)
	if total > 1 {
		d.t.Note("A piece of " + strconv.Itoa(total) + " nodes: from " + d.tree.Label(entry) +
			", step towards any part of more than " + strconv.Itoa(total/2))
	}
	centroid := d.find(entry, total)
	d.removed[centroid] = true
	d.order = append(d.order, centroid)
	d.tree.MarkNode(centroid, "done")
	node := d.centroids.Create(centroid, d.tree.Label(centroid))
	if above != nil {
		above.SetChild(field, node)
	}
	var pieces []int
	for v := range d.tree.Neighbors(centroid) {
		if !d.removed[v] {
			pieces = append(pieces, v)
		}
	}
	for _, v := range pieces {
		d.tree.MarkEdge(centroid, v, "rejected") // removing the centroid cuts its edges
	}
	if len(pieces) > 0 {
		count := len(pieces)
		word := " piece"
		if count > 1 {
			word = " pieces"
		}
		d.t.Note("Remove " + d.tree.Label(centroid) + ": " + strconv.Itoa(count) + word +
			" left, none bigger than " + strconv.Itoa(total/2))
	}
	for k, v := range pieces {
		d.decompose(v, node, strconv.Itoa(k))
	}
	return node
}

// sizes returns the size of u's subtree within its piece, with the piece hung from the node
// the search began at.
func (d *decomposition) sizes(u, parent int) int {
	d.size[u] = 1
	for v := range d.tree.Neighbors(u) {
		if v != parent && !d.removed[v] {
			d.size[u] += d.sizes(v, u)
		}
	}
	d.tree.SetValue(u, float64(d.size[u]))
	return d.size[u]
}

// find walks from the entry towards a part of more than total / 2 nodes until there is none.
func (d *decomposition) find(entry, total int) int {
	u := entry
	cameFrom := none
	walked := []int{u}
	d.tree.MarkNode(u, "active")
	for {
		heavier := none
		for v := range d.tree.Neighbors(u) {
			if heavier == none && v != cameFrom && !d.removed[v] && 2*d.size[v] > total {
				heavier = v
			}
		}
		if heavier == none {
			break // every part below u is at most half, and so is the part above: total - size[u] < total / 2
		}
		cameFrom = u
		u = heavier
		walked = append(walked, u)
		d.tree.MarkNode(u, "active")
	}
	for k := 0; k+1 < len(walked); k++ {
		d.tree.MarkNode(walked[k], "idle")
	}
	return u
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tree := t.Graph("tree", input.Get("tree"))
	d := newDecomposition(t, tree)
	d.decompose(input.Get("start").Int(), nil, "")
}
