// An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.
package rtree

import (
	"slices"
	"strconv"

	"algoviz"
)

type rect [4]int // x_lo, y_lo, x_hi, y_hi

func area(r rect) int { return (r[2] - r[0]) * (r[3] - r[1]) }

func join(a, b rect) rect {
	return rect{min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])}
}

// enlargement is how much the box's area grows if it has to cover r as well.
func enlargement(box, r rect) int { return area(join(box, r)) - area(box) }

// overlaps reports whether two rectangles share a point; touching edges count.
func overlaps(a, b rect) bool { return a[0] <= b[2] && b[0] <= a[2] && a[1] <= b[3] && b[1] <= a[3] }

func corners(r rect) [][2]float64 {
	x0, y0, x1, y1 := float64(r[0]), float64(r[1]), float64(r[2]), float64(r[3])
	return [][2]float64{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}
}

func rectName(i int) string { return "R" + strconv.Itoa(i+1) }

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// node is a node of the R-tree: up to capacity entries, rectangles in a leaf and nodes above.
type node struct {
	number  int
	name    string
	leaf    bool
	box     *algoviz.Node // how the node is drawn in the tree
	entries []int         // rectangle numbers in a leaf, node numbers above
	parent  *node
	mbr     rect // the bounding box of the entries
}

// rTree is Guttman's R-tree with the quadratic split.
//
// A node holds at most capacity entries and, unless it is the root, at least capacity / 2. A
// new rectangle goes down to the leaf whose box grows least to take it. A node that overflows
// is split in two, and the split may climb to the root, which is how the tree grows taller:
// from the top, so that every leaf stays at the same depth.
type rTree struct {
	t        *algoviz.Tracer
	plane    *algoviz.Plane
	capacity int
	minimum  int
	tree     *algoviz.Nodes
	rects    []rect
	items    []*algoviz.Node // each rectangle's box in the tree
	points   []int           // each rectangle's label in the plane
	nodes    []*node
	root     *node
	marked   []*algoviz.Node // boxes the last operation marked
	found    []int           // rectangles the last search found
	skipped  []*node         // nodes the last search skipped
}

func newRTree(t *algoviz.Tracer, plane *algoviz.Plane, capacity int) *rTree {
	rt := &rTree{t: t, plane: plane, capacity: capacity, minimum: capacity / 2, tree: t.Nodes("tree", "tree")}
	rt.root = rt.newNode(true)
	rt.tree.Pointer("root", rt.root.box)
	t.Legend("frontier", "Node box")
	return rt
}

func (rt *rTree) insert(r rect) {
	rt.clearMarks()
	i := len(rt.rects)
	rt.rects = append(rt.rects, r)
	rt.plane.Path(rectName(i), corners(r), true, nil)
	rt.points = append(rt.points, rt.plane.AddPoint(float64(r[0]+r[2])/2.0, float64(r[1]+r[3])/2.0, rectName(i), "dot"))
	rt.items = append(rt.items, rt.tree.Create(i, rectName(i)))
	leaf := rt.chooseLeaf(r)
	leaf.entries = append(leaf.entries, i)
	rt.show(leaf)
	var sibling *node
	if len(leaf.entries) > rt.capacity {
		sibling = rt.split(leaf)
	}
	rt.adjust(leaf, sibling)
}

// search returns every rectangle that meets q: only nodes whose box meets q are opened.
func (rt *rTree) search(q rect) []int {
	rt.clearMarks()
	rt.t.Note("Search: open only the nodes whose box meets the query")
	rt.plane.Path("query", corners(q), true, "target")
	var found []int
	rt.mark(rt.root.box, "active")
	rt.searchIn(rt.root, q, &found)
	rt.found = found
	rt.t.Set("found", len(found))
	return found
}

func (rt *rTree) newNode(leaf bool) *node {
	number := len(rt.nodes)
	name := "N" + strconv.Itoa(number+1)
	n := &node{number: number, name: name, leaf: leaf, box: rt.tree.Create(number, name)}
	rt.nodes = append(rt.nodes, n)
	return n
}

