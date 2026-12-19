// The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//
// A skyline is a list of key points (x, height): from x on, until the next key point, the outline
// is at that height. It always ends at height 0.
package skylineproblem

import (
	"strconv"

	"algoviz"
)

// keyPoint: from x on, the outline stands at height h.
type keyPoint struct {
	x, h int
}

// city computes the outline of a row of rectangular buildings and draws each merge on the plane.
type city struct {
	plane     *algoviz.Plane
	t         *algoviz.Tracer
	buildings [][]int
}

// draw draws a skyline as a staircase: up or down at each key point, then flat to the next one.
func draw(plane *algoviz.Plane, name string, keyPoints []keyPoint, state string) {
	var steps [][2]float64
	height := 0
	for _, p := range keyPoints {
		steps = append(steps, [2]float64{float64(p.x), float64(height)})
		steps = append(steps, [2]float64{float64(p.x), float64(p.h)})
		height = p.h
	}
	plane.Path(name, steps, false, state)
}

// outline is the skyline of buildings lo..hi.
func (s *city) outline(lo, hi int) []keyPoint {
	s.t.Enter("skyline", "lo", lo, "hi", hi)
	var result []keyPoint
	if lo == hi {
		b := s.buildings[lo]
		result = []keyPoint{{b[0], b[2]}, {b[1], 0}} // one building: up at its left wall, down at its right
	} else {
		mid := (lo + hi) / 2
		first := s.outline(lo, mid)
		second := s.outline(mid+1, hi)
		result = s.merge(first, second)
	}
	s.t.Exit()
	return result
}

// merge sweeps both skylines from left to right. At each key point the outline is the taller of the two.
func (s *city) merge(first, second []keyPoint) []keyPoint {
	plane, t := s.plane, s.t
	draw(plane, "left skyline", first, "frontier")
	draw(plane, "right skyline", second, "pivot")
	plane.Path("merged", nil, false, nil)
	var merged []keyPoint
	firstHeight := 0 // the height of each skyline just right of the sweep line
	secondHeight := 0
	i := 0
	j := 0
	for i < len(first) || j < len(second) {
		// The next key point of either skyline; at a shared x, both move on together.
		var x int
		if j == len(second) || (i < len(first) && first[i].x < second[j].x) {
			x = first[i].x
			firstHeight = first[i].h
			i++
		} else if i == len(first) || second[j].x < first[i].x {
			x = second[j].x
			secondHeight = second[j].h
			j++
		} else {
			x = first[i].x
			firstHeight = first[i].h
			secondHeight = second[j].h
			i++
			j++
		}
		plane.Path("sweep", [][2]float64{{float64(x), plane.YMin()}, {float64(x), plane.YMax()}}, false, "active")
		height := max(firstHeight, secondHeight)
		t.Set("left height", firstHeight)
		t.Set("right height", secondHeight)
		if len(merged) == 0 || merged[len(merged)-1].h != height {
			// The outline changes height here: a new key point.
			before := 0
			if len(merged) > 0 {
				before = merged[len(merged)-1].h
			}
			merged = append(merged, keyPoint{x, height})
			plane.Extend("merged", float64(x), float64(before))
			plane.Extend("merged", float64(x), float64(height))
		}
	}
	plane.Path("sweep", nil, false, nil)
	return merged
}

// skyline returns the key points of the outline of the buildings, each given as {left, right, height}.
func skyline(plane *algoviz.Plane, t *algoviz.Tracer, buildings [][]int) []keyPoint {
	for k := range buildings {
		left := float64(buildings[k][0])
		right := float64(buildings[k][1])
		height := float64(buildings[k][2])
		outline := [][2]float64{{left, 0}, {right, 0}, {right, height}, {left, height}}
		plane.Path("building "+strconv.Itoa(k), outline, true, "rejected")
	}
	if len(buildings) == 0 {
		return nil
	}
	result := (&city{plane, t, buildings}).outline(0, len(buildings)-1)
	plane.Path("left skyline", nil, false, nil)
	plane.Path("right skyline", nil, false, nil)
	plane.Path("merged", nil, false, nil)
	draw(plane, "skyline", result, "path")
	t.Set("key points", len(result))
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("city", input.Get("plane"))
	var buildings [][]int
	for _, b := range input.Get("buildings").Items() {
		buildings = append(buildings, b.Ints())
	}
	skyline(plane, t, buildings)
}
