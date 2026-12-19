// Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.
package pointinpolygon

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

// inside tells whether the point is inside the polygon. The polygon lists the corners in order, each as {x, y};
// the last joins the first. A point exactly on the boundary may be reported either way.
func inside(plane *algoviz.Plane, t *algoviz.Tracer, polygon [][2]float64, point int) bool {
	x := plane.X(point)
	y := plane.Y(point)
	plane.Path("ray", [][2]float64{{x, y}, {plane.XMax(), y}}, false, "active")
	crossings := 0
	var marks []int
	t.Set("crossings", crossings)
	for i := 0; i < len(polygon); i++ {
		ax := polygon[i][0]
		ay := polygon[i][1]
		bx := polygon[(i+1)%len(polygon)][0]
		by := polygon[(i+1)%len(polygon)][1]
		plane.Path("edge", [][2]float64{{ax, ay}, {bx, by}}, false, "frontier")
		// The half-open rule: an end exactly level with the point counts as below it. An edge then
		// meets the ray's line only if exactly one of its ends is above, and a level edge never does.
		if (ay > y) != (by > y) {
			// Where the edge is level with the point. It is a crossing if that is to the right.
			levelX := ax + (y-ay)*(bx-ax)/(by-ay)
			if levelX > x {
				crossings++
				marks = append(marks, plane.AddPoint(levelX, y, nil, "diamond"))
				t.Set("crossings", crossings)
			}
		}
	}
	// Each crossing passes from inside to outside or back, and far to the right is outside.
	odd := crossings%2 == 1
	if odd {
		plane.Mark(point, "done")
	} else {
		plane.Mark(point, "rejected")
	}
	if len(marks) > 0 {
		plane.RemoveAll(marks)
	}
	return odd
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var polygon [][2]float64
	for _, corner := range input.Get("polygon").Items() {
		polygon = append(polygon, [2]float64{corner.At(0).Float(), corner.At(1).Float()})
	}
	plane.Path("polygon", polygon, true, nil)
	count := 0
	for _, query := range input.Get("queries").Items() {
		point := plane.AddPoint(query.At(0).Float(), query.At(1).Float(), name(count), "dot")
		inside(plane, t, polygon, point)
		count++
	}
	plane.Path("edge", nil, false, nil)
	plane.Path("ray", nil, false, nil)
}
