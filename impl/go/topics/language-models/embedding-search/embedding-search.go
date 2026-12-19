// Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
// vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.
package embeddingsearch

import (
	"math"
	"slices"
	"strings"

	"algoviz"
)

const names = "ABCDEFGHIJKLMNOP"

const (
	dotCol     = 0
	length2Col = 1
	cosineCol  = 2
	rankCol    = 3
)

// squareRoot is Newton's method with a fixed number of steps, so that every language gets the same digits.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	root := 1.0
	if x > 1.0 {
		root = x
	}
	for step := 0; step < 40; step++ {
		root = 0.5 * (root + x/root)
	}
	return root
}

// cosine is the cosine of the angle between two vectors, from their dot product and squared lengths.
func cosine(dot, length2, queryLength2 float64) float64 {
	if length2*queryLength2 <= 0.0 {
		return 0.0 // a vector of length zero points nowhere: call it unrelated
	}
	return dot / squareRoot(length2*queryLength2)
}

// moreSimilar tells whether vector a is at a smaller angle to the query than vector b.
//
// The query's length is the same on both sides, so this compares dot·|dot| / length², which is
// the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
func moreSimilar(dotA, length2A, dotB, length2B float64) bool {
	return dotA*math.Abs(dotA)*length2B > dotB*math.Abs(dotB)*length2A
}

// topK returns the k vectors most similar to the query, most similar first. Of two equally similar, the earlier
// comes first.
func topK(plane *algoviz.Plane, table *algoviz.Grid, query int, points []int, k int) []int {
	qx := plane.X(query)
	qy := plane.Y(query)
	queryLength2 := qx*qx + qy*qy
	var dots, lengths []float64
	var best []int
	for i := 0; i < len(points); i++ {
		plane.Pair(query, points[i])
		x := plane.X(points[i])
		y := plane.Y(points[i])
		dot := qx*x + qy*y
		length2 := x*x + y*y
		table.SetReal(i, dotCol, dot)
		table.SetReal(i, length2Col, length2)
		table.SetReal(i, cosineCol, cosine(dot, length2, queryLength2))
		dots = append(dots, dot)
		if length2 > 0.0 {
			lengths = append(lengths, length2)
		} else {
			lengths = append(lengths, 1.0)
		}
		// Find where this vector belongs among the best found so far.
		place := len(best)
		for place > 0 && moreSimilar(dot, lengths[i], dots[best[place-1]], lengths[best[place-1]]) {
			place--
		}
		if place < k {
			best = slices.Insert(best, place, i)
			plane.Mark(points[i], "frontier")
			if len(best) > k {
				plane.Mark(points[best[k]], "idle")
				best = slices.Delete(best, k, k+1)
			}
		}
	}
	return best
}

// arrow is the straight line from the origin to a position.
func arrow(x, y float64) [][2]float64 {
	return [][2]float64{{0.0, 0.0}, {x, y}}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("embeddings", input.Get("plane"))
	texts := input.Get("texts").Items()
	var rows []string
	for i := 0; i < len(texts); i++ {
		rows = append(rows, names[i:i+1]+": "+texts[i].Get("text").Str())
	}
	table := t.Table("similarity", rows, []string{"dot product", "length squared", "cosine", "rank"})
	t.Legend("frontier", "Among the k best so far")
	t.Legend("path", "In the top k")
	t.Legend("target", "Query")
	var points []int
	for i := 0; i < len(texts); i++ {
		x := texts[i].Get("vector").At(0).Float()
		y := texts[i].Get("vector").At(1).Float()
		points = append(points, plane.AddPoint(x, y, names[i:i+1], "dot"))
		plane.Path("vector "+names[i:i+1], arrow(x, y), false, nil)
	}
	asked := input.Get("query")
	qx := asked.Get("vector").At(0).Float()
	qy := asked.Get("vector").At(1).Float()
	query := plane.AddPoint(qx, qy, "q", "diamond")
	plane.Mark(query, "target")
	plane.Path("query vector", arrow(qx, qy), false, "target")
	t.Set("query", asked.Get("text").Str())
	k := input.Get("k").Int()
	t.Set("k", k)

	best := topK(plane, table, query, points, k)
	var found []string
	for rank := 0; rank < len(best); rank++ {
		i := best[rank]
		table.Set(i, rankCol, rank+1)
		table.Mark(i, rankCol, "path")
		plane.Mark(points[i], "path")
		plane.Path("vector "+names[i:i+1], arrow(plane.X(points[i]), plane.Y(points[i])), false, "path")
		found = append(found, names[i:i+1])
	}
	t.Set("top k", strings.Join(found, ", "))
}
