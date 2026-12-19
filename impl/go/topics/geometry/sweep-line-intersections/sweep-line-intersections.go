// Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//
// Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
// num / den, so events are ordered by cross-multiplying integers. Floating point is used only
// to tell the plane where to draw.
package sweeplineintersections

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

type kind int

const (
	leftEnd kind = iota
	crossingEvent
	rightEnd
)

// event is something that happens where the sweep line reaches x = num / den (den > 0). a is the
// segment, for a crossing the one that is lower just before it; b is, for a crossing, the
// one that is higher; point is the point in the plane that marks it.
type event struct {
	num, den int
	kind     kind
	a, b     int
	point    int
}

// sweeper handles segments in general position: none vertical, no shared endpoints, no endpoint on another
// segment, no three through one point, and no two events at the same x.
type sweeper struct {
	t         *algoviz.Tracer
	plane     *algoviz.Plane
	seg       [][4]int // x1, y1, x2, y2 with x1 < x2
	status    []int    // the segments the sweep line cuts, from bottom to top
	events    []event  // in increasing x: the sweep takes the first
	known     [][]bool // crossings already scheduled
	crossings [][2]int
	tested    int
}

func newSweeper(t *algoviz.Tracer, plane *algoviz.Plane, segments [][4]int) *sweeper {
	known := make([][]bool, len(segments))
	for i := range known {
		known[i] = make([]bool, len(segments))
	}
	return &sweeper{t: t, plane: plane, seg: segments, known: known}
}

// name gives segment names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// orient is positive when a -> b -> c turns left, negative when it turns right.
func orient(ax, ay, bx, by, cx, cy int) int {
	return (bx-ax)*(cy-ay) - (by-ay)*(cx-ax)
}

// -- exact comparisons ------------------------------------------------------------

// lower tells whether segment s is below segment u where the sweep line is, at x = num / den.
func (w *sweeper) lower(s, u, num, den int) bool {
	// On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
	g := w.seg[s]
	sNum := g[1]*(g[2]-g[0])*den + (num-g[0]*den)*(g[3]-g[1])
	sDen := (g[2] - g[0]) * den
	h := w.seg[u]
	uNum := h[1]*(h[2]-h[0])*den + (num-h[0]*den)*(h[3]-h[1])
	uDen := (h[2] - h[0]) * den
	return sNum*uDen < uNum*sDen
}

// schedule puts an event into the queue, keeping it ordered by x.
func (w *sweeper) schedule(e event) {
	i := len(w.events)
	for i > 0 && e.num*w.events[i-1].den < w.events[i-1].num*e.den {
		i--
	}
	w.events = slices.Insert(w.events, i, e)
}

// -- the sweep --------------------------------------------------------------------

func (w *sweeper) sweep(leftPoints, rightPoints []int) [][2]int {
	for s := 0; s < len(w.seg); s++ {
		w.schedule(event{w.seg[s][0], 1, leftEnd, s, -1, leftPoints[s]})
		w.schedule(event{w.seg[s][2], 1, rightEnd, s, -1, rightPoints[s]})
	}
	for len(w.events) > 0 {
		e := w.events[0]
		w.events = slices.Delete(w.events, 0, 1)
		x := float64(e.num) / float64(e.den)
		w.plane.Path("sweep", [][2]float64{{x, w.plane.YMin()}, {x, w.plane.YMax()}}, false, "pivot")
		switch e.kind {
		case leftEnd:
			w.arrive(e)
		case rightEnd:
			w.leave(e)
		default:
			w.cross(e)
		}
	}
	w.plane.Path("sweep", nil, false, nil)
	return w.crossings
}

// arrive handles a segment that starts: put it in its place in the status and test it against its two new neighbours.
func (w *sweeper) arrive(e event) {
	s := e.a
	w.plane.Mark(e.point, "visited")
	i := 0
	for i < len(w.status) && w.lower(w.status[i], s, e.num, e.den) {
		i++
	}
	w.status = slices.Insert(w.status, i, s)
	w.draw(s, "active")
	w.showStatus()
	if i > 0 {
		w.test(w.status[i-1], s, e)
	}
	if i+1 < len(w.status) {
		w.test(s, w.status[i+1], e)
	}
}

