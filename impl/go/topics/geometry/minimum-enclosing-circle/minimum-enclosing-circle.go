// Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//
// The points are shuffled, then added one at a time. A point outside the circle so far must lie on
// the new circle, which is found by the same method with that point held on the boundary. Every
// decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
// integer determinant. The centre and radius are fractions, turned into floating point only to be
// drawn.
package minimumenclosingcircle

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	steps = 48 // corners of the polygon drawn for a circle
	turn  = 6.283185307179586 / steps
)

// welzl keeps the circle as the one, two or three points that lie on it. One point: a circle of radius
// zero. Two: the circle with them at the ends of a diameter. Three: the circle through all of them.
type welzl struct {
	plane    *algoviz.Plane
	t        *algoviz.Tracer
	xs, ys   []int
	boundary []int
	shown    bool // is a circle on screen?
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

// distance2 is the squared distance between two points.
func (w *welzl) distance2(a, b int) int {
	dx := w.xs[b] - w.xs[a]
	dy := w.ys[b] - w.ys[a]
	return dx*dx + dy*dy
}

// orientation is positive when a, b, c run counter-clockwise, negative when clockwise.
func (w *welzl) orientation(a, b, c int) int {
	return (w.xs[b]-w.xs[a])*(w.ys[c]-w.ys[a]) - (w.ys[b]-w.ys[a])*(w.xs[c]-w.xs[a])
}

// inCircle is positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
func (w *welzl) inCircle(a, b, c, d int) int {
	xs, ys := w.xs, w.ys
	adx := xs[a] - xs[d]
	ady := ys[a] - ys[d]
	bdx := xs[b] - xs[d]
	bdy := ys[b] - ys[d]
	cdx := xs[c] - xs[d]
	cdy := ys[c] - ys[d]
	ad := adx*adx + ady*ady
	bd := bdx*bdx + bdy*bdy
	cd := cdx*cdx + cdy*cdy
	return adx*(bdy*cd-cdy*bd) - ady*(bdx*cd-cdx*bd) + ad*(bdx*cdy-cdx*bdy)
}

// contains tells whether p is inside the circle, or on it.
func (w *welzl) contains(p int) bool {
	xs, ys := w.xs, w.ys
	if len(w.boundary) == 1 {
		only := w.boundary[0]
		return xs[p] == xs[only] && ys[p] == ys[only]
	}
	if len(w.boundary) == 2 {
		// Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
		first := w.boundary[0]
		second := w.boundary[1]
		return (xs[p]-xs[first])*(xs[p]-xs[second])+(ys[p]-ys[first])*(ys[p]-ys[second]) <= 0
	}
	a := w.boundary[0]
	b := w.boundary[1]
	c := w.boundary[2]
	side := w.inCircle(a, b, c, p)
	if w.orientation(a, b, c) > 0 {
		return side >= 0
	}
	return side <= 0
}

// test tests one point, and shows the answer.
func (w *welzl) test(p int) bool {
	w.plane.Probe(p)
	inside := w.contains(p)
	if inside {
		w.t.Set("test", strconv.Itoa(p+1)+" is inside")
	} else {
		w.t.Set("test", strconv.Itoa(p+1)+" is outside")
	}
	return inside
}

// draw shows the circle through the boundary points, and its squared radius.
func (w *welzl) draw(state string) {
	xs, ys := w.xs, w.ys
	a := w.boundary[0]
	if len(w.boundary) == 1 {
		if w.shown {
			w.plane.Path("circle", nil, false, nil) // it shrinks to the single point
			w.shown = false
		}
		w.t.Set("radius²", 0)
		return
	}
	var cx, cy, radius2 float64
	if len(w.boundary) == 2 {
		b := w.boundary[1]
		cx = float64(xs[a]+xs[b]) / 2
		cy = float64(ys[a]+ys[b]) / 2
		radius2 = float64(w.distance2(a, b)) / 4
	} else {
		b := w.boundary[1]
		c := w.boundary[2]
		// The circumcentre: two exact fractions, one division each.
		d := 2 * (xs[a]*(ys[b]-ys[c]) + xs[b]*(ys[c]-ys[a]) + xs[c]*(ys[a]-ys[b]))
		a2 := xs[a]*xs[a] + ys[a]*ys[a]
		b2 := xs[b]*xs[b] + ys[b]*ys[b]
		c2 := xs[c]*xs[c] + ys[c]*ys[c]
		ux := a2*(ys[b]-ys[c]) + b2*(ys[c]-ys[a]) + c2*(ys[a]-ys[b])
		uy := a2*(xs[c]-xs[b]) + b2*(xs[a]-xs[c]) + c2*(xs[b]-xs[a])
		cx = float64(ux) / float64(d)
		cy = float64(uy) / float64(d)
		// The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
		product := w.distance2(a, b) * w.distance2(b, c) * w.distance2(c, a)
		radius2 = float64(product) / float64(d*d)
	}
	w.plane.Path("circle", circle(cx, cy, float64(xs[a]), float64(ys[a])), true, state)
	w.shown = true
	w.t.Set("radius²", radius2)
}

// solve returns the one, two or three of the points 0 .. n-1 that lie on their smallest circle.
func (w *welzl) solve(n int) []int {
	w.boundary = []int{0}
	w.draw("active")
	w.plane.Mark(0, "visited")
	for i := 1; i < n; i++ {
		if !w.test(i) {
			// i is outside the smallest circle of the points before it, so it lies on the
			// smallest circle of them all. Start again with i held on the boundary.
			w.plane.Mark(i, "pivot")
			w.boundary = []int{i}
			w.draw("active")
			for j := 0; j < i; j++ {
				if !w.test(j) {
					// Now i and j are both on the boundary.
					w.plane.Mark(j, "pivot")
					w.boundary = []int{i, j}
					w.draw("active")
					for k := 0; k < j; k++ {
						if !w.test(k) {
							// Three points fix the circle.
							w.boundary = []int{i, j, k}
							w.draw("active")
						}
					}
					w.plane.Mark(j, "visited")
				}
			}
		}
		w.plane.Mark(i, "visited")
	}
	w.draw("done")
	return w.boundary
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Held on the circle")
	t.Legend("visited", "Added")
	// Shuffle first, then number the points in the order they will be added.
	points := input.Get("points").Items()
	order := make([]int, len(points))
	for i := range order {
		order[i] = i
	}
	algoviz.Shuffle(algoviz.NewPrng(uint64(input.Get("seed").Int())), order)
	plane := t.Plane("plane", input.Get("plane"))
	xs := make([]int, len(order))
	ys := make([]int, len(order))
	for k := 0; k < len(order); k++ {
		point := points[order[k]]
		xs[k] = point.At(0).Int()
		ys[k] = point.At(1).Int()
		plane.AddPoint(float64(xs[k]), float64(ys[k]), strconv.Itoa(k+1), "dot")
	}
	t.Note("The points are shuffled, and numbered in the order they are added")
	w := &welzl{plane: plane, t: t, xs: xs, ys: ys}
	boundary := w.solve(len(xs))
	plane.MarkAll(boundary, "path")
}
