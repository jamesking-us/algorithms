// Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//
// The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
// 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
// size. The H-tree draws an H and then a half-size H on each of its four tips.
package recursivefractals

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// thirdTurn is 60 degrees.
const thirdTurn = fmath.Pi / 3

type point = [2]float64

// fractals draws one fractal on a plane; t.Enter shows the depth of each call.
type fractals struct {
	plane  *algoviz.Plane
	t      *algoviz.Tracer
	pieces int // the smallest pieces drawn so far
}

// koch draws a Koch curve from (x, y) heading at angle; returns where it ends.
func (f *fractals) koch(x, y, angle, length float64, depth int) point {
	t := f.t
	t.Enter("koch", "depth", depth)
	if depth == 0 {
		// A plain segment: walk length in the direction of angle.
		endX := x + length*fmath.Cos(angle)
		endY := y + length*fmath.Sin(angle)
		f.plane.Extend("curve", endX, endY)
		f.pieces++
		t.Set("segments", f.pieces)
		t.Exit()
		return point{endX, endY}
	}
	part := length / 3
	// Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
	at := f.koch(x, y, angle, part, depth-1)
	at = f.koch(at[0], at[1], angle+thirdTurn, part, depth-1)
	at = f.koch(at[0], at[1], angle-thirdTurn, part, depth-1)
	at = f.koch(at[0], at[1], angle, part, depth-1)
	t.Exit()
	return at
}

// sierpinski draws the Sierpinski triangle inside the triangle with these three corners.
func (f *fractals) sierpinski(a, b, c point, depth int) {
	t := f.t
	t.Enter("sierpinski", "depth", depth)
	if depth == 0 {
		f.pieces++
		f.plane.Path("triangle "+strconv.Itoa(f.pieces), []point{a, b, c}, true, "path")
		t.Set("triangles", f.pieces)
		t.Exit()
		return
	}
	f.plane.Path("splitting", []point{a, b, c}, true, "active")
	ab := point{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2}
	bc := point{(b[0] + c[0]) / 2, (b[1] + c[1]) / 2}
	ca := point{(c[0] + a[0]) / 2, (c[1] + a[1]) / 2}
	// Keep the three corner triangles; the middle one, upside down, is left empty.
	f.sierpinski(a, ab, ca, depth-1)
	f.sierpinski(ab, b, bc, depth-1)
	f.sierpinski(ca, bc, c, depth-1)
	t.Exit()
}

// hTree draws an H centred on (x, y), size wide and tall, then a smaller H-tree on each of its four tips.
func (f *fractals) hTree(x, y, size float64, depth int) {
	t := f.t
	t.Enter("h_tree", "depth", depth)
	half := size / 2
	west := x - half
	east := x + half
	north := y + half
	south := y - half
	f.pieces++
	// One stroke: down the left bar, across the middle, up the right bar.
	stroke := []point{{west, north}, {west, south}, {west, y}, {east, y}, {east, north}, {east, south}}
	state := "tree"
	if depth == 0 {
		state = "path"
	}
	f.plane.Path("H "+strconv.Itoa(f.pieces), stroke, false, state)
	t.Set("H shapes", f.pieces)
	if depth > 0 {
		tips := []point{{west, north}, {west, south}, {east, north}, {east, south}}
		for _, tip := range tips {
			f.hTree(tip[0], tip[1], half, depth-1)
		}
	}
	t.Exit()
}

// draw draws the named fractal at this depth, centred on the plane, and returns how many smallest
// pieces it has.
func draw(plane *algoviz.Plane, t *algoviz.Tracer, shape string, depth int) int {
	f := &fractals{plane: plane, t: t}
	width := plane.XMax() - plane.XMin()
	middleX := plane.XMin() + width/2
	middleY := plane.YMin() + (plane.YMax()-plane.YMin())/2
	rise := fmath.Sin(thirdTurn) // the height of an equilateral triangle with sides of 1
	switch shape {
	case "koch":
		size := width * 8 / 10
		x := middleX - size/2
		y := middleY - size*rise/6 // the bump in the middle stands size * rise / 3 high
		plane.Extend("curve", x, y)
		f.koch(x, y, 0.0, size, depth)
	case "snowflake":
		// Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
		size := width * 7 / 10
		x := middleX - size/2
		y := middleY + size*rise/3
		plane.Extend("curve", x, y)
		at := f.koch(x, y, 0.0, size, depth)
		at = f.koch(at[0], at[1], -2*thirdTurn, size, depth)
		f.koch(at[0], at[1], 2*thirdTurn, size, depth)
	case "sierpinski":
		size := width * 8 / 10
		left := middleX - size/2
		bottom := middleY - size*rise/2
		f.sierpinski(point{left, bottom}, point{left + size, bottom},
			point{middleX, bottom + size*rise}, depth)
		plane.Path("splitting", nil, false, nil)
	default:
		f.hTree(middleX, middleY, width*45/100, depth)
	}
	return f.pieces
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	draw(plane, t, input.Get("shape").Str(), input.Get("depth").Int())
}