func (rt *rTree) entryRect(n *node, entry int) rect {
	if n.leaf {
		return rt.rects[entry]
	}
	return rt.nodes[entry].mbr
}

func (rt *rTree) entryBox(n *node, entry int) *algoviz.Node {
	if n.leaf {
		return rt.items[entry]
	}
	return rt.nodes[entry].box
}

func (rt *rTree) entryName(n *node, entry int) string {
	if n.leaf {
		return rectName(entry)
	}
	return rt.nodes[entry].name
}

// chooseLeaf goes from the root down, taking the child whose box grows least; on a tie the
// smaller box, then the first.
func (rt *rTree) chooseLeaf(r rect) *node {
	n := rt.root
	rt.mark(n.box, "active")
	for !n.leaf {
		best := -1
		bestGrowth := 0
		bestArea := 0
		growths := ""
		for _, child := range n.entries {
			mbr := rt.nodes[child].mbr
			growth := enlargement(mbr, r)
			if growths != "" {
				growths += ", "
			}
			growths += rt.nodes[child].name + " +" + strconv.Itoa(growth)
			if best < 0 || growth < bestGrowth || (growth == bestGrowth && area(mbr) < bestArea) {
				best = child
				bestGrowth = growth
				bestArea = area(mbr)
			}
		}
		rt.t.Note("Choose a child of " + n.name + " by growth in area: " + growths)
		n = rt.nodes[best]
		rt.mark(n.box, "active")
	}
	return n
}

// split is the quadratic split: the two entries that would waste the most space together
// start two groups.
func (rt *rTree) split(n *node) *node {
	entries := slices.Clone(n.entries)
	count := len(entries)
	seedA := -1
	seedB := -1
	worst := 0
	for a := 0; a < count; a++ {
		for b := a + 1; b < count; b++ {
			ra := rt.entryRect(n, entries[a])
			rb := rt.entryRect(n, entries[b])
			waste := area(join(ra, rb)) - area(ra) - area(rb)
			if seedA < 0 || waste > worst {
				seedA = a
				seedB = b
				worst = waste
			}
		}
	}
	rt.t.Note(n.name + " has " + strconv.Itoa(count) + " entries, one too many: split it. " +
		rt.entryName(n, entries[seedA]) + " and " + rt.entryName(n, entries[seedB]) +
		" would waste the most area in one box (" + strconv.Itoa(worst) + "): they start the two groups")
	groupA := []int{entries[seedA]}
	groupB := []int{entries[seedB]}
	boxA := rt.entryRect(n, entries[seedA])
	boxB := rt.entryRect(n, entries[seedB])
	var rest []int
	for k := 0; k < count; k++ {
		if k != seedA && k != seedB {
			rest = append(rest, entries[k])
		}
	}
	for len(rest) > 0 {
		// A group that needs every remaining entry to reach the minimum takes them all.
		if len(groupA)+len(rest) == rt.minimum {
			for _, e := range rest {
				groupA = append(groupA, e)
				boxA = join(boxA, rt.entryRect(n, e))
			}
			break
		}
		if len(groupB)+len(rest) == rt.minimum {
			for _, e := range rest {
				groupB = append(groupB, e)
				boxB = join(boxB, rt.entryRect(n, e))
			}
			break
		}
		// Next, the entry that cares most which group it joins.
		pick := 0
		bestGap := -1
		for k := range rest {
			r := rt.entryRect(n, rest[k])
			gap := abs(enlargement(boxA, r) - enlargement(boxB, r))
			if gap > bestGap {
				pick = k
				bestGap = gap
			}
		}
		e := rest[pick]
		rest = slices.Delete(rest, pick, pick+1)
		r := rt.entryRect(n, e)
		growA := enlargement(boxA, r)
		growB := enlargement(boxB, r)
		var toA bool
		if growA != growB {
			toA = growA < growB // the group whose box grows less
		} else if area(boxA) != area(boxB) {
			toA = area(boxA) < area(boxB) // then the smaller box
		} else {
			toA = len(groupA) <= len(groupB) // then the smaller group
		}
		if toA {
			groupA = append(groupA, e)
			boxA = join(boxA, r)
		} else {
			groupB = append(groupB, e)
			boxB = join(boxB, r)
		}
	}
	sibling := rt.newNode(n.leaf)
	n.entries = groupA
	sibling.entries = groupB
	rt.show(n)
	rt.show(sibling)
	return sibling
}

