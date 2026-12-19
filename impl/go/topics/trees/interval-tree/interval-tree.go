// An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.
package intervaltree

import (
	"strconv"

	"algoviz"
)

const (
	low0  = 0 // where a node keeps the two ends of its interval
	high1 = 1
)

// show writes an interval as in captions.
func show(low, high int) string { return "[" + strconv.Itoa(low) + ", " + strconv.Itoa(high) + "]" }

// tree holds closed intervals [low, high] of integers, with queries for the ones that overlap
// a given interval.
//
// The tree is a binary search tree ordered by low (and by high among equal lows). Each node
// also stores max: the largest high among the intervals in its subtree. That one number lets a
// query rule out a whole subtree without looking inside it.
//
// Nothing here rebalances the tree: the intervals are expected in an order that keeps it
// shallow. A real one adds max to a red-black tree and repairs it in every rotation.
type tree struct {
	t      *algoviz.Tracer
	nodes  *algoviz.Nodes
	root   *algoviz.Node
	maxes  []int           // the largest end point in each node's subtree, by node id
	marked []*algoviz.Node // nodes still marked by the last query
}

func newTree(t *algoviz.Tracer) *tree {
	return &tree{t: t, nodes: t.Nodes("tree", "tree")}
}

// insert adds an interval as a leaf and raises max on the way back up. False if it was
// already there.
func (tr *tree) insert(low, high int) bool {
	tr.clearMarks()
	if tr.root == nil {
		tr.root = tr.create(low, high)
		tr.nodes.Pointer("root", tr.root)
		return true
	}
	// Walk down as in any binary search tree, remembering the path.
	var path []*algoviz.Node
	goesLeft := false
	cur := tr.root
	for cur != nil {
		tr.nodes.Pointer("cur", cur)
		start := cur.Key(low0)
		end := cur.PeekKey(high1)
		if low == start && high == end {
			tr.nodes.Drop("cur")
			return false
		}
		path = append(path, cur)
		goesLeft = low < start || (low == start && high < end)
		if goesLeft {
			cur = cur.Left()
		} else {
			cur = cur.Right()
		}
	}
	node := tr.create(low, high)
	if goesLeft {
		path[len(path)-1].SetLeft(node)
	} else {
		path[len(path)-1].SetRight(node)
	}
	tr.nodes.Drop("cur")

	// Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
	for len(path) > 0 && tr.maxOf(path[len(path)-1]) < high {
		above := path[len(path)-1]
		path = path[:len(path)-1]
		tr.maxes[above.ID()] = high
		above.Note("max " + strconv.Itoa(high))
	}
	return true
}

// findOverlap returns one stored interval that overlaps [low, high], or nil. A single walk
// down the tree.
func (tr *tree) findOverlap(low, high int) *algoviz.Node {
	tr.clearMarks()
	if tr.root == nil {
		return nil
	}
	tr.t.Set("query", show(low, high))
	cur := tr.root
	var found *algoviz.Node
	for cur != nil && found == nil {
		tr.nodes.Pointer("cur", cur)
		start := cur.Key(low0)
		end := cur.Key(high1)
		if start <= high && low <= end {
			found = cur
		} else if cur.Left() != nil && tr.maxOf(cur.Left()) >= low {
			// Something on the left ends at or after low. If even that does not overlap, it starts
			// after high, and everything on the right starts later still.
			if cur.Right() != nil {
				tr.t.Note("The left subtree reaches " + strconv.Itoa(tr.maxOf(cur.Left())) +
					", as far as the query: if nothing there overlaps, nothing on the right can, so the right subtree " +
					"is skipped")
				tr.reject(cur.Right())
			}
			cur = cur.Left()
		} else {
			if cur.Left() != nil {
				tr.t.Note("The left subtree reaches only " + strconv.Itoa(tr.maxOf(cur.Left())) +
					": every interval there ends before " + strconv.Itoa(low) + ", so the whole subtree is skipped")
				tr.reject(cur.Left())
			}
			cur = cur.Right()
		}
	}
	if found != nil {
		tr.t.Note(show(found.PeekKey(low0), found.PeekKey(high1)) + " overlaps " + show(low, high))
		tr.accept(found)
	} else {
		tr.t.Note("The walk fell off the tree: nothing overlaps " + show(low, high))
	}
	tr.nodes.Drop("cur")
	return found
}

