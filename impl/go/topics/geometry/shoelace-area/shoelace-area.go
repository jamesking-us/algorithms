// The shoelace formula: the signed area of a polygon from the cross products of its corners.
package shoelacearea

import (
	"strconv"

	"algoviz"
)

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// shoelace returns twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
// Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
// adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
func shoelace(plane *algoviz.Plane, t *algoviz.Tracer, table *algoviz.Grid, xs, ys []int) int {
	n := len(xs)
	total := 0
	for i := 0; i < n; i++ {
		j := (i + 1) % n
		plane.Pair(i, j)
		down := xs[i] * ys[j] // one lace of the shoe: x times the next y
		up := xs[j] * ys[i]   // the other lace: the next x times y
		term := down - up
		total += term
		// The triangle from the origin to this edge counts with a plus when the edge goes
		// counter-clockwise around the origin, and with a minus when it goes clockwise.
		triangle := [][2]float64{{0, 0}, {float64(xs[i]), float64(ys[i])}, {float64(xs[j]), float64(ys[j])}}
		if term >= 0 {
			plane.Path("triangle", triangle, true, "done")
		} else {
			plane.Path("triangle", triangle, true, "rejected")
		}
		table.Set(i, 2, down)
		table.Set(i, 3, up)
		table.Set(i, 4, term)
		table.Set(i, 5, total)
		t.Set("twice the area", total)
	}
	plane.Path("triangle", nil, false, nil)
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Adds area")
	t.Legend("rejected", "Takes area away")
	plane := t.Plane("plane", input.Get("plane"))
	polygon := input.Get("polygon").Items()
	n := len(polygon)
	xs := make([]int, n)
	ys := make([]int, n)
	for i := 0; i < n; i++ {
		xs[i] = polygon[i].At(0).Int()
		ys[i] = polygon[i].At(1).Int()
	}
	var names []string
	for i := 0; i < n; i++ {
		names = append(names, name(i))
	}
	for i := 0; i < n; i++ {
		plane.AddPoint(float64(xs[i]), float64(ys[i]), names[i], "dot")
	}
	plane.AddPoint(0, 0, "O", "diamond")
	var outline [][2]float64
	for i := 0; i < n; i++ {
		outline = append(outline, [2]float64{float64(xs[i]), float64(ys[i])})
	}
	plane.Path("polygon", outline, true, nil)
	table := t.Table("terms", names, []string{"x", "y", "x × next y", "next x × y", "term", "sum"})
	for i := 0; i < n; i++ {
		table.Set(i, 0, xs[i])
		table.Set(i, 1, ys[i])
	}
	total := shoelace(plane, t, table, xs, ys)
	// Half the sum is the area, and its sign says which way round the corners go.
	area := total
	if area < 0 {
		area = -area
	}
	t.Set("area", float64(area)/2.0)
	switch {
	case total > 0:
		t.Set("orientation", "counter-clockwise")
	case total < 0:
		t.Set("orientation", "clockwise")
	default:
		t.Set("orientation", "none: no area")
	}
}