// adjust walks back up: each parent's box grows to cover its children, and takes in the
// sibling of a split.
func (rt *rTree) adjust(n, sibling *node) {
	for n != rt.root {
		parent := n.parent
		if sibling != nil {
			parent.entries = append(parent.entries, sibling.number)
		}
		rt.show(parent)
		sibling = nil
		if len(parent.entries) > rt.capacity {
			sibling = rt.split(parent)
		}
		n = parent
	}
	if sibling != nil {
		// The root split: a new root above the two halves makes the tree one level taller.
		rt.t.Note("The root split: a new root holds the two halves, and every leaf is one level deeper")
		root := rt.newNode(false)
		root.entries = []int{n.number, sibling.number}
		rt.root = root
		rt.show(root)
		rt.tree.Pointer("root", root.box)
	}
}

// show recomputes a node's box from its entries and redraws it, in the plane and in the tree.
func (rt *rTree) show(n *node) {
	box := rt.entryRect(n, n.entries[0])
	for k := 1; k < len(n.entries); k++ {
		box = join(box, rt.entryRect(n, n.entries[k]))
	}
	n.mbr = box
	if !n.leaf {
		for _, e := range n.entries {
			rt.nodes[e].parent = n
		}
	}
	rt.plane.Path(n.name, corners(box), true, "frontier")
	var children []*algoviz.Node
	for _, e := range n.entries {
		children = append(children, rt.entryBox(n, e))
	}
	n.box.SetChildren(children)
}

func (rt *rTree) searchIn(n *node, q rect, found *[]int) {
	for _, e := range n.entries {
		r := rt.entryRect(n, e)
		if !overlaps(r, q) {
			rt.mark(rt.entryBox(n, e), "rejected") // nothing inside this box can meet q
			if n.leaf {
				rt.plane.Mark(rt.points[e], "rejected")
			} else {
				rt.skipped = append(rt.skipped, rt.nodes[e])
				rt.plane.Path(rt.nodes[e].name, corners(r), true, "rejected")
			}
		} else if n.leaf {
			rt.mark(rt.items[e], "path")
			rt.plane.Mark(rt.points[e], "path")
			rt.plane.Path(rectName(e), corners(r), true, "path")
			*found = append(*found, e)
		} else {
			rt.mark(rt.nodes[e].box, "active")
			rt.searchIn(rt.nodes[e], q, found)
		}
	}
}

func (rt *rTree) mark(box *algoviz.Node, state string) {
	box.Mark(state)
	rt.marked = append(rt.marked, box)
}

// clearMarks undoes what the last operation marked, in the tree and in the plane.
func (rt *rTree) clearMarks() {
	for _, box := range rt.marked {
		box.Mark("idle")
	}
	rt.marked = rt.marked[:0]
	if len(rt.found) > 0 || len(rt.skipped) > 0 {
		rt.plane.MarkAll(rt.points, "idle")
	}
	for _, e := range rt.found {
		rt.plane.Path(rectName(e), corners(rt.rects[e]), true, nil)
	}
	for _, n := range rt.skipped {
		rt.plane.Path(n.name, corners(n.mbr), true, "frontier")
	}
	rt.found = nil
	rt.skipped = nil
}

func toRect(r algoviz.JSON) rect {
	return rect{r.At(0).Int(), r.At(1).Int(), r.At(2).Int(), r.At(3).Int()}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	tree := newRTree(t, plane, input.Get("capacity").Int())
	for _, r := range input.Get("rectangles").Items() {
		tree.insert(toRect(r))
	}
	for _, q := range input.Get("searches").Items() {
		tree.search(toRect(q))
	}
}
