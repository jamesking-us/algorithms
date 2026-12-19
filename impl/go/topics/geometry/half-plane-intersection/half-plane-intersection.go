// Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//
// Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
// that still bound the region. A new line can make the corner at either end of the deque
// infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
// between neighbouring lines in the deque are the corners of the region.
package halfplaneintersection

import (
	"cmp"
	"math"
	"slices"

	"algoviz"
)

// eps is how far outside a half-plane a point must be to count as outside it.
const eps = 1e-9

// halfPlane is the points to the left of the directed line through (px, py) with direction (dx, dy).
type halfPlane struct {
	name           string
	px, py, dx, dy float64
}

// outside tells whether (x, y) is strictly to the right of the line.
func (h halfPlane) outside(x, y float64) bool {
	return h.dx*(y-h.py)-h.dy*(x-h.px) < -eps
}

func (h halfPlane) outsidePoint(p [2]float64) bool {
	return h.outside(p[0], p[1])
}

// upper tells whether the direction points into the upper half (angles from 0 up to, not including, 180 degrees).
func upper(h halfPlane) bool {
	return h.dy > 0 || (h.dy == 0 && h.dx > 0)
}

// byDirection orders by the angle of the direction, counter-clockwise from the positive x axis, without computing it.
func byDirection(a, b halfPlane) int {
	if upper(a) != upper(b) {
		if upper(a) {
			return -1
		}
		return 1
	}
	turn := a.dx*b.dy - a.dy*b.dx
	if turn != 0 {
		if turn > 0 {
			return -1
		}
		return 1
	}
	return 0
}

// meet is where the two lines cross. They must not be parallel.
func meet(a, b halfPlane) [2]float64 {
	t := ((b.px-a.px)*b.dy - (b.py-a.py)*b.dx) / (a.dx*b.dy - a.dy*b.dx)
	return [2]float64{a.px + t*a.dx, a.py + t*a.dy}
}

func parallel(a, b halfPlane) bool {
	return a.dx*b.dy-a.dy*b.dx == 0
}

// lineEnds is two points far along the line either way, so that the drawing, clipped to the plane, crosses it.
func lineEnds(plane *algoviz.Plane, h halfPlane) [][2]float64 {
	span := plane.XMax() - plane.XMin() + plane.YMax() - plane.YMin()
	reach := span / math.Max(math.Abs(h.dx), math.Abs(h.dy))
	return [][2]float64{{h.px - reach*h.dx, h.py - reach*h.dy}, {h.px + reach*h.dx, h.py + reach*h.dy}}
}

// showChain draws the corners between neighbouring lines in the deque: the boundary of the region so far.
func showChain(plane *algoviz.Plane, deque []halfPlane, closed bool) {
	var corners [][2]float64
	for k := 0; k+1 < len(deque); k++ {
		corners = append(corners, meet(deque[k], deque[k+1]))
	}
	if closed {
		corners = append(corners, meet(deque[len(deque)-1], deque[0]))
		plane.Path("region", corners, closed, "done")
	} else {
		plane.Path("region", corners, closed, "active")
	}
}

// area is the area of a polygon whose corners run counter-clockwise (the shoelace formula).
func area(corners [][2]float64) float64 {
	twice := 0.0
	for k := 0; k < len(corners); k++ {
		a := corners[k]
		b := corners[(k+1)%len(corners)]
		twice += a[0]*b[1] - b[0]*a[1]
	}
	return twice / 2.0
}

// finish reports the corners and the area of the region.
func finish(plane *algoviz.Plane, t *algoviz.Tracer, corners [][2]float64) [][2]float64 {
	if len(corners) == 0 {
		plane.Path("region", nil, false, nil)
	}
	t.Set("corners", len(corners))
	t.Set("area", area(corners))
	return corners
}

// drop greys out a line that no longer bounds the region.
func drop(plane *algoviz.Plane, h halfPlane) {
	plane.Path(h.name, lineEnds(plane, h), false, "rejected")
}

func popBack(plane *algoviz.Plane, text *algoviz.Text, deque *[]halfPlane) {
	last := (*deque)[len(*deque)-1]
	*deque = (*deque)[:len(*deque)-1]
	drop(plane, last)
	text.Remove(len(*deque), 1)
}

func popFront(plane *algoviz.Plane, text *algoviz.Text, deque *[]halfPlane) {
	first := (*deque)[0]
	*deque = slices.Delete(*deque, 0, 1)
	drop(plane, first)
	text.Remove(0, 1)
}

