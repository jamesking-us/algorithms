// Ray tracing with a bounding-volume hierarchy, in two dimensions.
//
// A ray is cast from the eye through each point of a screen, and the question is always the same: which
// shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
// in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
// cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
// rectangles.
package raytracingbvh

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	tau   = 6.283185307179586
	sides = 16     // a circle is drawn as a polygon of this many sides
	far   = 1.0e30 // further than any ray travels
)

// squareRoot is the square root by Newton's iteration, written out so that all four languages get the
// same digits. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for i := 0; i < 60; i++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// entersBox says how far along the ray from (ox, oy) in direction (dx, dy) it enters the box
// [x0, y0, x1, y1], in units of the direction's length; -1 if it misses. The slab test: the ray is
// inside the box while it is between the two vertical sides and between the two horizontal sides at once.
func entersBox(box [4]float64, ox, oy, dx, dy float64) float64 {
	near := 0.0
	farthest := far
	for axis := 0; axis < 2; axis++ {
		low := box[axis]
		high := box[axis+2]
		o, d := oy, dy
		if axis == 0 {
			o, d = ox, dx
		}
		if d == 0.0 {
			if o < low || o > high {
				return -1.0
			}
		} else {
			first := (low - o) / d
			second := (high - o) / d
			if first > second {
				first, second = second, first
			}
			if first > near {
				near = first
			}
			if second < farthest {
				farthest = second
			}
		}
		if near > farthest {
			return -1.0
		}
	}
	return near
}

// hitsCircle says how far along the ray it first meets the circle [cx, cy, r]; -1 if it never does.
// The points of the ray at distance t are on the circle where a quadratic in t is zero.
func hitsCircle(circle [3]float64, ox, oy, dx, dy float64) float64 {
	fx := ox - circle[0]
	fy := oy - circle[1]
	a := dx*dx + dy*dy
	b := 2.0 * (fx*dx + fy*dy)
	c := fx*fx + fy*fy - circle[2]*circle[2]
	discriminant := b*b - 4.0*a*c
	if discriminant < 0.0 {
		return -1.0
	}
	root := squareRoot(discriminant)
	t := (-b - root) / (2.0 * a)
	if t < 0.0 {
		t = (-b + root) / (2.0 * a) // the eye is inside the circle
	}
	if t >= 0.0 {
		return t
	}
	return -1.0
}

// leavesAt says how far along the ray it leaves the picture, for drawing a ray that hits nothing.
func leavesAt(world [4]float64, ox, oy, dx, dy float64) float64 {
	farthest := far
	for axis := 0; axis < 2; axis++ {
		low := world[axis]
		high := world[axis+2]
		o, d := oy, dy
		if axis == 0 {
			o, d = ox, dx
		}
		if d != 0.0 {
			first := (low - o) / d
			second := (high - o) / d
			if first > second {
				second = first
			}
			if second < farthest {
				farthest = second
			}
		}
	}
	if farthest < far {
		return farthest
	}
	return 0.0
}

// hierarchy is a binary tree of boxes over the circles. Every leaf holds one circle.
type hierarchy struct {
	circles     [][3]float64
	split       string
	plane       *algoviz.Plane
	t           *algoviz.Tracer
	nodes       *algoviz.Nodes
	box         [][4]float64 // by node number
	leaf        []int        // the circle in a leaf; -1 for an inner node
	root        *algoviz.Node
	boxTests    int
	circleTests int
	depth       int // boxes on the longest way down
	best        int // what the last trace found
	bestT       float64
}

func newHierarchy(circles [][3]float64, split string, plane *algoviz.Plane, t *algoviz.Tracer) *hierarchy {
	h := &hierarchy{circles: circles, split: split, plane: plane, t: t, best: -1, bestT: -1.0}
	h.nodes = t.Nodes("hierarchy", "tree")
	var all []int
	for i := range circles {
		all = append(all, i)
	}
	h.root = h.build(all, 1)
	return h
}

// bounds is the smallest upright box round the given circles.
func (h *hierarchy) bounds(members []int) [4]float64 {
	b := [4]float64{far, far, -far, -far}
	for _, i := range members {
		c := h.circles[i]
		b = [4]float64{min(b[0], c[0]-c[2]), min(b[1], c[1]-c[2]), max(b[2], c[0]+c[2]), max(b[3], c[1]+c[2])}
	}
	return b
}

