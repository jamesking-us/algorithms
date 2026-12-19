// A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.
package kdtree

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	axisX = 0
	axisY = 1
	steps = 36 // corners of the polygon drawn for a circle
)

const turn = 6.283185307179586 / steps

type box [4]int // x_lo, y_lo, x_hi, y_hi

// at is a position in the plane.
func at(x, y int) [2]float64 { return [2]float64{float64(x), float64(y)} }

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// circle is a circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
func circle(cx, cy, px, py float64) [][2]float64 {
	dx := px - cx
	dy := py - cy
	var corners [][2]float64
	for k := 0; k < steps; k++ {
		c := fmath.Cos(float64(k) * turn)
		s := fmath.Sin(float64(k) * turn)
		corners = append(corners, [2]float64{cx + (dx*c - dy*s), cy + (dx*s + dy*c)})
	}
	return corners
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// kdTree holds points in a 2-d tree. A node at even depth splits its cell with a vertical line
// through its point and compares x; a node at odd depth splits with a horizontal line and
// compares y. Points on the low side of the line (equal coordinates included) are in the left
// subtree, points on the high side in the right subtree.
type kdTree struct {
	t        *algoviz.Tracer
	plane    *algoviz.Plane
	xs, ys   []int
	nodes    *algoviz.Nodes
	root     *algoviz.Node
	point    []int          // the point each node holds, by node number
	axis     []int          // the coordinate each node compares
	line     [][][2]float64 // each node's splitting line, for drawing
	measured int
	pruned   int
	best     int
	bestD2   int
}

func newKdTree(t *algoviz.Tracer, plane *algoviz.Plane, xs, ys []int) *kdTree {
	return &kdTree{t: t, plane: plane, xs: xs, ys: ys, nodes: t.Nodes("tree", "tree"), best: -1}
}

func (kd *kdTree) coord(p, axis int) int {
	if axis == axisX {
		return kd.xs[p]
	}
	return kd.ys[p]
}

// -- building ---------------------------------------------------------------------

// build builds the tree over the points. b is the plane: x_lo, y_lo, x_hi, y_hi.
func (kd *kdTree) build(points []int, b box) {
	kd.root = kd.buildCell(points, 0, b, nil, "")
	kd.nodes.Pointer("root", kd.root)
}

// -- nearest neighbour ------------------------------------------------------------

// nearest returns the point nearest to (qx, qy), which is point q of the plane. Squared
// distances only.
func (kd *kdTree) nearest(q, qx, qy int) int {
	kd.best = -1
	kd.bestD2 = 0
	kd.nearestIn(kd.root, q, qx, qy)
	kd.nodes.Drop("cur")
	return kd.best
}

// -- range search -----------------------------------------------------------------

// search returns every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
func (kd *kdTree) search(b box) []int {
	var found []int
	kd.searchIn(kd.root, b, &found)
	kd.nodes.Drop("cur")
	return found
}

// buildCell makes the subtree for the points in one cell and hangs it from parent on side.
func (kd *kdTree) buildCell(points []int, depth int, b box, parent *algoviz.Node, side string) *algoviz.Node {
	if len(points) == 0 {
		return nil
	}
	axis := depth % 2
	kd.plane.MarkAll(points, "frontier")
	// The median in this coordinate; ties are broken by the other coordinate, then by number.
	ordered := slices.Clone(points)
	slices.SortFunc(ordered, func(a, c int) int {
		return cmp.Or(cmp.Compare(kd.coord(a, axis), kd.coord(c, axis)),
			cmp.Compare(kd.coord(a, 1-axis), kd.coord(c, 1-axis)), cmp.Compare(a, c))
	})
	middle := len(ordered) / 2
	p := ordered[middle]
	kd.plane.Mark(p, "pivot")
	xLo, yLo, xHi, yHi := b[0], b[1], b[2], b[3]
	var line [][2]float64
	var lowBox, highBox box
	if axis == axisX {
		line = [][2]float64{at(kd.xs[p], yLo), at(kd.xs[p], yHi)}
		lowBox = box{xLo, yLo, kd.xs[p], yHi}
		highBox = box{kd.xs[p], yLo, xHi, yHi}
	} else {
		line = [][2]float64{at(xLo, kd.ys[p]), at(xHi, kd.ys[p])}
		lowBox = box{xLo, yLo, xHi, kd.ys[p]}
		highBox = box{xLo, kd.ys[p], xHi, yHi}
	}
	kd.plane.Path("split "+name(p), line, false, nil)

	node := kd.nodes.Create(p, name(p))
	if axis == axisX {
		node.Note("x")
	} else {
		node.Note("y")
	}
	kd.point = append(kd.point, p)
	kd.axis = append(kd.axis, axis)
	kd.line = append(kd.line, line)
	if parent != nil {
		parent.SetChild(side, node)
	}
	kd.plane.Mark(p, "done")

	kd.buildCell(ordered[:middle], depth+1, lowBox, node, "left")
	kd.buildCell(ordered[middle+1:], depth+1, highBox, node, "right")
	return node
}

func (kd *kdTree) distance2(p, qx, qy int) int {
	dx := kd.xs[p] - qx
	dy := kd.ys[p] - qy
	return dx*dx + dy*dy
}

func (kd *kdTree) nearestIn(node *algoviz.Node, q, qx, qy int) {
	if node == nil {
		return
	}
	p := kd.point[node.ID()]
	axis := kd.axis[node.ID()]
	kd.nodes.Pointer("cur", node)
	kd.plane.Pair(q, p)
	d2 := kd.distance2(p, qx, qy)
	kd.measured++
	kd.t.Set("measured", kd.measured)
	if kd.best < 0 || d2 < kd.bestD2 {
		if kd.best >= 0 {
			kd.plane.Mark(kd.best, "visited")
		}
		kd.best = p
		kd.bestD2 = d2
		kd.plane.Mark(p, "path")
		kd.plane.Path("best", [][2]float64{at(qx, qy), at(kd.xs[p], kd.ys[p])}, false, "path")
		kd.plane.Path("reach", circle(float64(qx), float64(qy), float64(kd.xs[p]), float64(kd.ys[p])), true, "frontier")
		kd.t.Set("best", name(p))
		kd.t.Set("best d²", d2)
	} else {
		kd.plane.Mark(p, "visited")
	}
	node.Mark("visited")

	// Search the side of the line the query is on first: the best is most likely there.
	q0 := qy
	if axis == axisX {
		q0 = qx
	}
	gap := q0 - kd.coord(p, axis)
	nearer, farther := node.Right(), node.Left()
	if gap < 0 {
		nearer, farther = node.Left(), node.Right()
	}
	kd.nearestIn(nearer, q, qx, qy)
	if farther == nil {
		return
	}
	// The far side can only hold a nearer point if the line is nearer than the best so far.
	kd.nodes.Pointer("cur", node)
	kd.plane.Path("split "+name(p), kd.line[node.ID()], false, "active")
	distance := strconv.Itoa(abs(gap))
	if gap*gap < kd.bestD2 {
		kd.t.Note("The line through " + name(p) + " is " + distance + " away: " + distance + "² = " + strconv.Itoa(gap*gap) +
			" < " + strconv.Itoa(kd.bestD2) + ", the best d², so a nearer point may lie beyond it")
		kd.plane.Path("split "+name(p), kd.line[node.ID()], false, nil)
		kd.nearestIn(farther, q, qx, qy)
	} else {
		kd.t.Note("The line through " + name(p) + " is " + distance + " away: " + distance + "² = " + strconv.Itoa(gap*gap) +
			" ≥ " + strconv.Itoa(kd.bestD2) + ", the best d², so skip everything beyond it")
		kd.plane.Path("split "+name(p), kd.line[node.ID()], false, nil)
		kd.prune(farther)
	}
}

func (kd *kdTree) searchIn(node *algoviz.Node, b box, found *[]int) {
	if node == nil {
		return
	}
	p := kd.point[node.ID()]
	axis := kd.axis[node.ID()]
	xLo, yLo, xHi, yHi := b[0], b[1], b[2], b[3]
	kd.nodes.Pointer("cur", node)
	kd.plane.Probe(p)
	kd.measured++
	kd.t.Set("measured", kd.measured)
	if xLo <= kd.xs[p] && kd.xs[p] <= xHi && yLo <= kd.ys[p] && kd.ys[p] <= yHi {
		*found = append(*found, p)
		kd.plane.Mark(p, "path")
		node.Mark("path")
		kd.t.Set("found", len(*found))
	} else {
		kd.plane.Mark(p, "visited")
		node.Mark("visited")
	}
	// The left subtree is on the low side of the line, the right subtree on the high side.
	c := kd.coord(p, axis)
	lo, hi := yLo, yHi
	if axis == axisX {
		lo, hi = xLo, xHi
	}
	if lo <= c {
		kd.searchIn(node.Left(), b, found)
	} else {
		kd.prune(node.Left())
	}
	if c <= hi {
		kd.searchIn(node.Right(), b, found)
	} else {
		kd.prune(node.Right())
	}
}

// prune skips a whole subtree: none of its points is looked at.
func (kd *kdTree) prune(node *algoviz.Node) {
	if node == nil {
		return
	}
	var skipped []int
	kd.collect(node, &skipped)
	kd.nodes.Pointer("cur", node)
	node.Mark("rejected")
	kd.plane.MarkAll(skipped, "rejected")
	kd.pruned += len(skipped)
	kd.t.Set("skipped", kd.pruned)
}

// collect gathers the points of a subtree, untraced.
func (kd *kdTree) collect(node *algoviz.Node, out *[]int) {
	if node == nil {
		return
	}
	*out = append(*out, kd.point[node.ID()])
	kd.collect(node.Left(), out)
	kd.collect(node.Right(), out)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	spec := input.Get("plane")
	plane := t.Plane("plane", spec)
	var xs, ys []int
	for _, point := range input.Get("points").Items() {
		xs = append(xs, point.At(0).Int())
		ys = append(ys, point.At(1).Int())
	}
	var points []int
	for i := range xs {
		points = append(points, plane.AddPoint(float64(xs[i]), float64(ys[i]), name(i), "dot"))
	}
	tree := newKdTree(t, plane, xs, ys)
	tree.build(points, box{spec.Get("x_min").Int(), spec.Get("y_min").Int(), spec.Get("x_max").Int(), spec.Get("y_max").Int()})
	t.Set("points", len(points))

	if input.Has("nearest") {
		qx := input.Get("nearest").At(0).Int()
		qy := input.Get("nearest").At(1).Int()
		plane.MarkAll(points, "idle")
		q := plane.AddPoint(float64(qx), float64(qy), "q", "diamond")
		plane.Mark(q, "target")
		tree.nearest(q, qx, qy)
	}
	if input.Has("range") {
		r := input.Get("range")
		b := box{r.At(0).Int(), r.At(1).Int(), r.At(2).Int(), r.At(3).Int()}
		plane.MarkAll(points, "idle")
		plane.Path("range", [][2]float64{at(b[0], b[1]), at(b[2], b[1]), at(b[2], b[3]), at(b[0], b[3])}, true, "target")
		tree.search(b)
	}
}
