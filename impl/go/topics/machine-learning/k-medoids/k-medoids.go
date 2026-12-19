// k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.
package kmedoids

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

// distance is the Manhattan distance: k-medoids works with any measure of dissimilarity, and this
// one needs no square root.
func distance(plane *algoviz.Plane, a, b int) float64 {
	return math.Abs(plane.X(a)-plane.X(b)) + math.Abs(plane.Y(a)-plane.Y(b))
}

// nearest returns the index of the medoid closest to the point; the earliest one if several are
// equally close.
func nearest(plane *algoviz.Plane, point int, medoids []int) int {
	best := 0
	for c := 1; c < len(medoids); c++ {
		if distance(plane, point, medoids[c]) < distance(plane, point, medoids[best]) {
			best = c
		}
	}
	return best
}

// totalCost is what PAM reduces: the sum of the distances from every point to its nearest medoid.
func totalCost(plane *algoviz.Plane, points, medoids []int) float64 {
	total := 0.0
	for _, p := range points {
		total += distance(plane, p, medoids[nearest(plane, p, medoids)])
	}
	return total
}

// kMedoids makes the best improving swap until none improves. Returns the medoids.
func kMedoids(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, points, medoids, markers []int,
	maxSwaps int) []int {
	groups := make([]int, len(points))
	for i := range groups {
		groups[i] = -1
	}
	for swap := 0; swap <= maxSwaps; swap++ {
		// Everyone joins the nearest medoid; show the total distance this costs.
		for i := range points {
			group := nearest(plane, points[i], medoids)
			if group != groups[i] {
				groups[i] = group
				plane.Group(points[i], group)
			}
		}
		cost := totalCost(plane, points, medoids)
		t.Set("cost", cost)
		chart.Add("cost", float64(swap), cost)
		if swap == maxSwaps {
			break
		}

		// Try every swap of a medoid for a point that is not one, and remember the cheapest.
		bestCost := cost
		bestC := -1
		bestPoint := -1
		for c := range medoids {
			for _, p := range points {
				if slices.Contains(medoids, p) {
					continue
				}
				plane.Pair(medoids[c], p)
				trial := slices.Clone(medoids)
				trial[c] = p
				trialCost := totalCost(plane, points, trial)
				t.Set("candidate cost", trialCost)
				if trialCost < bestCost {
					bestCost = trialCost
					bestC = c
					bestPoint = p
				}
			}
		}
		t.Set("candidate cost", nil)
		if bestC < 0 {
			t.Note("No swap lowers the total distance: finished")
			break
		}
		medoids[bestC] = bestPoint
		plane.Move(markers[bestC], plane.X(bestPoint), plane.Y(bestPoint))
	}
	return medoids
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	for _, at := range input.Get("points").Items() {
		points = append(points, plane.Add(at.At(0).Float(), at.At(1).Float()))
	}
	chart := t.Plot("cost", []string{"cost"}, "swap", "total distance")

	// Start from k different points chosen at random.
	order := make([]int, len(points))
	for i := range order {
		order[i] = i
	}
	algoviz.Shuffle(algoviz.NewPrng(uint64(input.Get("seed").Int())), order)
	var medoids, markers []int
	k := input.Get("k").Int()
	for c := 0; c < k; c++ {
		medoid := points[order[c]]
		medoids = append(medoids, medoid)
		marker := plane.AddPoint(plane.X(medoid), plane.Y(medoid), "medoid "+strconv.Itoa(c+1), "diamond")
		plane.Group(marker, c)
		markers = append(markers, marker)
	}
	kMedoids(plane, chart, t, points, medoids, markers, input.Get("max_swaps").Int())
}