func last(deque []halfPlane, fromEnd int) halfPlane {
	return deque[len(deque)-fromEnd]
}

// intersect returns the corners of the region inside every half-plane, counter-clockwise; empty if there is none.
func intersect(plane *algoviz.Plane, text *algoviz.Text, t *algoviz.Tracer, lines []halfPlane) [][2]float64 {
	order := make([]int, len(lines))
	for i := range order {
		order[i] = i
	}
	slices.SortStableFunc(order, func(i, j int) int {
		if c := byDirection(lines[i], lines[j]); c != 0 {
			return c
		}
		return cmp.Compare(i, j)
	})
	var deque []halfPlane
	for _, i := range order {
		h := lines[i]
		plane.Path(h.name, lineEnds(plane, h), false, "pivot")
		// A corner at either end of the deque that lies outside the new half-plane is cut off.
		for len(deque) >= 2 && h.outsidePoint(meet(last(deque, 1), last(deque, 2))) {
			popBack(plane, text, &deque)
			showChain(plane, deque, false)
		}
		for len(deque) >= 2 && h.outsidePoint(meet(deque[0], deque[1])) {
			popFront(plane, text, &deque)
			showChain(plane, deque, false)
		}
		if len(deque) > 0 && parallel(h, last(deque, 1)) {
			back := last(deque, 1)
			if h.dx*back.dx+h.dy*back.dy < 0 {
				t.Note(h.name + " faces " + back.name + " with nothing between them: the region is empty")
				return finish(plane, t, nil)
			}
			if !h.outside(back.px, back.py) {
				drop(plane, h) // the same direction, but further out: it adds nothing
				continue
			}
			popBack(plane, text, &deque) // the same direction, further in: it replaces the last line
		}
		deque = append(deque, h)
		text.Append(h.name)
		plane.Path(h.name, lineEnds(plane, h), false, "active")
		showChain(plane, deque, false)
	}

	// The two ends can still cut each other off.
	for len(deque) >= 3 && deque[0].outsidePoint(meet(last(deque, 1), last(deque, 2))) {
		popBack(plane, text, &deque)
		showChain(plane, deque, false)
	}
	for len(deque) >= 3 && last(deque, 1).outsidePoint(meet(deque[0], deque[1])) {
		popFront(plane, text, &deque)
		showChain(plane, deque, false)
	}
	if len(deque) < 3 || parallel(last(deque, 1), deque[0]) {
		t.Note("Too few lines are left to close a region: it is empty")
		return finish(plane, t, nil)
	}
	var corners [][2]float64
	for k := 0; k < len(deque); k++ {
		corners = append(corners, meet(deque[k], deque[(k+1)%len(deque)]))
	}
	if area(corners) <= eps {
		// The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
		t.Note("The lines leave at most a point or a segment: no region")
		return finish(plane, t, nil)
	}
	showChain(plane, deque, true)
	return finish(plane, t, corners)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Line being added")
	t.Legend("active", "Line in the deque")
	t.Legend("rejected", "Line dropped")
	t.Legend("done", "Region")
	plane := t.Plane("plane", input.Get("plane"))
	var lines []halfPlane
	for k, line := range input.Get("lines").Items() {
		x0 := line.At(0).Float()
		y0 := line.At(1).Float()
		x1 := line.At(2).Float()
		y1 := line.At(3).Float()
		h := halfPlane{string(rune('A' + k)), x0, y0, x1 - x0, y1 - y0}
		lines = append(lines, h)
		plane.Path(h.name, lineEnds(plane, h), false, nil)
		plane.AddPoint((x0+x1)/2.0, (y0+y1)/2.0, h.name, "dot")
	}
	// The four sides of the plane, counter-clockwise, keep the region bounded.
	xMin := plane.XMin()
	xMax := plane.XMax()
	yMin := plane.YMin()
	yMax := plane.YMax()
	lines = append(lines, halfPlane{"s", xMin, yMin, 1.0, 0.0})
	lines = append(lines, halfPlane{"e", xMax, yMin, 0.0, 1.0})
	lines = append(lines, halfPlane{"n", xMax, yMax, -1.0, 0.0})
	lines = append(lines, halfPlane{"w", xMin, yMax, 0.0, -1.0})
	text := t.Text("deque", "")
	intersect(plane, text, t, lines)
}
