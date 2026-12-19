// Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
// of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
// cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
// separate reads from a sorted index.
package spacefillingcurves

import (
	"slices"
	"strconv"

	"algoviz"
)

// Columns of the encoding table.
const (
	xBit   = 0
	yBit   = 1
	zDigit = 2
	hX     = 3
	hY     = 4
	hDigit = 5
)

// zIndex interleaves the bits: x's bits go to the even positions, y's to the odd ones.
func zIndex(x, y, order int) int {
	z := 0
	for b := 0; b < order; b++ {
		z |= ((x >> b) & 1) << (2 * b)
		z |= ((y >> b) & 1) << (2*b + 1)
	}
	return z
}

// zCell is the cell with Z index z: de-interleave the bits.
func zCell(z, order int) (int, int) {
	x := 0
	y := 0
	for b := 0; b < order; b++ {
		x |= ((z >> (2 * b)) & 1) << b
		y |= ((z >> (2*b + 1)) & 1) << b
	}
	return x, y
}

// rotate turns a quadrant of side s so that the curve inside it starts and ends where the order above needs it.
func rotate(s, x, y, rx, ry int) (int, int) {
	if ry == 0 {
		if rx == 1 {
			x = s - 1 - x
			y = s - 1 - y
		}
		return y, x
	}
	return x, y
}

// hilbertIndex picks the quadrant from the top bits, adds the cells of the quadrants before it, rotates,
// and repeats. With a table, each level's bits and digit are shown in its row.
func hilbertIndex(x, y, order int, table *algoviz.Grid) int {
	n := 1 << order
	d := 0
	s := n / 2
	level := 0
	for s > 0 {
		rx := 0
		if x&s != 0 {
			rx = 1
		}
		ry := 0
		if y&s != 0 {
			ry = 1
		}
		digit := (3 * rx) ^ ry // which quarter of the curve, 0 to 3, the cell is in at this level
		if table != nil {
			table.Set(level, hX, rx)
			table.Set(level, hY, ry)
			table.Set(level, hDigit, digit)
		}
		d += s * s * digit
		x, y = rotate(n, x, y, rx, ry)
		s /= 2
		level++
	}
	return d
}

// hilbertCell is the cell with Hilbert index d, built up from the lowest level.
func hilbertCell(d, order int) (int, int) {
	n := 1 << order
	x := 0
	y := 0
	t := d
	for s := 1; s < n; s *= 2 {
		rx := 1 & (t / 2)
		ry := 1 & (t ^ rx)
		tx, ty := rotate(s, x, y, rx, ry)
		x = tx + s*rx
		y = ty + s*ry
		t /= 4
	}
	return x, y
}

func cell(d, order int, hilbert bool) (int, int) {
	if hilbert {
		return hilbertCell(d, order)
	}
	return zCell(d, order)
}

func abs(v int) int {
	if v < 0 {
		return -v
	}
	return v
}

// draw draws the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch.
func draw(plane *algoviz.Plane, order int, hilbert bool) int {
	n := 1 << order
	var cells [][2]float64
	jumps := 0
	for d := 0; d < n*n; d++ {
		cx, cy := cell(d, order, hilbert)
		if len(cells) > 0 {
			last := cells[len(cells)-1]
			if abs(cx-int(last[0]))+abs(cy-int(last[1])) > 1 {
				jumps++
			}
		}
		cells = append(cells, [2]float64{float64(cx), float64(cy)})
		if d%4 == 3 || d == n*n-1 {
			plane.Path("curve", cells, false, "visited")
		}
	}
	return jumps
}

// ranges groups sorted indexes into runs of consecutive numbers.
func ranges(indexes []int) [][2]int {
	var runs [][2]int
	for _, d := range indexes {
		if len(runs) > 0 && runs[len(runs)-1][1] == d-1 {
			runs[len(runs)-1][1] = d
		} else {
			runs = append(runs, [2]int{d, d})
		}
	}
	return runs
}

