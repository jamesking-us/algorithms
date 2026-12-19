// Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//
// Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
// point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
// cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
// between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
// exact-everywhere fmath, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
package worleynoise

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// nearest holds the nearest and second-nearest features and their distances F1 and F2.
type nearest struct {
	first, second int
	f1, f2        float64
}

// distance is how far apart two points are that differ by (dx, dy).
func distance(metric string, dx, dy float64) float64 {
	if metric == "manhattan" {
		return math.Abs(dx) + math.Abs(dy)
	}
	squared := dx*dx + dy*dy
	if squared == 0.0 {
		return 0.0
	}
	return fmath.Exp(0.5 * fmath.Log(squared)) // the square root, the same in every language
}

// twoNearest finds the nearest and second-nearest features to (x, y) and their distances F1 and F2. Ties go to the
// feature listed first. With a single feature there is no second: it is -1 and F2 is F1.
func twoNearest(features [][2]float64, metric string, x, y float64) nearest {
	first := -1
	second := -1
	f1 := 0.0
	f2 := 0.0
	for k := 0; k < len(features); k++ {
		d := distance(metric, x-features[k][0], y-features[k][1])
		if first < 0 || d < f1 {
			second = first
			f2 = f1
			first = k
			f1 = d
		} else if second < 0 || d < f2 {
			second = k
			f2 = d
		}
	}
	if second < 0 {
		f2 = f1
	}
	return nearest{first, second, f1, f2}
}

// noise is F1 or F2 - F1 at (x, y).
func noise(features [][2]float64, metric, pattern string, x, y float64) float64 {
	near := twoNearest(features, metric, x, y)
	if pattern == "F1" {
		return near.f1
	}
	return near.f2 - near.f1
}

// worley fills the table with the noise at the centre of every unit square, moving a probe over the plane and
// joining it to the features it measures from, then colours the whole plane with the noise.
func worley(plane *algoviz.Plane, table *algoviz.Grid, features [][2]float64, metric, pattern string, size int) {
	probe := plane.AddPoint(0.5, 0.5, "sample", "diamond")
	for r := 0; r < size; r++ {
		y := float64(size-r) - 0.5 // the table's top row is the top of the plane
		for c := 0; c < size; c++ {
			x := float64(c) + 0.5
			plane.Move(probe, x, y)
			near := twoNearest(features, metric, x, y)
			plane.Pair(probe, near.first)
			if pattern == "F1" {
				table.SetReal(r, c, near.f1)
			} else {
				if near.second >= 0 {
					plane.Pair(probe, near.second)
				}
				table.SetReal(r, c, near.f2-near.f1)
			}
		}
	}
	plane.Remove(probe)
	plane.SetField(4*size+1, 4*size+1, func(x, y float64) float64 { return noise(features, metric, pattern, x, y) }, false)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	size := input.Get("size").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	plane := t.Plane("noise", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(size)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(size)+"}"))
	var features [][2]float64
	count := input.Get("features").Int()
	for k := 0; k < count; k++ {
		x := float64(size) * prng.NextDouble()
		y := float64(size) * prng.NextDouble()
		features = append(features, [2]float64{x, y})
		plane.AddPoint(x, y, "f"+strconv.Itoa(k), "dot")
	}
	var rowLabels, colLabels []string
	for k := 0; k < size; k++ {
		rowLabels = append(rowLabels, strconv.Itoa(size-1-k)+".5")
		colLabels = append(colLabels, strconv.Itoa(k)+".5")
	}
	table := t.Table("samples", rowLabels, colLabels)
	pattern := input.Get("pattern").Str()
	metric := input.Get("metric").Str()
	t.Set("pattern", pattern)
	t.Set("metric", metric)
	worley(plane, table, features, metric, pattern, size)
}