// findAll returns every stored interval that overlaps [low, high], in increasing order of low.
func (tr *tree) findAll(low, high int) []*algoviz.Node {
	tr.clearMarks()
	var found []*algoviz.Node
	if tr.root == nil {
		return found
	}
	tr.t.Set("query", show(low, high))
	tr.collect(tr.root, low, high, &found)
	tr.nodes.Drop("cur")
	tr.t.Set("overlaps", len(found))
	return found
}

func (tr *tree) maxOf(node *algoviz.Node) int { return tr.maxes[node.ID()] }

// intervals returns the intervals in increasing order, untraced.
func (tr *tree) intervals() [][2]int {
	var intervals [][2]int
	var stack []*algoviz.Node
	node := tr.root
	for len(stack) > 0 || node != nil {
		for node != nil {
			stack = append(stack, node)
			node = node.Left()
		}
		node = stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		intervals = append(intervals, [2]int{node.PeekKey(low0), node.PeekKey(high1)})
		node = node.Right()
	}
	return intervals
}

// collect adds the overlapping intervals of this subtree to found, in order, skipping what
// cannot overlap.
func (tr *tree) collect(node *algoviz.Node, low, high int, found *[]*algoviz.Node) {
	if node == nil {
		return
	}
	if tr.maxOf(node) < low {
		tr.t.Note("The subtree under " + show(node.PeekKey(low0), node.PeekKey(high1)) + " reaches only " +
			strconv.Itoa(tr.maxOf(node)) + ": every interval in it ends before " + strconv.Itoa(low) +
			", so it is skipped")
		tr.reject(node)
		return
	}
	tr.collect(node.Left(), low, high, found)
	tr.nodes.Pointer("cur", node)
	start := node.Key(low0)
	end := node.Key(high1)
	if start <= high && low <= end {
		tr.accept(node)
		*found = append(*found, node)
	}
	if start <= high {
		tr.collect(node.Right(), low, high, found)
	} else if node.Right() != nil {
		tr.t.Note(show(start, end) + " starts after " + strconv.Itoa(high) +
			", and everything to its right starts later still: the right subtree is skipped")
		tr.reject(node.Right())
	}
}

// create makes a new leaf holding the two ends of its interval. The largest end point below
// it is its own.
func (tr *tree) create(low, high int) *algoviz.Node {
	tr.maxes = append(tr.maxes, high)
	node := tr.nodes.CreateKeys([]int{low, high})
	node.Note("max " + strconv.Itoa(high))
	return node
}

// accept marks a node whose interval is part of the answer.
func (tr *tree) accept(node *algoviz.Node) {
	node.Mark("path")
	tr.marked = append(tr.marked, node)
}

// reject marks the top of a subtree that a query ruled out without entering it.
func (tr *tree) reject(node *algoviz.Node) {
	node.Mark("rejected")
	tr.marked = append(tr.marked, node)
}

// clearMarks removes the marks the last query left.
func (tr *tree) clearMarks() {
	for _, node := range tr.marked {
		node.Mark("idle")
	}
	tr.marked = tr.marked[:0]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tr := newTree(t)
	for _, operation := range input.Get("operations").Items() {
		low := operation.At(1).Int()
		high := operation.At(2).Int()
		switch operation.At(0).Str() {
		case "insert":
			tr.insert(low, high)
		case "find_overlap":
			tr.findOverlap(low, high)
		case "find_all":
			tr.findAll(low, high)
		}
	}
}