func (h *hierarchy) drawBox(node *algoviz.Node, state string) {
	b := h.box[node.ID()]
	h.plane.Path("box "+strconv.Itoa(node.ID()), [][2]float64{{b[0], b[1]}, {b[2], b[1]}, {b[2], b[3]}, {b[0], b[3]}},
		true, state)
}

// build boxes the given circles, then splits them in two along the axis their centres spread furthest on.
func (h *hierarchy) build(members []int, level int) *algoviz.Node {
	if level > h.depth {
		h.depth = level
	}
	count := len(members)
	var node *algoviz.Node
	if count == 1 {
		node = h.nodes.Create(members[0], "c"+strconv.Itoa(members[0]))
	} else {
		node = h.nodes.Create(count, strconv.Itoa(count))
	}
	h.box = append(h.box, h.bounds(members))
	if count == 1 {
		h.leaf = append(h.leaf, members[0])
	} else {
		h.leaf = append(h.leaf, -1)
	}
	h.drawBox(node, "frontier")
	if count > 1 {
		xLow := far
		xHigh := -far
		yLow := far
		yHigh := -far
		for _, i := range members {
			xLow = min(xLow, h.circles[i][0])
			xHigh = max(xHigh, h.circles[i][0])
			yLow = min(yLow, h.circles[i][1])
			yHigh = max(yHigh, h.circles[i][1])
		}
		axis := 1
		if xHigh-xLow >= yHigh-yLow {
			axis = 0
		}
		ordered := slices.Clone(members)
		slices.SortStableFunc(ordered, func(p, q int) int {
			byPlace := cmp.Compare(h.circles[p][axis], h.circles[q][axis])
			if byPlace != 0 {
				return byPlace
			}
			return cmp.Compare(p, q)
		})
		cut := count / 2           // the median: half the circles on each side
		if h.split == "midpoint" { // cut space in half instead, whatever that does to the counts
			low := h.circles[ordered[0]][axis]
			high := h.circles[ordered[count-1]][axis]
			middle := (low + high) / 2.0
			below := 0
			for _, i := range ordered {
				if h.circles[i][axis] < middle {
					below++
				}
			}
			if below > 0 && below < count {
				cut = below
			}
		}
		left := h.build(slices.Clone(ordered[:cut]), level+1)
		right := h.build(slices.Clone(ordered[cut:count]), level+1)
		node.SetChildren([]*algoviz.Node{left, right})
	}
	return node
}

// trace finds the first circle the ray hits and how far along, into best and bestT; -1 and -1 if it
// hits nothing. With follow, every test is shown.
func (h *hierarchy) trace(ox, oy, dx, dy float64, follow bool) {
	h.best = -1
	h.bestT = -1.0
	stack := []*algoviz.Node{h.root}
	var marked []*algoviz.Node
	told := false
	for len(stack) > 0 {
		node := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		h.boxTests++
		entry := entersBox(h.box[node.ID()], ox, oy, dx, dy)
		skip := entry < 0.0 || (h.best >= 0 && entry > h.bestT)
		if follow {
			marked = append(marked, node)
			h.nodes.Pointer("testing", node)
			if skip {
				node.Mark("target")
				h.drawBox(node, "target")
				if entry >= 0.0 && !told {
					told = true
					h.t.Note("The ray enters this box only after its hit on circle " + strconv.Itoa(h.best) +
						": nothing inside can be nearer")
				}
			} else {
				node.Mark("visited")
				h.drawBox(node, "visited")
			}
		}
		if skip {
			continue
		}
		circle := h.leaf[node.ID()]
		if circle >= 0 {
			h.circleTests++
			hit := hitsCircle(h.circles[circle], ox, oy, dx, dy)
			if hit >= 0.0 && (h.best < 0 || hit < h.bestT) {
				h.best = circle
				h.bestT = hit
				if follow {
					node.Mark("done")
				}
			}
			continue
		}
		left := node.Children()[0]
		right := node.Children()[1]
		// Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
		if h.along(left, ox, oy, dx, dy) <= h.along(right, ox, oy, dx, dy) {
			stack = append(stack, right, left)
		} else {
			stack = append(stack, left, right)
		}
	}
	if follow {
		h.nodes.Drop("testing")
		h.t.Set("boxes tested for the followed ray", len(marked))
		for _, node := range marked {
			node.Mark("idle")
			h.drawBox(node, "frontier")
		}
	}
}

