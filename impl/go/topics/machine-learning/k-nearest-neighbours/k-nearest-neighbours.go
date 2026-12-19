// k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.
package knearestneighbours

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

var pi = fmath.Pi

// squaredDistance is the squared straight-line distance between two points of the plane.
func squaredDistance(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(a) - plane.X(b)
	dy := plane.Y(a) - plane.Y(b)
	return dx*dx + dy*dy
}

// kNearest returns the indices of the k points nearest the query, nearest first. Of two equally
// near, the earlier comes first.
func kNearest(plane *algoviz.Plane, query int, points []int, k int) []int {
	var nearest []int
	var distances []float64
	for i := range points {
		plane.Pair(query, points[i])
		distance := squaredDistance(plane, query, points[i])
		// Find where this point belongs among the nearest found so far.
		place := len(nearest)
		for place > 0 && distance < distances[place-1] {
			place--
		}
		if place < k {
			nearest = slices.Insert(nearest, place, i)
			distances = slices.Insert(distances, place, distance)
			plane.Mark(points[i], "frontier")
			if len(nearest) > k {
				plane.Mark(points[nearest[k]], "idle")
				nearest = slices.Delete(nearest, k, k+1)
				distances = slices.Delete(distances, k, k+1)
			}
		}
	}
	return nearest
}

// circle returns positions around a circle, close enough together to draw it.
func circle(cx, cy, radius float64) [][2]float64 {
	const sides = 48
	var around [][2]float64
	for s := 0; s < sides; s++ {
		angle := 2.0 * pi * float64(s) / sides
		around = append(around, [2]float64{cx + radius*fmath.Cos(angle), cy + radius*fmath.Sin(angle)})
	}
	return around
}

// classify returns the class most common among the k nearest points. A tie goes to the tied class
// with the nearest point.
func classify(plane *algoviz.Plane, t *algoviz.Tracer, query int, points, labels []int, k int) int {
	neighbours := kNearest(plane, query, points, k)
	farthest := points[neighbours[len(neighbours)-1]]
	reach := math.Sqrt(squaredDistance(plane, query, farthest))
	plane.Path("reach", circle(plane.X(query), plane.Y(query), reach), true, nil)
	var marked []int
	for _, i := range neighbours {
		marked = append(marked, points[i])
	}
	plane.MarkAll(marked, "idle")

	votes := make([]int, slices.Max(labels)+1)
	for _, i := range neighbours {
		plane.Probe(points[i])
		votes[labels[i]]++
		t.Set("votes for group "+strconv.Itoa(labels[i]+1), votes[labels[i]])
	}

	winner := labels[neighbours[0]]
	for _, i := range neighbours { // nearest first, so on equal votes the nearer class is kept
		if votes[labels[i]] > votes[winner] {
			winner = labels[i]
		}
	}
	plane.Group(query, winner)
	return winner
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points, labels []int
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.Add(item.At(0).Float(), item.At(1).Float())
		plane.Group(point, label)
		points = append(points, point)
		labels = append(labels, label)
	}
	at := input.Get("query")
	query := plane.AddPoint(at.At(0).Float(), at.At(1).Float(), "query", "diamond")
	k := input.Get("k").Int()
	t.Set("k", k)
	classify(plane, t, query, points, labels, k)
}
