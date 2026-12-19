// Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.
package lowestcommonancestor

import (
	"slices"
	"strconv"

	"algoviz"
)

// levelsFor is the number of rows: jumps of 1, 2, ..., 2^(levels - 1) add up to at least
// n - 1, the deepest depth.
func levelsFor(n int) int {
	levels := 1
	for (1 << levels) < n {
		levels++
	}
	return levels
}

func rowLabels(levels int) []string {
	var rows []string
	for k := 0; k < levels; k++ {
		rows = append(rows, strconv.Itoa(1<<k)+" up")
	}
	return rows
}

func nodeLabels(tree *algoviz.Graph) []string {
	var labels []string
	for v := 0; v < tree.Size(); v++ {
		labels = append(labels, tree.Label(v))
	}
	return labels
}

// binaryLifting answers lowest-common-ancestor queries on a rooted tree.
//
// up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a jump
// past the top stops at the root. Each row follows from the row above:
// up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
type binaryLifting struct {
	t      *algoviz.Tracer
	tree   *algoviz.Graph
	n      int
	levels int
	up     *algoviz.Grid
	depths []int
	marked []int // nodes the last query marked
}

func newBinaryLifting(t *algoviz.Tracer, tree *algoviz.Graph, root int) *binaryLifting {
	b := &binaryLifting{t: t, tree: tree, n: tree.Size()}
	b.levels = levelsFor(b.n)
	b.up = t.Table("up", rowLabels(b.levels), nodeLabels(tree))
	b.depths = make([]int, b.n)
	b.parents(root)
	b.fill()
	return b
}

// lca returns the deepest node that is an ancestor of both a and b (a node counts as its own
// ancestor).
func (b *binaryLifting) lca(x, y int) int {
	for _, node := range b.marked {
		b.tree.MarkNode(node, "idle")
	}
	b.marked = b.marked[:0]
	b.t.Note("Lowest common ancestor of " + b.tree.Label(x) + " and " + b.tree.Label(y))
	b.mark(x, "active")
	b.mark(y, "active")
	if b.depth(x) < b.depth(y) {
		x, y = y, x // let x be the deeper one
	}
	diff := b.depth(x) - b.depth(y)
	if diff > 0 {
		b.t.Note(b.tree.Label(x) + " is " + strconv.Itoa(diff) + " levels deeper: lift it by the powers of two that add up to " +
			strconv.Itoa(diff))
	}
	for k := 0; k < b.levels; k++ {
		if (diff>>k)&1 != 0 {
			above := b.up.Get(k, x)
			b.climb(x, above)
			x = above
		}
	}
	if x == y {
		b.t.Note("They meet: one node was an ancestor of the other")
	} else {
		b.t.Note("Same depth, different nodes: lift both by each power of two, largest first, unless they would meet")
		for k := b.levels - 1; k >= 0; k-- {
			aboveX := b.up.Get(k, x)
			aboveY := b.up.Get(k, y)
			if aboveX != aboveY { // still below the meeting point: take the jump
				b.climb(x, aboveX)
				b.climb(y, aboveY)
				x = aboveX
				y = aboveY
			}
		}
		parent := b.up.Get(0, x) // x and y are now children of the answer
		b.mark(x, "visited")
		b.mark(y, "visited")
		x = parent
	}
	b.mark(x, "path")
	b.t.Set("lca", b.tree.Label(x))
	return x
}

// parents goes breadth-first from the root: every node's depth (beside it) and parent (row 1 up).
func (b *binaryLifting) parents(root int) {
	b.t.Note("Breadth-first from the root: the depth of each node, and its parent in row 1 up")
	queue := b.t.Queue("queue", "tree")
	seen := make([]bool, b.n)
	seen[root] = true
	b.tree.SetValue(root, 0)
	b.up.Set(0, root, root) // the root is its own parent
	queue.Push(root)
	for !queue.Empty() {
		u := queue.Pop()
		for v := range b.tree.Neighbors(u) {
			if !seen[v] {
				seen[v] = true
				b.depths[v] = b.depth(u) + 1
				b.tree.SetValue(v, float64(b.depth(v)))
				b.up.Set(0, v, u)
				queue.Push(v)
			}
		}
	}
}

// fill makes row k from row k - 1: going up 2^k is going up 2^(k-1) twice.
func (b *binaryLifting) fill() {
	for k := 1; k < b.levels; k++ {
		b.t.Note("Row " + strconv.Itoa(1<<k) + " up: " + strconv.Itoa(1<<(k-1)) + " up, then " +
			strconv.Itoa(1<<(k-1)) + " up again from there")
		for v := 0; v < b.n; v++ {
			halfway := b.up.Get(k-1, v)
			above := b.up.Get(k-1, halfway)
			b.up.Set(k, v, above)
		}
	}
}

func (b *binaryLifting) depth(v int) int { return b.depths[v] }

// climb shows a climber leaving one node for another.
func (b *binaryLifting) climb(oldNode, newNode int) {
	b.mark(oldNode, "visited")
	b.mark(newNode, "active")
}

func (b *binaryLifting) mark(node int, state string) {
	b.tree.MarkNode(node, state)
	if !slices.Contains(b.marked, node) {
		b.marked = append(b.marked, node)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tree := t.Graph("tree", input.Get("tree"))
	lifting := newBinaryLifting(t, tree, input.Get("root").Int())
	for _, query := range input.Get("queries").Items() {
		lifting.lca(query.At(0).Int(), query.At(1).Int())
	}
}
