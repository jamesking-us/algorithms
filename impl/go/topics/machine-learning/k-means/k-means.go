// k-means: split points into k groups by moving each group's centroid to the mean of its points.
package kmeans

import (
	"fmt"

	"algoviz"
)

// squaredDistance is the squared straight-line distance between two points of the plane.
func squaredDistance(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(a) - plane.X(b)
	dy := plane.Y(a) - plane.Y(b)
	return dx*dx + dy*dy
}

// chooseCentroids starts each centroid on a different data point, chosen at random.
func chooseCentroids(plane *algoviz.Plane, points []int, k int, prng *algoviz.Prng) []int {
	order := make([]int, len(points))
	for i := range order {
		order[i] = i
	}
	algoviz.Shuffle(prng, order)
	var centroids []int
	for c := 0; c < k; c++ {
		start := points[order[c]]
		centroid := plane.AddPoint(plane.X(start), plane.Y(start), fmt.Sprintf("centre %d", c+1), "diamond")
		plane.Group(centroid, c)
		centroids = append(centroids, centroid)
	}
	return centroids
}

// nearest returns the index of the centroid closest to the point; the earliest one if several
// are equally close.
func nearest(plane *algoviz.Plane, point int, centroids []int) int {
	best := 0
	bestDistance := 0.0
	for c := range centroids {
		plane.Pair(point, centroids[c])
		distance := squaredDistance(plane, point, centroids[c])
		if c == 0 || distance < bestDistance {
			best = c
			bestDistance = distance
		}
	}
	return best
}

// totalError is what k-means reduces: the sum of squared distances from every point to its own
// centroid.
func totalError(plane *algoviz.Plane, points, centroids, assignment []int) float64 {
	total := 0.0
	for i := range points {
		total += squaredDistance(plane, points[i], centroids[assignment[i]])
	}
	return total
}

// kMeans moves the centroids until no point changes group and returns the group of each point.
func kMeans(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, points, centroids []int, maxRounds int) []int {
	assignment := make([]int, len(points))
	for i := range assignment {
		assignment[i] = -1
	}
	for round := 1; round <= maxRounds; round++ {
		t.Set("round", round)
		// Assignment step: every point joins the group of its nearest centroid.
		changed := 0
		for i := range points {
			group := nearest(plane, points[i], centroids)
			if group != assignment[i] {
				assignment[i] = group
				plane.Group(points[i], group)
				changed++
			}
		}
		t.Set("changed", changed)
		chart.Add("error", float64(round), totalError(plane, points, centroids, assignment))
		if changed == 0 {
			t.Note("No point changed group, so no centroid will move: finished")
			break
		}

		// Update step: every centroid moves to the mean of its group.
		for c := range centroids {
			sumX, sumY := 0.0, 0.0
			count := 0
			for i := range points {
				if assignment[i] == c {
					sumX += plane.X(points[i])
					sumY += plane.Y(points[i])
					count++
				}
			}
			if count == 0 {
				continue // a centroid that lost all its points stays where it is
			}
			meanX := sumX / float64(count)
			meanY := sumY / float64(count)
			if meanX != plane.X(centroids[c]) || meanY != plane.Y(centroids[c]) {
				plane.Move(centroids[c], meanX, meanY)
			}
		}
	}
	return assignment
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	for _, point := range input.Get("points").Items() {
		points = append(points, plane.Add(point.At(0).Float(), point.At(1).Float()))
	}
	chart := t.Plot("error", []string{"error"}, "round", "squared distance")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	centroids := chooseCentroids(plane, points, input.Get("k").Int(), prng)
	kMeans(plane, chart, t, points, centroids, input.Get("max_rounds").Int())
}
