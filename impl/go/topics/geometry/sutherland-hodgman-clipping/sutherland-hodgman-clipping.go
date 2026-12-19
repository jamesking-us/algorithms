// Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//
// Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
// part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
// line a new vertex is made at the crossing. The output of one pass is the input of the next.
package sutherlandhodgmanclipping

import (
	"strconv"
	"strings"

	"algoviz"
)

const far = 100.0 // how far to extend a window edge each way, to draw the whole line it lies on

// cross is positive when p is left of the directed line a -> b, negative when right, zero when on it.
func cross(ax, ay, bx, by, px, py float64) float64 {
	return (bx-ax)*(py-ay) - (by-ay)*(px-ax)
}

// names is the polygon's vertices by name, for the variables panel.
func names(labels []string, polygon []int) string {
	if len(polygon) == 0 {
		return "(empty)"
	}
	var parts []string
	for _, p := range polygon {
		parts = append(parts, labels[p])
	}
	return strings.Join(parts, " ")
}

func positions(plane *algoviz.Plane, polygon []int) [][2]float64 {
	var out [][2]float64
	for _, p := range polygon {
		out = append(out, [2]float64{plane.X(p), plane.Y(p)})
	}
	return out
}

// keep adds point p to the end of this pass's output, and to the line drawn through it.
func keep(plane *algoviz.Plane, t *algoviz.Tracer, labels []string, output *[]int, p int) {
	*output = append(*output, p)
	if len(*output) == 1 {
		plane.Path("output", [][2]float64{{plane.X(p), plane.Y(p)}}, false, "tree")
	} else {
		plane.Extend("output", plane.X(p), plane.Y(p))
	}
	t.Set("output", names(labels, *output))
}

// clipPass keeps the part of the polygon left of the line a -> b. It returns the new polygon's vertices.
// labels names every point so far; the first corners are the polygon's own corners and the rest are
// crossings, numbered from 1.
func clipPass(plane *algoviz.Plane, t *algoviz.Tracer, labels *[]string, corners int, polygon []int,
	ax, ay, bx, by float64) []int {
	var output []int
	s := polygon[len(polygon)-1]
	for _, e := range polygon {
		plane.Pair(s, e)
		sSide := cross(ax, ay, bx, by, plane.X(s), plane.Y(s))
		eSide := cross(ax, ay, bx, by, plane.X(e), plane.Y(e))
		if (sSide >= 0) != (eSide >= 0) {
			// The edge s -> e crosses the line: make a vertex where it does.
			x := plane.X(s) + (plane.X(e)-plane.X(s))*sSide/(sSide-eSide)
			y := plane.Y(s) + (plane.Y(e)-plane.Y(s))*sSide/(sSide-eSide)
			*labels = append(*labels, strconv.Itoa(len(*labels)-corners+1))
			crossing := plane.AddPoint(x, y, (*labels)[len(*labels)-1], "diamond")
			keep(plane, t, *labels, &output, crossing)
		}
		if eSide >= 0 { // e is inside, or on the line: keep it
			plane.Mark(e, "done")
			keep(plane, t, *labels, &output, e)
		} else {
			plane.Mark(e, "rejected")
		}
		s = e
	}
	return output
}

// sutherlandHodgman clips the polygon against each edge of the convex window, given counter-clockwise. It returns
// what is left.
func sutherlandHodgman(plane *algoviz.Plane, t *algoviz.Tracer, labels []string, polygon []int, window [][2]float64) []int {
	corners := len(labels)
	for i := 0; i < len(window); i++ {
		ax := window[i][0]
		ay := window[i][1]
		bx := window[(i+1)%len(window)][0]
		by := window[(i+1)%len(window)][1]
		farA := [2]float64{ax - far*(bx-ax), ay - far*(by-ay)}
		farB := [2]float64{bx + far*(bx-ax), by + far*(by-ay)}
		plane.Path("clip line", [][2]float64{farA, farB}, false, "pivot")
		t.Set("input", names(labels, polygon))
		t.Set("output", names(labels, nil))
		polygon = clipPass(plane, t, &labels, corners, polygon, ax, ay, bx, by)
		plane.Path("output", nil, false, nil)
		if len(polygon) == 0 {
			plane.Path("polygon", nil, false, nil)
			t.Note("Nothing is left: the polygon and the window do not overlap.")
			break
		}
		plane.Path("polygon", positions(plane, polygon), true, "active")
	}
	plane.Path("clip line", nil, false, nil)
	if len(polygon) > 0 {
		plane.Path("polygon", positions(plane, polygon), true, "done")
	}
	return polygon
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Window")
	t.Legend("pivot", "Clip line")
	t.Legend("active", "Polygon")
	t.Legend("tree", "Output of this pass")
	t.Legend("done", "Inside")
	t.Legend("rejected", "Outside")
	plane := t.Plane("plane", input.Get("plane"))
	var window [][2]float64
	for _, corner := range input.Get("window").Items() {
		window = append(window, [2]float64{corner.At(0).Float(), corner.At(1).Float()})
	}
	plane.Path("window", window, true, "target")
	var labels []string
	var polygon []int
	for _, corner := range input.Get("polygon").Items() {
		labels = append(labels, string(rune('A'+len(labels))))
		polygon = append(polygon, plane.AddPoint(corner.At(0).Float(), corner.At(1).Float(), labels[len(labels)-1], "dot"))
	}
	plane.Path("polygon", positions(plane, polygon), true, "active")
	sutherlandHodgman(plane, t, labels, polygon, window)
}