// leave handles a segment that ends: its two neighbours become neighbours of each other, so test them.
func (w *sweeper) leave(e event) {
	s := e.a
	w.plane.Mark(e.point, "visited")
	i := slices.Index(w.status, s)
	w.status = slices.Delete(w.status, i, i+1)
	w.draw(s, "done")
	w.showStatus()
	if 0 < i && i < len(w.status) {
		w.test(w.status[i-1], w.status[i], e)
	}
}

// cross handles two neighbours that cross: report it, swap them, and test each against its new neighbour.
func (w *sweeper) cross(e event) {
	a := e.a
	b := e.b
	w.plane.Mark(e.point, "path")
	w.crossings = append(w.crossings, [2]int{a, b})
	w.t.Set("crossings", len(w.crossings))
	i := slices.Index(w.status, a)
	w.status[i] = b
	w.status[i+1] = a
	w.showStatus()
	if i > 0 {
		w.test(w.status[i-1], b, e)
	}
	if i+2 < len(w.status) {
		w.test(a, w.status[i+2], e)
	}
}

// test is called when segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep?
func (w *sweeper) test(s, u int, now event) {
	w.tested++
	w.t.Set("pairs tested", w.tested)
	w.draw(s, "frontier")
	w.draw(u, "frontier")
	ax := w.seg[s][0]
	ay := w.seg[s][1]
	bx := w.seg[s][2]
	by := w.seg[s][3]
	cx := w.seg[u][0]
	cy := w.seg[u][1]
	dx := w.seg[u][2]
	dy := w.seg[u][3]
	// They cross when each segment's ends lie on opposite sides of the other one.
	crossing := (orient(ax, ay, bx, by, cx, cy) > 0) != (orient(ax, ay, bx, by, dx, dy) > 0) &&
		(orient(cx, cy, dx, dy, ax, ay) > 0) != (orient(cx, cy, dx, dy, bx, by) > 0)
	if crossing && !w.known[s][u] {
		// The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
		den := (bx-ax)*(dy-cy) - (by-ay)*(dx-cx)
		tNum := (cx-ax)*(dy-cy) - (cy-ay)*(dx-cx)
		xNum := ax*den + (bx-ax)*tNum
		yNum := ay*den + (by-ay)*tNum
		if den < 0 {
			den = -den
			xNum = -xNum
			yNum = -yNum
		}
		// Only a crossing to the right of the sweep line is news: those to the left are done.
		if xNum*now.den > now.num*den {
			w.known[s][u] = true
			w.known[u][s] = true
			point := w.plane.AddPoint(float64(xNum)/float64(den), float64(yNum)/float64(den), nil, "diamond")
			w.plane.Mark(point, "frontier")
			w.schedule(event{xNum, den, crossingEvent, s, u, point})
		}
	}
	w.draw(s, "active")
	w.draw(u, "active")
}

// -- drawing ----------------------------------------------------------------------

// draw shows segment s in the state, a state name or nil for none.
func (w *sweeper) draw(s int, state any) {
	g := w.seg[s]
	w.plane.Path(name(s), [][2]float64{{float64(g[0]), float64(g[1])}, {float64(g[2]), float64(g[3])}}, false, state)
}

func (w *sweeper) showStatus() {
	var names []string
	for _, s := range w.status {
		names = append(names, name(s))
	}
	if len(names) == 0 {
		w.t.Set("status", "empty")
	} else {
		w.t.Set("status", strings.Join(names, ", "))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var segments [][4]int
	for _, g := range input.Get("segments").Items() {
		x1 := g.At(0).Int()
		y1 := g.At(1).Int()
		x2 := g.At(2).Int()
		y2 := g.At(3).Int()
		if x1 < x2 {
			segments = append(segments, [4]int{x1, y1, x2, y2})
		} else {
			segments = append(segments, [4]int{x2, y2, x1, y1})
		}
	}
	var leftPoints, rightPoints []int
	for s := 0; s < len(segments); s++ {
		leftPoints = append(leftPoints, plane.AddPoint(float64(segments[s][0]), float64(segments[s][1]), name(s), "dot"))
		rightPoints = append(rightPoints, plane.Add(float64(segments[s][2]), float64(segments[s][3])))
	}
	sweep := newSweeper(t, plane, segments)
	for s := 0; s < len(segments); s++ {
		sweep.draw(s, nil)
	}
	t.Set("brute force", len(segments)*(len(segments)-1)/2)
	t.Set("pairs tested", 0)
	t.Set("crossings", 0)
	sweep.sweep(leftPoints, rightPoints)
}
