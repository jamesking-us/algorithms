// An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.
package orderstatistictree

import (
	"strconv"

	"algoviz"
)

// tree holds distinct integer keys in a binary search tree (not rebalanced), each node
// augmented with its subtree size.
//
// size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=. The keys
// smaller than a node's key within its subtree are exactly those in its left subtree, so
// size(node.left) says where the node's key stands among them.
type tree struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	root   *algoviz.Node
	sizes  []int           // the subtree size of each node, by node id
	marked []*algoviz.Node // nodes the last operation marked
}

func newTree(t *algoviz.Tracer) *tree {
	tr := &tree{t: t, nodes: t.Nodes("tree", "tree")}
	t.Legend("visited", "Counted as smaller")
	t.Legend("rejected", "Larger")
	return tr
}

// insert adds a key as a new leaf, then adds one to the size of every node above it. False if
// it was there.
func (tr *tree) insert(key int) bool {
	tr.clearMarks()
	if tr.root == nil {
		tr.root = tr.create(key)
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	var path []*algoviz.Node
	cur := tr.root
	for cur != nil {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key == here {
			tr.t.Note(strconv.Itoa(key) + " is already stored: nothing changes")
			tr.nodes.Drop("cur")
			return false
		}
		path = append(path, cur)
		if key < here {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	node := tr.create(key)
	if key < path[len(path)-1].Peek() {
		path[len(path)-1].SetLeft(node)
	} else {
		path[len(path)-1].SetRight(node)
	}
	tr.nodes.Pointer("cur", node)
	// Each node on the path now has one more key below it.
	for i := len(path) - 1; i >= 0; i-- {
		above := path[i]
		tr.nodes.Pointer("cur", above)
		tr.setSize(above, tr.size(above)+1)
	}
	tr.nodes.Drop("cur")
	return true
}

// selectKth returns the k-th smallest key, counting from 1, or -1 if there are fewer than k keys.
func (tr *tree) selectKth(k int) int {
	tr.clearMarks()
	if k < 1 || k > tr.size(tr.root) {
		tr.t.Note("There are " + strconv.Itoa(tr.size(tr.root)) + " keys: no key is number " + strconv.Itoa(k))
		return -1
	}
	tr.t.Set("k", k)
	cur := tr.root
	for {
		tr.nodes.Pointer("cur", cur)
		smaller := tr.size(cur.Left()) // keys below cur that are smaller than cur's key
		if k <= smaller {
			tr.mark(cur, "rejected") // this key and all to its right are too large
			cur = cur.Left()
		} else if k == smaller+1 {
			break
		} else {
			if cur.Left() != nil {
				tr.mark(cur.Left(), "visited")
			}
			tr.mark(cur, "visited")
			k -= smaller + 1 // skip this node and its left subtree
			tr.t.Set("k", k)
			cur = cur.Right()
		}
	}
	key := cur.Value()
	tr.mark(cur, "path")
	tr.nodes.Drop("cur")
	return key
}

// rank returns the key's position in sorted order, counting from 1: one more than the number
// of smaller keys stored.
func (tr *tree) rank(key int) int {
	tr.clearMarks()
	smaller := 0
	tr.t.Set("smaller", smaller)
	found := false
	cur := tr.root
	for cur != nil && !found {
		tr.nodes.Pointer("cur", cur)
		here := cur.Value()
		if key < here {
			tr.mark(cur, "rejected")
			cur = cur.Left()
		} else {
			if cur.Left() != nil {
				tr.mark(cur.Left(), "visited")
			}
			smaller += tr.size(cur.Left()) // the whole left subtree is smaller
			if key == here {
				tr.mark(cur, "path")
				found = true
			} else {
				tr.mark(cur, "visited")
				smaller += 1
				cur = cur.Right()
			}
			tr.t.Set("smaller", smaller)
		}
	}
	if tr.root != nil {
		tr.nodes.Drop("cur")
	}
	if found {
		tr.t.Note(strconv.Itoa(key) + " is number " + strconv.Itoa(smaller+1) + " in sorted order")
	} else {
		tr.t.Note(strconv.Itoa(key) + " is not stored. " + strconv.Itoa(smaller) + " keys are smaller, so it would be number " +
			strconv.Itoa(smaller+1))
	}
	return smaller + 1
}

func (tr *tree) size(node *algoviz.Node) int {
	if node == nil {
		return 0
	}
	return tr.sizes[node.ID()]
}

func (tr *tree) setSize(node *algoviz.Node, size int) {
	tr.sizes[node.ID()] = size
	node.Note("s=" + strconv.Itoa(size))
}

func (tr *tree) create(key int) *algoviz.Node {
	node := tr.nodes.Create(key)
	tr.sizes = append(tr.sizes, 1)
	node.Note("s=1")
	return node
}

func (tr *tree) mark(node *algoviz.Node, state string) {
	node.Mark(state)
	tr.marked = append(tr.marked, node)
}

func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		node.Mark("idle")
	}
	tr.marked = tr.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t)
	for _, operation := range input.Get("operations").Items() {
		argument := operation.At(1).Int()
		switch operation.At(0).Str() {
		case "insert":
			tr.insert(argument)
		case "select":
			tr.selectKth(argument)
		case "rank":
			tr.rank(argument)
		}
	}
}
