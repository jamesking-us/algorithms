// Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.
//
// Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
// In that eighth the circle moves left at most one column per row, so each step asks one
// question: is the point halfway between the two candidate columns inside the circle? An integer
// decision variable answers it, updated by additions alone. The circle's symmetry gives the other
// seven eighths for free.
package midpointcircle

import (
	"strconv"

	"algoviz"
)

// light lights pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top.
func light(pixels *algoviz.Grid, x, y int, state string) {
	if x >= 0 && x < pixels.Cols() && y >= 0 && y < pixels.Rows() {
		pixels.Mark(pixels.Rows()-1-y, x, state)
	}
}

// midpointCircle lights the circle of the given radius around (cx, cy). It returns the offsets computed in the
// first eighth.
func midpointCircle(pixels *algoviz.Grid, t *algoviz.Tracer, cx, cy, radius int) [][2]int {
	x := radius
	y := 0
	// d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
	// point halfway between columns x - 1 and x, one row up, is inside the circle.
	d := 1 - radius
	var eighth [][2]int
	for x >= y {
		t.Set("d", d)
		// The seven mirror images: swap x and y, change their signs.
		mirrors := [][2]int{{y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}}
		for _, mirror := range mirrors {
			light(pixels, cx+mirror[0], cy+mirror[1], "done")
		}
		// The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
		if cx+x >= 0 && cx+x < pixels.Cols() && cy+y >= 0 && cy+y < pixels.Rows() {
			pixels.Set(pixels.Rows()-1-(cy+y), cx+x, d)
		}
		light(pixels, cx+x, cy+y, "path")
		eighth = append(eighth, [2]int{x, y})
		y++
		if d < 0 { // the midpoint is inside the circle: stay in this column
			d += 2*y + 1
		} else { // the midpoint is outside: move one column in
			x--
			d += 2*(y-x) + 1
		}
	}
	return eighth
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Computed")
	t.Legend("done", "Mirrored")
	size := input.Get("size").Int()
	var rows, cols []string
	for k := 0; k < size; k++ {
		rows = append(rows, strconv.Itoa(size-1-k))
		cols = append(cols, strconv.Itoa(k))
	}
	pixels := t.Table("pixels", rows, cols)
	for _, circle := range input.Get("circles").Items() {
		c := circle.Ints()
		t.Note("Draw a circle of radius " + strconv.Itoa(c[2]) + " around (" + strconv.Itoa(c[0]) + ", " + strconv.Itoa(c[1]) + ")")
		midpointCircle(pixels, t, c[0], c[1], c[2])
	}
}
