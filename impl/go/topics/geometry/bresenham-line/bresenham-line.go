// Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//
// Step one pixel at a time along the axis the line covers more of. An integer error term tracks
// how far the true line has drifted from the pixel being drawn; once the drift passes half a
// pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
package bresenhamline

import (
	"strconv"

	"algoviz"
)

// light lights pixel (x, y) and writes the error term into it. y grows upward, so row 0 is the top.
func light(pixels *algoviz.Grid, lit [][]bool, x, y, errorTerm int) {
	r := pixels.Rows() - 1 - y
	pixels.Set(r, x, errorTerm)
	if lit[y][x] {
		pixels.Mark(r, x, "path")
	} else {
		pixels.Mark(r, x, "done")
	}
	lit[y][x] = true
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// bresenham lights the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. It returns them
// in order.
func bresenham(pixels *algoviz.Grid, t *algoviz.Tracer, lit [][]bool, x0, y0, x1, y1 int) [][2]int {
	dx := abs(x1 - x0)
	dy := abs(y1 - y0)
	sx := -1
	if x1 >= x0 {
		sx = 1
	}
	sy := -1
	if y1 >= y0 {
		sy = 1
	}
	// The octant comes down to three choices: which axis is longer, and which way each one runs.
	steep := dy > dx
	major, minor := dx, dy
	if steep {
		major, minor = dy, dx
		t.Set("major axis", "y")
	} else {
		t.Set("major axis", "x")
	}
	t.Set("step", "("+strconv.Itoa(sx)+", "+strconv.Itoa(sy)+")")
	errorTerm := 2*minor - major // twice the drift past the half-pixel mark, measured in units of 1 / major
	x := x0
	y := y0
	var line [][2]int
	for i := 0; i <= major; i++ {
		t.Set("error", errorTerm)
		light(pixels, lit, x, y, errorTerm)
		line = append(line, [2]int{x, y})
		if errorTerm > 0 { // the line has drifted more than half a pixel: step along the minor axis as well
			if steep {
				x += sx
			} else {
				y += sy
			}
			errorTerm -= 2 * major
		}
		errorTerm += 2 * minor
		if steep {
			y += sy
		} else {
			x += sx
		}
	}
	return line
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Lit")
	t.Legend("path", "Lit again")
	t.Legend("target", "End point")
	width := input.Get("width").Int()
	height := input.Get("height").Int()
	var rows []string
	for y := height - 1; y >= 0; y-- {
		rows = append(rows, strconv.Itoa(y))
	}
	var cols []string
	for x := 0; x < width; x++ {
		cols = append(cols, strconv.Itoa(x))
	}
	pixels := t.Table("pixels", rows, cols)
	lit := make([][]bool, height)
	for y := range lit {
		lit[y] = make([]bool, width)
	}
	for _, line := range input.Get("lines").Items() {
		ends := line.Ints()
		t.Note("Draw a line from (" + strconv.Itoa(ends[0]) + ", " + strconv.Itoa(ends[1]) + ") to (" + strconv.Itoa(ends[2]) +
			", " + strconv.Itoa(ends[3]) + ")")
		pixels.Mark(height-1-ends[3], ends[2], "target")
		bresenham(pixels, t, lit, ends[0], ends[1], ends[2], ends[3])
	}
}
