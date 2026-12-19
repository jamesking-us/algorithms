// Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.
package meanshift

import (
	"algoviz"
	"algoviz/fmath"
)

const sides = 32

var pi = fmath.Pi

// circle is a polygon of `sides` corners standing in for the window's edge.
func circle(x, y, radius float64) [][2]float64 {
	var corners [][2]float64
	for k := 0; k < sides; k++ {
		angle := 2.0 * pi * float64(k) / sides
		corners = append(corners, [2]float64{x + radius*fmath.Cos(angle), y + radius*fmath.Sin(angle)})
	}
	return corners
}

// density is the density that a flat window climbs: every point within reach adds
// 1 - (distance / reach)².
func density(xs, ys []float64, reach, x, y float64) float64 {
	total := 0.0
	for i := range xs {
		dx := x - xs[i]
		dy := y - ys[i]
		closeness := 1.0 - (dx*dx+dy*dy)/(reach*reach)
		if closeness > 0.0 {
			total += closeness
		}
	}
	return total
}

// windowMean returns the mean of the points within reach of (x, y), and how many there are.
func windowMean(xs, ys []float64, reach, x, y float64) (float64, float64, int) {
	sumX := 0.0
	sumY := 0.0
	count := 0
	for i := range xs {
		dx := xs[i] - x
		dy := ys[i] - y
		if dx*dx+dy*dy <= reach*reach {
			sumX += xs[i]
			sumY += ys[i]
			count++
		}
	}
	if count == 0 {
		return x, y, 0
	}
	return sumX / float64(count), sumY / float64(count), count
}

// meanShift climbs from every point in turn. Returns the number of the peak each point climbs to.
func meanShift(plane *algoviz.Plane, t *algoviz.Tracer, points []int, reach float64, maxSteps int) []int {
	xs := make([]float64, len(points))
	ys := make([]float64, len(points))
	for i := range points {
		xs[i] = plane.X(points[i])
		ys[i] = plane.Y(points[i])
	}
	var peaks, assignment []int
	for i := range points {
		plane.Mark(points[i], "active")
		x := xs[i]
		y := ys[i]
		climber := plane.AddPoint(x, y, nil, "diamond")
		plane.Path("window", circle(x, y, reach), true, "active")
		plane.Path("climb", [][2]float64{{x, y}}, false, "path")
		for step := 1; step <= maxSteps; step++ {
			nextX, nextY, count := windowMean(xs, ys, reach, x, y)
			t.Set("in window", count)
			if nextX == x && nextY == y {
				break // the window is already centred on the mean of what it holds: a peak
			}
			x = nextX
			y = nextY
			plane.Move(climber, x, y)
			plane.Extend("climb", x, y)
			plane.Path("window", circle(x, y, reach), true, "active")
		}

		// Peaks closer together than half a window are the same peak, reached by different routes.
		found := -1
		for k := range peaks {
			dx := plane.X(peaks[k]) - x
			dy := plane.Y(peaks[k]) - y
			if found < 0 && dx*dx+dy*dy < reach*reach/4.0 {
				found = k
			}
		}
		if found < 0 {
			found = len(peaks)
			peaks = append(peaks, climber)
			plane.Group(climber, found)
			t.Set("peaks", len(peaks))
		} else {
			plane.Remove(climber)
		}
		plane.Mark(points[i], "idle")
		plane.Group(points[i], found)
		assignment = append(assignment, found)
	}
	plane.Path("window", nil, false, nil)
	plane.Path("climb", nil, false, nil)
	return assignment
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Window")
	t.Legend("path", "Climb")
	plane := t.Plane("data", input.Get("plane"))
	given := input.Get("points").Items()
	xs := make([]float64, len(given))
	ys := make([]float64, len(given))
	for i := range given {
		xs[i] = given[i].At(0).Float()
		ys[i] = given[i].At(1).Float()
	}
	reach := input.Get("bandwidth").Float()
	plane.SetField(31, 31, func(x, y float64) float64 { return density(xs, ys, reach, x, y) }, input.Get("relief").Bool())
	var points []int
	for i := range xs {
		points = append(points, plane.Add(xs[i], ys[i]))
	}
	t.Set("bandwidth", reach)
	meanShift(plane, t, points, reach, input.Get("max_steps").Int())
}
