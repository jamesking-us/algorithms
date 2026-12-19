// Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.
package heavylightdecomposition

import (
	"slices"

	"algoviz"
)

const none = -1

// heavyLight answers path sums on a rooted tree whose nodes carry values.
//
// Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
// the edges to its other children are light. Heavy edges join into chains. The chains are laid
// out one after another in base, each from its top node down, so every chain, and every
// stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
// so a path from any node to the root crosses at most log2(n) light edges.
type heavyLight struct {
	t        *algoviz.Tracer
	tree     *algoviz.Graph
	values   *algoviz.Array
	n        int
	parent   []int
	depth    []int
	size     []int
	heavy    []int
	children [][]int
	head     []int // the top node of each node's chain
	pos      []int // each node's position in base
	nodeAt   []int // the node at each position of base
	base     *algoviz.Array
	prefix   *algoviz.Array
	nextPos  int
	marked   []int // nodes the last query marked
}

func filled(n, value int) []int {
	out := make([]int, n)
	for i := range out {
		out[i] = value
	}
	return out
}

func newHeavyLight(t *algoviz.Tracer, tree *algoviz.Graph, root int, values *algoviz.Array) *heavyLight {
	n := tree.Size()
	h := &heavyLight{t: t, tree: tree, values: values, n: n,
		parent: filled(n, none), depth: make([]int, n), size: make([]int, n), heavy: filled(n, none),
		children: make([][]int, n), head: make([]int, n), pos: make([]int, n), nodeAt: make([]int, n)}
	h.base = t.Array("base", make([]int, n))
	h.prefix = t.Array("prefix", make([]int, n+1))
	t.Legend("tree", "Heavy edge")
	t.Legend("pivot", "Chain head")
	h.t.Note("Depth-first: the size of every subtree (beside each node), and each node's heavy child")
	h.sizes(root)
	h.t.Note("Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)")
	h.tree.MarkNode(root, "pivot")
	h.decompose(root, root)
	h.prefixSums()
	return h
}

// pathSum returns the sum of the values on the path from u to v: one chain segment at a time.
func (h *heavyLight) pathSum(u, v int) int {
	for _, node := range h.marked {
		if h.head[node] == node {
			h.tree.MarkNode(node, "pivot")
		} else {
			h.tree.MarkNode(node, "idle")
		}
	}
	h.marked = h.marked[:0]
	h.t.Note("Path from " + h.tree.Label(u) + " to " + h.tree.Label(v))
	h.mark(u, "target")
	h.mark(v, "target")
	total := 0
	segments := 0
	for h.head[u] != h.head[v] {
		// The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
		if h.depth[h.head[u]] < h.depth[h.head[v]] {
			u, v = v, u
		}
		top := h.head[u]
		total += h.segment(h.pos[top], h.pos[u])
		segments++
		h.t.Set("segments", segments)
		u = h.parent[top] // cross the light edge above the chain
	}
	if h.depth[u] > h.depth[v] {
		u, v = v, u
	}
	h.t.Note("Both ends are on one chain now: one last stretch")
	total += h.segment(h.pos[u], h.pos[v])
	segments++
	h.t.Set("segments", segments)
	h.t.Set("sum", total)
	h.base.Range("segment", 0, -1)
	return total
}

// sizes finds the size of u's subtree, and its heavy child: the child with the largest subtree
// (the first, on a tie).
func (h *heavyLight) sizes(u int) {
	h.size[u] = 1
	for v := range h.tree.Neighbors(u) {
		if v == h.parent[u] {
			continue
		}
		h.parent[v] = u
		h.depth[v] = h.depth[u] + 1
		h.children[u] = append(h.children[u], v)
		h.sizes(v)
		h.size[u] += h.size[v]
		if h.heavy[u] == none || h.size[v] > h.size[h.heavy[u]] {
			h.heavy[u] = v
		}
	}
	h.tree.SetValue(u, float64(h.size[u]))
}

// decompose gives u the next position, continues its chain down the heavy edge, then starts a
// new chain at each light child.
func (h *heavyLight) decompose(u, head int) {
	h.head[u] = head
	h.pos[u] = h.nextPos
	h.nodeAt[h.nextPos] = u
	h.nextPos++
	h.tree.SetValue(u, float64(h.pos[u]))
	value := h.values.Get(u)
	h.base.Set(h.pos[u], value)
	if h.heavy[u] != none {
		h.tree.MarkEdge(u, h.heavy[u], "tree")
		h.decompose(h.heavy[u], head)
	}
	for _, v := range h.children[u] {
		if v != h.heavy[u] {
			h.tree.MarkNode(v, "pivot") // a light child starts a chain of its own
			h.decompose(v, v)
		}
	}
}

// prefixSums: prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads.
func (h *heavyLight) prefixSums() {
	h.t.Note("Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]")
	running := 0
	for i := 0; i < h.n; i++ {
		running += h.base.Get(i)
		h.prefix.Set(i+1, running)
	}
}

// segment returns the sum of base[lo..hi], a stretch of one chain, from two prefix sums.
func (h *heavyLight) segment(lo, hi int) int {
	h.base.Range("segment", lo, hi)
	for i := lo; i <= hi; i++ {
		h.mark(h.nodeAt[i], "path")
	}
	upper := h.prefix.Get(hi + 1)
	lower := h.prefix.Get(lo)
	return upper - lower
}

func (h *heavyLight) mark(node int, state string) {
	h.tree.MarkNode(node, state)
	if !slices.Contains(h.marked, node) {
		h.marked = append(h.marked, node)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tree := t.Graph("tree", input.Get("tree"))
	values := t.Array("values", input.Get("values").Ints())
	decomposition := newHeavyLight(t, tree, input.Get("root").Int(), values)
	for _, query := range input.Get("queries").Items() {
		decomposition.pathSum(query.At(0).Int(), query.At(1).Int())
	}
}
