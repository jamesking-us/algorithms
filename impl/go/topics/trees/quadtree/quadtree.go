// A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.
package quadtree

import (
	"strconv"

	"algoviz"
)

type box [4]int // x_lo, y_lo, x_hi, y_hi

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// at is a position in the plane.
func at(x, y int) [2]float64 { return [2]float64{float64(x), float64(y)} }

// square is a square of the plane: x <= px < x + size and y <= py < y + size. A leaf holds up
// to capacity points. A square that has split holds none itself: its four children,
// south-west, south-east, north-west and north-east, cover it exactly. Squares refer to each
// other by number.
type square struct {
	x, y     int
	size     int
	depth    int
	points   []int
	children []int
}

func (s *square) corners() [][2]float64 {
	return [][2]float64{at(s.x, s.y), at(s.x+s.size, s.y), at(s.x+s.size, s.y+s.size), at(s.x, s.y+s.size)}
}

type quadtree struct {
	t        *algoviz.Tracer
	plane    *algoviz.Plane
	xs, ys   []int
	capacity int
	squares  []*square
	deepest  int
	looked   int
}

func newQuadtree(t *algoviz.Tracer, plane *algoviz.Plane, xs, ys []int, size, capacity int) *quadtree {
	q := &quadtree{t: t, plane: plane, xs: xs, ys: ys, capacity: capacity}
	q.newSquare(0, 0, size, 0)
	return q
}

// insert walks down to the leaf whose square holds the point; it splits it while it is full.
func (q *quadtree) insert(p int) {
	sq := 0
	for len(q.squares[sq].children) > 0 {
		sq = q.squares[sq].children[q.quadrant(sq, p)]
	}
	q.draw(sq, "active")
	for len(q.squares[sq].points) == q.capacity {
		q.split(sq)
		q.draw(sq, nil)
		sq = q.squares[sq].children[q.quadrant(sq, p)]
		q.draw(sq, "active")
	}
	q.squares[sq].points = append(q.squares[sq].points, p)
	q.plane.Mark(p, "done")
	q.draw(sq, nil)
}

// search returns every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
func (q *quadtree) search(b box) []int {
	var found []int
	q.looked = 0
	q.searchIn(0, b, &found)
	return found
}

func (q *quadtree) newSquare(x, y, size, depth int) int {
	q.squares = append(q.squares, &square{x: x, y: y, size: size, depth: depth})
	number := len(q.squares) - 1
	q.draw(number, nil)
	return number
}

// draw draws a square; state is a string or nil.
func (q *quadtree) draw(sq int, state any) {
	q.plane.Path("square "+strconv.Itoa(sq), q.squares[sq].corners(), true, state)
}

// quadrant tells which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
func (q *quadtree) quadrant(sq, p int) int {
	s := q.squares[sq]
	half := s.size / 2
	east := 0
	if q.xs[p] >= s.x+half {
		east = 1
	}
	north := 0
	if q.ys[p] >= s.y+half {
		north = 2
	}
	return east + north
}

// split gives a full square four children and hands its points down to them.
func (q *quadtree) split(sq int) {
	s := q.squares[sq]
	half := s.size / 2
	q.t.Note("The square at (" + strconv.Itoa(s.x) + ", " + strconv.Itoa(s.y) +
		") is full: split it into four of side " + strconv.Itoa(half))
	for k := 0; k < 4; k++ {
		x := s.x + half*(k%2)
		y := s.y + half*(k/2)
		child := q.newSquare(x, y, half, s.depth+1)
		s.children = append(s.children, child)
	}
	for _, p := range s.points {
		c := q.squares[s.children[q.quadrant(sq, p)]]
		c.points = append(c.points, p)
	}
	s.points = nil
	q.deepest = max(q.deepest, s.depth+1)
	q.t.Set("squares", len(q.squares))
	q.t.Set("depth", q.deepest)
}

func (q *quadtree) searchIn(sq int, b box, found *[]int) {
	xLo, yLo, xHi, yHi := b[0], b[1], b[2], b[3]
	s := q.squares[sq]
	overlaps := s.x <= xHi && xLo < s.x+s.size && s.y <= yHi && yLo < s.y+s.size
	if !overlaps {
		// Nothing in this square can be in the rectangle: skip it and everything under it.
		q.draw(sq, "rejected")
		var skipped []int
		q.collect(sq, &skipped)
		if len(skipped) > 0 {
			q.plane.MarkAll(skipped, "rejected")
		}
		return
	}
	q.draw(sq, "active")
	for _, p := range s.points {
		q.looked++
		q.t.Set("points tested", q.looked)
		if xLo <= q.xs[p] && q.xs[p] <= xHi && yLo <= q.ys[p] && q.ys[p] <= yHi {
			*found = append(*found, p)
			q.plane.Mark(p, "path")
			q.t.Set("found", len(*found))
		} else {
			q.plane.Mark(p, "visited")
		}
	}
	for _, child := range s.children {
		q.searchIn(child, b, found)
	}
}

// collect gathers the points in a square, untraced.
func (q *quadtree) collect(sq int, out *[]int) {
	s := q.squares[sq]
	*out = append(*out, s.points...)
	for _, child := range s.children {
		q.collect(child, out)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	size := input.Get("size").Int()
	n := strconv.Itoa(size)
	plane := t.Plane("plane", algoviz.MustParseJSON(`{"x_min": 0, "x_max": `+n+`, "y_min": 0, "y_max": `+n+`}`))
	var xs, ys []int
	for _, point := range input.Get("points").Items() {
		xs = append(xs, point.At(0).Int())
		ys = append(ys, point.At(1).Int())
	}
	capacity := input.Get("capacity").Int()
	t.Set("capacity", capacity)
	tree := newQuadtree(t, plane, xs, ys, size, capacity)
	var points []int
	for i := range xs {
		p := plane.AddPoint(float64(xs[i]), float64(ys[i]), name(i), "dot")
		points = append(points, p)
		tree.insert(p)
	}
	if input.Has("range") {
		r := input.Get("range")
		b := box{r.At(0).Int(), r.At(1).Int(), r.At(2).Int(), r.At(3).Int()}
		plane.MarkAll(points, "idle")
		plane.Path("range", [][2]float64{at(b[0], b[1]), at(b[2], b[1]), at(b[2], b[3]), at(b[0], b[3])}, true, "target")
		tree.search(b)
	}
}
