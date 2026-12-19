// Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//
// Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
// column the true line passes between two pixels; light both, each with the share of the line
// that is nearer to it. The fractional part of the line's height decides the split.
package wuline

import (
	"math"
	"strconv"

	"algoviz"
)

// plot adds coverage of ink to pixel (x, y). y grows upward, so row 0 is the top. Ink already there
// (from another line) is kept: the new ink covers the share of the pixel that is still blank, so a
// pixel never gets brighter than 1.
func plot(wu *algoviz.Grid, x, y int, coverage float64) {
	r := wu.Rows() - 1 - y
	if coverage <= 0.0 || r < 0 || r >= wu.Rows() || x < 0 || x >= wu.Cols() {
		return
	}
	old := wu.GetReal(r, x)
	brightness := old + coverage - old*coverage
	wu.SetReal(r, x, brightness)
	if brightness >= 0.5 {
		wu.Mark(r, x, "done")
	} else {
		wu.Mark(r, x, "visited")
	}
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// wuLine draws the line from (x0, y0) to (x1, y1) into wu, and the one-pixel-per-column line into jagged.
func wuLine(wu, jagged *algoviz.Grid, t *algoviz.Tracer, x0, y0, x1, y1 int) {
	// Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
	steep := abs(y1-y0) > abs(x1-x0)
	if steep {
		x0, y0 = y0, x0
		x1, y1 = y1, x1
	}
	if x0 > x1 {
		x0, x1 = x1, x0
		y0, y1 = y1, y0
	}
	dx := x1 - x0
	dy := y1 - y0
	if dx != 0 {
		t.Set("gradient", float64(dy)/float64(dx))
	} else {
		t.Set("gradient", 0.0)
	}

	for x := x0; x <= x1; x++ {
		// Where the true line crosses this column. The product is a whole number, so the end lands exactly.
		y := float64(y0)
		if dx != 0 {
			y = float64(y0) + float64(dy*(x-x0))/float64(dx)
		}
		below := int(math.Floor(y))
		fraction := y - float64(below)
		t.Set("y", y)
		// The pixel below gets the share the line is far from the one above, and vice versa.
		if steep {
			plot(wu, below, x, 1.0-fraction)
			plot(wu, below+1, x, fraction)
		} else {
			plot(wu, x, below, 1.0-fraction)
			plot(wu, x, below+1, fraction)
		}
		// Bresenham lights only the nearer of the two pixels, at full brightness.
		nearest := below
		if fraction > 0.5 {
			nearest = below + 1
		}
		a, b := x, nearest
		if steep {
			a, b = nearest, x
		}
		r := jagged.Rows() - 1 - b
		jagged.Set(r, a, 1)
		jagged.Mark(r, a, "done")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Half covered or more")
	t.Legend("visited", "Less than half covered")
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
	wu := t.Table("anti-aliased", rows, cols)
	jagged := t.Table("one pixel per column", rows, cols)
	for _, line := range input.Get("lines").Items() {
		ends := line.Ints()
		t.Note("Draw a line from (" + strconv.Itoa(ends[0]) + ", " + strconv.Itoa(ends[1]) + ") to (" + strconv.Itoa(ends[2]) +
			", " + strconv.Itoa(ends[3]) + ")")
		wuLine(wu, jagged, t, ends[0], ends[1], ends[2], ends[3])
	}
}
