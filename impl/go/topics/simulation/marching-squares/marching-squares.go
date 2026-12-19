// Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//
// The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
// level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
// bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
// them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
// two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
// the inside corners join through the middle of the cell.
package marchingsquares

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	top    = 0
	right  = 1
	bottom = 2
	left   = 3
)

// The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
// `segments` swaps them when the middle is inside.
var cases = [][][2]int{
	{}, {{left, bottom}}, {{bottom, right}}, {{left, right}},
	{{top, right}}, {{left, bottom}, {top, right}}, {{top, bottom}}, {{left, top}},
	{{left, top}}, {{top, bottom}}, {{left, top}, {bottom, right}}, {{top, right}},
	{{left, right}}, {{bottom, right}}, {{left, bottom}}, {},
}

// caseNumber gives the cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1.
func caseNumber(values [][]int, r, c int, level float64) int {
	number := 0
	if float64(values[r][c]) >= level {
		number += 8
	}
	if float64(values[r][c+1]) >= level {
		number += 4
	}
	if float64(values[r+1][c+1]) >= level {
		number += 2
	}
	if float64(values[r+1][c]) >= level {
		number++
	}
	return number
}

// segments returns the edge pairs to join. In the two saddle cases a middle at or above the level joins the inside
// corners, which cuts off the two outside corners instead.
func segments(values [][]int, r, c, number int, level float64) [][2]int {
	if number == 5 || number == 10 {
		middle := values[r][c] + values[r][c+1] + values[r+1][c+1] + values[r+1][c]
		if float64(middle) >= 4.0*level {
			return cases[15-number]
		}
	}
	return cases[number]
}

// crossing is where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner
// (i, j) of the grid is at x = j, y = rows - i, so the picture is the right way up.
func crossing(values [][]int, rows, r, c, edge int, level float64) [2]float64 {
	var ends [4]int
	switch edge {
	case top:
		ends = [4]int{r, c, r, c + 1}
	case right:
		ends = [4]int{r, c + 1, r + 1, c + 1}
	case bottom:
		ends = [4]int{r + 1, c, r + 1, c + 1}
	default:
		ends = [4]int{r, c, r + 1, c}
	}
	r1 := ends[0]
	c1 := ends[1]
	r2 := ends[2]
	c2 := ends[3]
	a := values[r1][c1]
	b := values[r2][c2]
	t := (level - float64(a)) / float64(b-a)
	return [2]float64{float64(c1) + t*float64(c2-c1), float64(rows-r1) + t*float64((rows-r2)-(rows-r1))}
}

// marchingSquares visits every cell, records its case and draws its pieces of contour. Returns the number of pieces.
func marchingSquares(plane *algoviz.Plane, grid *algoviz.Grid, t *algoviz.Tracer, values [][]int, level float64) int {
	rows := len(values) - 1
	cols := len(values[0]) - 1
	pieces := 0
	for r := 0; r < rows; r++ {
		for c := 0; c < cols; c++ {
			x, y := float64(c), float64(rows-r)
			plane.Path("cell", [][2]float64{{x, y}, {x + 1, y}, {x + 1, y - 1}, {x, y - 1}}, true, "active")
			number := caseNumber(values, r, c, level)
			grid.Set(r, c, number)
			for _, pair := range segments(values, r, c, number, level) {
				pieces++
				plane.Path("piece "+strconv.Itoa(pieces), [][2]float64{crossing(values, rows, r, c, pair[0], level),
					crossing(values, rows, r, c, pair[1], level)}, false, "path")
			}
		}
	}
	plane.Path("cell", nil, false, nil)
	t.Set("pieces", pieces)
	return pieces
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Inside (at or above the level)")
	t.Legend("active", "Cell being cased")
	t.Legend("path", "Contour")
	var values [][]int
	for _, row := range input.Get("values").Items() {
		values = append(values, row.Ints())
	}
	level := input.Get("level").Float()
	rows := len(values) - 1
	cols := len(values[0]) - 1
	plane := t.Plane("field", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(cols)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(rows)+"}"))
	plane.SetField(cols+1, rows+1, func(x, y float64) float64 { return float64(values[rows-int(y)][int(x)]) }, false)
	var inside []int
	for i := 0; i <= rows; i++ {
		for j := 0; j <= cols; j++ {
			point := plane.AddPoint(float64(j), float64(rows-i), strconv.Itoa(values[i][j]), "dot")
			if float64(values[i][j]) >= level {
				inside = append(inside, point)
			}
		}
	}
	plane.MarkAll(inside, "done")
	row := "\"" + strings.Repeat(".", cols) + "\""
	lines := make([]string, rows)
	for r := range lines {
		lines[r] = row
	}
	grid := t.Grid("cases", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(lines, ", ")+"]}"))
	t.Set("level", level)
	marchingSquares(plane, grid, t, values, level)
}
