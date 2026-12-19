// Ear clipping: triangulate a simple polygon by cutting off one ear at a time.
package earclipping

import (
	"slices"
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

// cross is twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
// (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
func cross(plane *algoviz.Plane, o, a, b int) float64 {
	ax := plane.X(a) - plane.X(o)
	ay := plane.Y(a) - plane.Y(o)
	bx := plane.X(b) - plane.X(o)
	by := plane.Y(b) - plane.Y(o)
	return ax*by - ay*bx
}

// twiceArea is the shoelace formula: positive when the corners run counter-clockwise.
func twiceArea(plane *algoviz.Plane, corners []int) float64 {
	total := 0.0
	for i := 0; i < len(corners); i++ {
		a := corners[i]
		b := corners[(i+1)%len(corners)]
		total += plane.X(a)*plane.Y(b) - plane.X(b)*plane.Y(a)
	}
	return total
}

// inTriangle tells whether p is inside the counter-clockwise triangle a, b, c, or on its boundary.
func inTriangle(plane *algoviz.Plane, a, b, c, p int) bool {
	return cross(plane, a, b, p) >= 0 && cross(plane, b, c, p) >= 0 && cross(plane, c, a, p) >= 0
}

// corners is where the points are, for drawing a line through them.
func corners(plane *algoviz.Plane, points []int) [][2]float64 {
	var positions [][2]float64
	for _, p := range points {
		positions = append(positions, [2]float64{plane.X(p), plane.Y(p)})
	}
	return positions
}

// isEar tells whether the corner polygon[k] can be cut off, along the diagonal between its two neighbours.
func isEar(plane *algoviz.Plane, t *algoviz.Tracer, polygon []int, k int) bool {
	m := len(polygon)
	a := polygon[(k+m-1)%m]
	b := polygon[k]
	c := polygon[(k+1)%m]
	plane.Path("candidate", corners(plane, []int{a, b, c}), true, "active")
	// The polygon must turn left at b, or the triangle lies outside it.
	if cross(plane, a, b, c) <= 0 {
		t.Set("test", name(b)+" is a reflex corner")
		return false
	}
	// No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
	for i := 0; i < m; i++ {
		v := polygon[i]
		if v == a || v == b || v == c {
			continue
		}
		if cross(plane, polygon[(i+m-1)%m], v, polygon[(i+1)%m]) > 0 {
			continue // convex
		}
		plane.Pair(b, v)
		if inTriangle(plane, a, b, c, v) {
			t.Set("test", name(v)+" is inside")
			return false
		}
	}
	t.Set("test", name(b)+" is an ear")
	return true
}

// earClipping returns n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order.
func earClipping(plane *algoviz.Plane, t *algoviz.Tracer, n int) [][3]int {
	var polygon []int
	for i := 0; i < n; i++ {
		polygon = append(polygon, i)
	}
	if twiceArea(plane, polygon) < 0 {
		slices.Reverse(polygon)
		t.Note("The corners run clockwise: walk them the other way, so that the inside is on the left")
	}
	var triangles [][3]int
	k := 0
	misses := 0 // corners tested since the last ear; a simple polygon always has an ear
	for len(polygon) > 3 && misses < len(polygon) {
		m := len(polygon)
		plane.Mark(polygon[k], "active")
		if isEar(plane, t, polygon, k) {
			a := polygon[(k+m-1)%m]
			b := polygon[k]
			c := polygon[(k+1)%m]
			triangles = append(triangles, [3]int{a, b, c})
			plane.Path("triangle "+name(a)+name(b)+name(c), corners(plane, []int{a, b, c}), true, "done")
			plane.Mark(b, "done")
			polygon = slices.Delete(polygon, k, k+1)
			plane.Path("polygon", corners(plane, polygon), true, nil)
			t.Set("triangles", len(triangles))
			k = k % len(polygon) // go on with the corner after the ear
			misses = 0
		} else {
			plane.Mark(polygon[k], "idle")
			k = (k + 1) % m
			misses++
		}
	}
	plane.Path("candidate", nil, false, nil)
	if len(polygon) == 3 {
		a := polygon[0]
		b := polygon[1]
		c := polygon[2]
		triangles = append(triangles, [3]int{a, b, c})
		plane.Path("triangle "+name(a)+name(b)+name(c), corners(plane, polygon), true, "done")
		t.Set("triangles", len(triangles))
	}
	return triangles
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Clipped")
	plane := t.Plane("plane", input.Get("plane"))
	var all []int
	for _, corner := range input.Get("polygon").Items() {
		all = append(all, plane.AddPoint(corner.At(0).Float(), corner.At(1).Float(), name(len(all)), "dot"))
	}
	n := len(all)
	plane.Path("polygon", corners(plane, all), true, nil)
	earClipping(plane, t, n)
	plane.Path("polygon", corners(plane, all), true, nil)
}
