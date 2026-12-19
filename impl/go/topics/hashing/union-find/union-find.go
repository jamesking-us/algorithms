// Disjoint sets (union-find): a forest in which each tree is one set, named by its root.
package unionfind

import (
	"algoviz"
	"strconv"
)

type unionFind struct {
	t        *algoviz.Tracer
	nodes    *algoviz.Nodes
	bySize   bool
	compress bool
	elements []*algoviz.Node
	sizes    []int // elements in the tree under each root; stale for other nodes
}

// newUnionFind makes elements 0..count-1, each alone in its own set. The flags switch the
// optimisations.
func newUnionFind(t *algoviz.Tracer, count int, bySize, compress bool) *unionFind {
	u := &unionFind{t: t, nodes: t.Nodes("sets", "tree"), bySize: bySize, compress: compress}
	u.elements = make([]*algoviz.Node, count)
	u.sizes = make([]int, count)
	for x := 0; x < count; x++ {
		u.elements[x] = u.nodes.Create(x)
		u.sizes[x] = 1
	}
	return u
}

// find returns the root of the tree that holds x. Two elements are in one set if their roots match.
func (u *unionFind) find(x int) int {
	cur := u.elements[x]
	u.nodes.Pointer("cur", cur)
	for cur.Parent() != nil {
		cur = cur.Parent()
		u.nodes.Pointer("cur", cur)
	}
	root := cur
	if u.compress {
		// Path compression: point every node that was passed straight at the root.
		node := u.elements[x]
		for node != root && node.Parent() != root {
			above := node.Parent()
			node.SetParent(root)
			node = above
		}
	}
	u.nodes.Drop("cur")
	return root.Peek()
}

// union merges the sets that hold a and b. It returns false if they were already one set.
func (u *unionFind) union(a, b int) bool {
	rootA := u.find(a)
	rootB := u.find(b)
	if rootA == rootB {
		u.t.Note(strconv.Itoa(a) + " and " + strconv.Itoa(b) + " have the same root: they are already in one set")
		return false
	}
	small := rootA // without union by size, a's tree always goes under b's
	large := rootB
	if u.bySize {
		if u.sizes[rootA] > u.sizes[rootB] {
			small = rootB
			large = rootA
		}
		u.t.Note("Union by size: root " + strconv.Itoa(small) + " (size " + strconv.Itoa(u.sizes[small]) +
			") goes under root " + strconv.Itoa(large) + " (size " + strconv.Itoa(u.sizes[large]) + ")")
	}
	u.elements[small].SetParent(u.elements[large])
	u.sizes[large] += u.sizes[small]
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	sets := newUnionFind(t, input.Get("size").Int(), input.Get("union_by_size").Bool(), input.Get("path_compression").Bool())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		a := operation.At(1).Int()
		switch name {
		case "union":
			b := operation.At(2).Int()
			t.Note("Union " + strconv.Itoa(a) + " and " + strconv.Itoa(b))
			sets.union(a, b)
		case "find":
			t.Note("Find " + strconv.Itoa(a))
			sets.find(a)
		default:
			panic("unknown operation: " + name)
		}
	}
}
