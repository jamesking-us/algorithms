// Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//
// An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
// join the active edge list when their row comes and leave it after their top. Sorted by where
// they cross the row, the active edges pair up: the pixels between the first and second are
// inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
// from one row to the next, kept as an exact fraction in integers.
package scanlinefill

import (
	"strconv"
	"strings"

	"algoviz"
)

const labels = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"

// edge crosses row y at x = num / dy, and num grows by dx from one row to the next.
type edge struct {
	yMax int
	num  int
	dy   int
	dx   int
}

// edgeName names edge i of an n-cornered polygon, which runs from corner i to the next corner, so AB, BC, ...,
// and back to A.
func edgeName(i, n int) string {
	return labels[i:i+1] + labels[(i+1)%n:(i+1)%n+1]
}

// ceilDiv is the smallest integer at least a / b, for a >= 0 and b > 0.
func ceilDiv(a, b int) int {
	return (a + b - 1) / b
}

// buildEdgeTable files every edge that is not horizontal under its lowest row.
func buildEdgeTable(table *algoviz.Buckets, polygon [][]int, yLow int) []*edge {
	var edges []*edge
	n := len(polygon)
	for i := 0; i < n; i++ {
		xa := polygon[i][0]
		ya := polygon[i][1]
		xb := polygon[(i+1)%n][0]
		yb := polygon[(i+1)%n][1]
		if ya > yb {
			xa, ya, xb, yb = xb, yb, xa, ya
		}
		edges = append(edges, &edge{yb, xa * (yb - ya), yb - ya, xb - xa})
		if ya != yb {
			table.PutLabelled(ya-yLow, i, edgeName(i, n))
		}
	}
	return edges
}

// comesBefore tells whether edge a crosses the row left of edge b. Ties go to the edge that leans further left,
// then the first.
func comesBefore(edges []*edge, a, b int) bool {
	ea := edges[a]
	eb := edges[b]
	xa := ea.num * eb.dy
	xb := eb.num * ea.dy
	if xa != xb {
		return xa < xb
	}
	sa := ea.dx * eb.dy
	sb := eb.dx * ea.dy
	if sa != sb {
		return sa < sb
	}
	return a < b
}

func lowest(polygon [][]int) int {
	low := polygon[0][1]
	for _, corner := range polygon {
		low = min(low, corner[1])
	}
	return low
}

func highest(polygon [][]int) int {
	high := polygon[0][1]
	for _, corner := range polygon {
		high = max(high, corner[1])
	}
	return high
}

// scanlineFill fills the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
// left or bottom edge. It returns the number of pixels filled.
func scanlineFill(pixels *algoviz.Grid, table *algoviz.Buckets, activeEdges *algoviz.Grid, t *algoviz.Tracer, polygon [][]int) int {
	n := len(polygon)
	yLow := lowest(polygon)
	yHigh := highest(polygon)
	edges := buildEdgeTable(table, polygon, yLow)
	rows := make([]int, n) // each edge's row in the active edges table
	count := 0
	for i := 0; i < n; i++ {
		if edges[i].dy != 0 {
			rows[i] = count
			count++
		} else {
			rows[i] = -1
		}
	}
	var active []int
	filled := 0
	for y := yLow; y < yHigh; y++ {
		t.Set("y", y)
		// Edges whose lowest row this is join the active list.
		bucket := y - yLow
		for table.Size(bucket) > 0 {
			i := table.PeekKey(bucket, 0)
			table.Remove(bucket, 0)
			active = append(active, i)
			e := edges[i]
			activeEdges.SetReal(rows[i], 0, float64(e.num)/float64(e.dy))
			activeEdges.SetReal(rows[i], 1, float64(e.dx)/float64(e.dy))
			activeEdges.Set(rows[i], 2, e.yMax)
		}
		// Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
		for k := 1; k < len(active); k++ {
			for j := k; j > 0 && comesBefore(edges, active[j], active[j-1]); j-- {
				active[j], active[j-1] = active[j-1], active[j]
			}
		}
		var order []string
		for _, i := range active {
			order = append(order, edgeName(i, n))
		}
		t.Set("active edges", strings.Join(order, " "))
		// Fill between the first and second crossing, the third and fourth, and so on.
		r := pixels.Rows() - 1 - y
		for k := 0; k+1 < len(active); k += 2 {
			left := edges[active[k]]
			right := edges[active[k+1]]
			activeEdges.Mark(rows[active[k]], 0, "active")
			activeEdges.Mark(rows[active[k+1]], 0, "active")
			for x := ceilDiv(left.num, left.dy); x < ceilDiv(right.num, right.dy); x++ {
				pixels.Mark(r, x, "done")
				filled++
			}
			activeEdges.Mark(rows[active[k]], 0, "idle")
			activeEdges.Mark(rows[active[k+1]], 0, "idle")
		}
		// Edges whose top is the next row leave; the others step their crossing along.
		var still []int
		for _, i := range active {
			e := edges[i]
			if e.yMax == y+1 {
				activeEdges.Clear(rows[i], 0)
				activeEdges.Clear(rows[i], 1)
				activeEdges.Clear(rows[i], 2)
				activeEdges.Mark(rows[i], 0, "rejected")
			} else {
				e.num += e.dx
				activeEdges.SetReal(rows[i], 0, float64(e.num)/float64(e.dy))
				still = append(still, i)
			}
		}
		active = still
	}
	t.Set("filled", filled)
	return filled
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Corner")
	t.Legend("done", "Filled")
	t.Legend("active", "Span ends")
	t.Legend("rejected", "Finished")
	width := input.Get("width").Int()
	height := input.Get("height").Int()
	corners := input.Get("polygon").Items()
	n := len(corners)
	polygon := make([][]int, n)
	for i := 0; i < n; i++ {
		polygon[i] = corners[i].Ints()
	}
	var rowLabels []string
	for y := height - 1; y >= 0; y-- {
		rowLabels = append(rowLabels, strconv.Itoa(y))
	}
	var colLabels []string
	for x := 0; x < width; x++ {
		colLabels = append(colLabels, strconv.Itoa(x))
	}
	pixels := t.Table("pixels", rowLabels, colLabels)
	for _, corner := range polygon {
		pixels.Mark(height-1-corner[1], corner[0], "target")
	}
	yLow := lowest(polygon)
	yHigh := highest(polygon)
	var scanlines []string
	for y := yLow; y < yHigh; y++ {
		scanlines = append(scanlines, "y="+strconv.Itoa(y))
	}
	table := t.Buckets("edge table", yHigh-yLow, scanlines...)
	names := []string{}
	for i := 0; i < n; i++ {
		if polygon[i][1] != polygon[(i+1)%n][1] {
			names = append(names, edgeName(i, n))
		}
	}
	activeEdges := t.Table("active edges", names, []string{"x", "dx/dy", "y max"})
	scanlineFill(pixels, table, activeEdges, t, polygon)
}
