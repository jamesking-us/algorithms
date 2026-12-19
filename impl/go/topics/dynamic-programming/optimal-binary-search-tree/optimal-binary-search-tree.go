// Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.
package optimalbinarysearchtree

import (
	"strconv"

	"algoviz"
)

// optimalBST finds the best search tree for keys in increasing order, where key k is searched for
// frequencies[k] times. The cost of a tree is the number of comparisons all those searches make
// together: a key at depth d, counting the root as depth 1, costs d comparisons each time it is
// looked up.
type optimalBST struct {
	keys        []int
	frequencies []int
	t           *algoviz.Tracer
	cost        *algoviz.Grid // cost[i][j]: the best tree for keys i..j
	roots       *algoviz.Grid // the key at the root of that tree
	root        [][]int       // the same root, as a position among the keys
	tree        *algoviz.Nodes
}

func newOptimalBST(keys, frequencies []int, t *algoviz.Tracer) *optimalBST {
	var labels []string
	for _, key := range keys {
		labels = append(labels, strconv.Itoa(key))
	}
	b := &optimalBST{keys: keys, frequencies: frequencies, t: t}
	b.cost = t.Table("cost", labels, labels)
	b.roots = t.Table("root", labels, labels)
	b.root = make([][]int, len(keys))
	for i := range b.root {
		b.root[i] = make([]int, len(keys))
	}
	b.tree = t.Nodes("tree", "tree")
	return b
}

// fill fills both tables, shortest ranges first, and returns the cost of the best tree for all the keys.
func (b *optimalBST) fill() int {
	n := len(b.keys)
	if n == 0 {
		return 0
	}
	before := make([]int, n+1) // before[k]: the frequencies of the first k keys added up
	for k := 0; k < n; k++ {
		before[k+1] = before[k] + b.frequencies[k]
		b.cost.Set(k, k, b.frequencies[k]) // one key: it is the root, one comparison per search
		b.roots.Set(k, k, b.keys[k])
		b.root[k][k] = k
	}

	for length := 2; length <= n; length++ {
		b.t.Set("range length", length)
		for i := 0; i+length <= n; i++ {
			j := i + length - 1
			best := -1
			for r := i; r <= j; r++ { // try each key of the range as the root
				left := 0
				if r > i {
					left = b.cost.Get(i, r-1)
				}
				right := 0
				if r < j {
					right = b.cost.Get(r+1, j)
				}
				if best == -1 || left+right < best { // on a tie the smaller key stays
					best = left + right
					b.root[i][j] = r
				}
			}
			// Under a root, every key of the range is one level deeper: one more comparison per search.
			b.cost.Set(i, j, best+before[j+1]-before[i])
			b.roots.Set(i, j, b.keys[b.root[i][j]])
		}
	}
	b.t.Set("comparisons", b.cost.Value(0, n-1))
	return b.cost.Value(0, n-1)
}

// grow hangs the best tree for keys i..j under parent: its root first, then the two sides of the root.
func (b *optimalBST) grow(i, j int, parent *algoviz.Node) {
	if i > j {
		return
	}
	r := b.root[i][j]
	b.roots.Mark(i, j, "path")
	node := b.tree.Create(b.keys[r])
	node.Note("×" + strconv.Itoa(b.frequencies[r]))
	if parent == nil {
		b.tree.Pointer("root", node)
	} else if b.keys[r] < parent.Peek() {
		parent.SetLeft(node)
	} else {
		parent.SetRight(node)
	}
	b.grow(i, r-1, node)
	b.grow(r+1, j, node)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	keys := input.Get("keys").Ints()
	best := newOptimalBST(keys, input.Get("frequencies").Ints(), t)
	best.fill()
	best.grow(0, len(keys)-1, nil)
}