// along says how far along the ray's direction the centre of the node's box lies.
func (h *hierarchy) along(node *algoviz.Node, ox, oy, dx, dy float64) float64 {
	b := h.box[node.ID()]
	return ((b[0]+b[2])/2.0-ox)*dx + ((b[1]+b[3])/2.0-oy)*dy
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Bounding box")
	t.Legend("visited", "Box the ray enters")
	t.Legend("target", "Box ruled out: subtree skipped")
	t.Legend("done", "Circle hit")
	t.Legend("path", "Ray")
	var circles [][3]float64
	for _, circle := range input.Get("circles").Items() {
		circles = append(circles, [3]float64{circle.At(0).Float(), circle.At(1).Float(), circle.At(2).Float()})
	}
	plane := t.Plane("scene", input.Get("plane"))
	for i, c := range circles {
		var outline [][2]float64
		for k := 0; k < sides; k++ {
			outline = append(outline, [2]float64{c[0] + c[2]*fmath.Cos(tau*float64(k)/sides),
				c[1] + c[2]*fmath.Sin(tau*float64(k)/sides)})
		}
		plane.Path("circle "+strconv.Itoa(i), outline, true, nil)
	}
	ox := input.Get("eye").At(0).Float()
	oy := input.Get("eye").At(1).Float()
	plane.AddPoint(ox, oy, "eye", "diamond")
	screen := input.Get("screen")
	sx0 := screen.At(0).At(0).Float()
	sy0 := screen.At(0).At(1).Float()
	sx1 := screen.At(1).At(0).Float()
	sy1 := screen.At(1).At(1).Float()
	plane.Path("screen", [][2]float64{{sx0, sy0}, {sx1, sy1}}, false, nil)
	h := newHierarchy(circles, input.Get("split").Str(), plane, t)
	t.Set("depth of the tree", h.depth)
	rays := input.Get("rays").Int()
	frame := input.Get("plane")
	world := [4]float64{frame.Get("x_min").Float(), frame.Get("y_min").Float(), frame.Get("x_max").Float(),
		frame.Get("y_max").Float()}
	chart := t.Plot("tests", []string{"with the hierarchy", "one by one"}, "ray", "tests")
	followed := input.Get("follow").Int()
	if followed >= 0 {
		dx := sx0 + (sx1-sx0)*float64(followed)/float64(rays-1) - ox
		dy := sy0 + (sy1-sy0)*float64(followed)/float64(rays-1) - oy
		t.Note("Follow ray " + strconv.Itoa(followed) + " down the tree: test a box, and go inside only if the ray enters it")
		reach := leavesAt(world, ox, oy, dx, dy)
		plane.Path("ray "+strconv.Itoa(followed), [][2]float64{{ox, oy}, {ox + dx*reach, oy + dy*reach}}, false, "path")
		h.trace(ox, oy, dx, dy, true)
		h.boxTests = 0 // this ray is traced again in its turn
		h.circleTests = 0
	}
	for ray := 0; ray < rays; ray++ { // one ray through each point of the screen
		dx := sx0 + (sx1-sx0)*float64(ray)/float64(rays-1) - ox
		dy := sy0 + (sy1-sy0)*float64(ray)/float64(rays-1) - oy
		before := h.boxTests + h.circleTests
		h.trace(ox, oy, dx, dy, false)
		var reach float64
		if h.best >= 0 {
			reach = h.bestT
		} else {
			reach = leavesAt(world, ox, oy, dx, dy)
		}
		plane.Path("ray "+strconv.Itoa(ray), [][2]float64{{ox, oy}, {ox + dx*reach, oy + dy*reach}}, false, "path")
		if h.best >= 0 {
			plane.Add(ox+dx*reach, oy+dy*reach)
		}
		chart.Add("with the hierarchy", float64(ray), float64(h.boxTests+h.circleTests-before))
		chart.Add("one by one", float64(ray), float64(len(circles)))
		t.Set("box tests", h.boxTests)
		t.Set("circle tests", h.circleTests)
		t.Set("one by one would test", (ray+1)*len(circles))
	}
}