// query turns the rectangle of cells into ranges along the curve, and draws each range. Returns the
// number of ranges.
func query(plane *algoviz.Plane, box []int, order int, hilbert bool, t *algoviz.Tracer) int {
	x1 := box[0]
	y1 := box[1]
	x2 := box[2]
	y2 := box[3]
	plane.Path("query", [][2]float64{{float64(x1) - 0.5, float64(y1) - 0.5}, {float64(x2) + 0.5, float64(y1) - 0.5},
		{float64(x2) + 0.5, float64(y2) + 0.5}, {float64(x1) - 0.5, float64(y2) + 0.5}}, true, "frontier")
	var indexes []int
	for y := y1; y <= y2; y++ {
		for x := x1; x <= x2; x++ {
			if hilbert {
				indexes = append(indexes, hilbertIndex(x, y, order, nil))
			} else {
				indexes = append(indexes, zIndex(x, y, order))
			}
		}
	}
	slices.Sort(indexes)
	name := "Z ranges"
	if hilbert {
		name = "Hilbert ranges"
	}
	found := t.SymbolList(name)
	runs := ranges(indexes)
	for k, run := range runs {
		lo := run[0]
		hi := run[1]
		var cells [][2]float64
		for d := lo; d <= hi; d++ {
			cx, cy := cell(d, order, hilbert)
			cells = append(cells, [2]float64{float64(cx), float64(cy)})
		}
		if len(cells) == 1 {
			only := cells[0] // a range of one cell is drawn as a short stroke
			cells = [][2]float64{{only[0] - 0.25, only[1]}, {only[0] + 0.25, only[1]}}
		}
		plane.Path("range "+strconv.Itoa(k+1), cells, false, "target")
		if hi > lo {
			found.Append(strconv.Itoa(lo) + "-" + strconv.Itoa(hi))
		} else {
			found.Append(strconv.Itoa(lo))
		}
	}
	return len(runs)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Curve")
	t.Legend("frontier", "Query")
	t.Legend("target", "Range read")
	order := input.Get("order").Int()
	n := 1 << order
	px := input.Get("point").At(0).Int()
	py := input.Get("point").At(1).Int()
	top := strconv.FormatFloat(float64(n)-0.5, 'g', -1, 64)
	spec := algoviz.MustParseJSON("{\"x_min\": -0.5, \"x_max\": " + top + ", \"y_min\": -0.5, \"y_max\": " + top +
		", \"x_label\": \"x\", \"y_label\": \"y\"}")
	zPlane := t.Plane("Z-order", spec)
	hPlane := t.Plane("Hilbert", spec)
	t.Note("The grid is " + strconv.Itoa(n) + " by " + strconv.Itoa(n) +
		". The Z-order curve visits the cells in the order of their interleaved bits")
	zJumps := draw(zPlane, order, false)
	t.Set("Z jumps", zJumps)
	t.Note("The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour")
	hJumps := draw(hPlane, order, true)
	t.Set("Hilbert jumps", hJumps)
	zPlane.AddPoint(float64(px), float64(py), "P", "diamond")
	hPlane.AddPoint(float64(px), float64(py), "P", "diamond")
	var rows []string
	for b := order - 1; b >= 0; b-- {
		rows = append(rows, "bit "+strconv.Itoa(b))
	}
	table := t.Table("encoding", rows, []string{"x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"})
	for level := 0; level < order; level++ {
		b := order - 1 - level
		xb := (px >> b) & 1
		yb := (py >> b) & 1
		table.Set(level, xBit, xb)
		table.Set(level, yBit, yb)
		table.Set(level, zDigit, 2*yb+xb)
	}
	z := zIndex(px, py, order)
	t.Set("Z index", z)
	t.Note("P = (" + strconv.Itoa(px) + ", " + strconv.Itoa(py) + "). Its Z index is its digits read top to bottom, two bits each: " +
		strconv.Itoa(z) + ". The Hilbert digits come from the same bits after each level's rotation")
	h := hilbertIndex(px, py, order, table)
	t.Set("Hilbert index", h)
	box := input.Get("query").Ints()
	zRanges := query(zPlane, box, order, false, t)
	t.Set("Z ranges", zRanges)
	hRanges := query(hPlane, box, order, true, t)
	t.Set("Hilbert ranges", hRanges)
	unit := "ranges"
	if zRanges == 1 {
		unit = "range"
	}
	t.Note("The query covers " + strconv.Itoa((box[2]-box[0]+1)*(box[3]-box[1]+1)) + " cells. Read from an index sorted " +
		"along the curve, it takes " + strconv.Itoa(zRanges) + " " + unit + " on the Z curve and " + strconv.Itoa(hRanges) +
		" on the Hilbert curve")
}
