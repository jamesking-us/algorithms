// Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//
// Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
// Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
// beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
// the segment crosses one of the lines it is beyond, and look at the codes again.
package cohensutherlandclipping

import (
	"strconv"

	"algoviz"
)

const (
	top    = 8
	bottom = 4
	right  = 2
	left   = 1
)

var (
	bits  = []int{top, bottom, right, left}
	edges = []string{"top", "bottom", "right", "left"}
)

// window is the clipping rectangle.
type window struct {
	xMin, yMin, xMax, yMax float64
}

// outcode tells which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it.
func outcode(w window, x, y float64) int {
	code := 0
	if y > w.yMax {
		code |= top
	} else if y < w.yMin {
		code |= bottom
	}
	if x > w.xMax {
		code |= right
	} else if x < w.xMin {
		code |= left
	}
	return code
}

// showCode writes an outcode into its row of the table, one bit per column.
func showCode(codes *algoviz.Grid, row, code int) {
	for c := 0; c < 4; c++ {
		if code&bits[c] != 0 {
			codes.Set(row, c, 1)
		} else {
			codes.Set(row, c, 0)
		}
	}
}

func segment(x0, y0, x1, y1 float64) [][2]float64 {
	return [][2]float64{{x0, y0}, {x1, y1}}
}

// clip clips segment k, between points p and q. It returns the part inside the window, or nil if there is none.
func clip(plane *algoviz.Plane, codes *algoviz.Grid, t *algoviz.Tracer, w window, p, q, k int) []float64 {
	x0 := plane.X(p)
	y0 := plane.Y(p)
	x1 := plane.X(q)
	y1 := plane.Y(q)
	startX0 := x0
	startY0 := y0
	startX1 := x1
	startY1 := y1
	code0 := outcode(w, x0, y0)
	showCode(codes, 0, code0)
	code1 := outcode(w, x1, y1)
	showCode(codes, 1, code1)
	name := strconv.Itoa(k)
	for {
		if code0|code1 == 0 {
			t.Note("Both outcodes are 0000: the whole segment is inside. Keep it.")
			plane.Path("segment "+name, segment(x0, y0, x1, y1), false, "done")
			plane.MarkAll([]int{p, q}, "done")
			return []float64{x0, y0, x1, y1}
		}
		if code0&code1 != 0 {
			t.Note("The outcodes share a bit: both ends are beyond the same line. Nothing is inside.")
			plane.Path("segment "+name, segment(x0, y0, x1, y1), false, "rejected")
			plane.MarkAll([]int{p, q}, "rejected")
			return nil
		}
		// At least one end is outside, and the segment may still cross the window: move that end
		// to where the segment crosses the first line its code says it is beyond.
		row := 1
		code := code1
		if code0 != 0 {
			row = 0
			code = code0
		}
		var column int
		var x, y float64
		var line [][2]float64
		switch {
		case code&top != 0:
			column = 0
			x = x0 + (x1-x0)*(w.yMax-y0)/(y1-y0)
			y = w.yMax
			line = segment(plane.XMin(), w.yMax, plane.XMax(), w.yMax)
		case code&bottom != 0:
			column = 1
			x = x0 + (x1-x0)*(w.yMin-y0)/(y1-y0)
			y = w.yMin
			line = segment(plane.XMin(), w.yMin, plane.XMax(), w.yMin)
		case code&right != 0:
			column = 2
			x = w.xMax
			y = y0 + (y1-y0)*(w.xMax-x0)/(x1-x0)
			line = segment(w.xMax, plane.YMin(), w.xMax, plane.YMax())
		default:
			column = 3
			x = w.xMin
			y = y0 + (y1-y0)*(w.xMin-x0)/(x1-x0)
			line = segment(w.xMin, plane.YMin(), w.xMin, plane.YMax())
		}
		t.Set("clip against", edges[column])
		codes.Mark(row, column, "pivot")
		plane.Path("clip line", line, false, "pivot")
		// Everything from the original end to the crossing is outside: grey it out, then move the end.
		if row == 0 {
			plane.Path("piece cut off at P"+name, segment(startX0, startY0, x, y), false, "rejected")
			plane.Move(p, x, y)
			x0 = x
			y0 = y
			code0 = outcode(w, x0, y0)
		} else {
			plane.Path("piece cut off at Q"+name, segment(startX1, startY1, x, y), false, "rejected")
			plane.Move(q, x, y)
			x1 = x
			y1 = y
			code1 = outcode(w, x1, y1)
		}
		plane.Path("segment "+name, segment(x0, y0, x1, y1), false, "active")
		plane.Path("clip line", nil, false, nil)
		codes.Mark(row, column, "idle")
		if row == 0 {
			showCode(codes, row, code0)
		} else {
			showCode(codes, row, code1)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Window")
	t.Legend("pivot", "Clip line")
	t.Legend("active", "Being clipped")
	t.Legend("done", "Kept")
	t.Legend("rejected", "Cut off")
	plane := t.Plane("plane", input.Get("plane"))
	bounds := input.Get("window")
	w := window{bounds.At(0).Float(), bounds.At(1).Float(), bounds.At(2).Float(), bounds.At(3).Float()}
	plane.Path("window", [][2]float64{{w.xMin, w.yMin}, {w.xMax, w.yMin}, {w.xMax, w.yMax}, {w.xMin, w.yMax}}, true, "target")
	codes := t.Table("outcodes", []string{"P", "Q"}, edges)
	k := 0
	for _, ends := range input.Get("segments").Items() {
		k++
		p := plane.AddPoint(ends.At(0).Float(), ends.At(1).Float(), "P"+strconv.Itoa(k), "dot")
		q := plane.AddPoint(ends.At(2).Float(), ends.At(3).Float(), "Q"+strconv.Itoa(k), "dot")
		plane.Path("segment "+strconv.Itoa(k), segment(plane.X(p), plane.Y(p), plane.X(q), plane.Y(q)), false, "active")
		clip(plane, codes, t, w, p, q, k)
	}
}
