// Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
// query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
// similarity to the most similar candidate already picked.
package maximalmarginalrelevance

import (
	"strings"

	"algoviz"
)

const names = "ABCDEFGHIJKLMNOP"

const (
	relevanceCol = 0
	repeatCol    = 1
	scoreCol     = 2
	pickCol      = 3
)

// similarity is 1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared).
func similarity(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(a) - plane.X(b)
	dy := plane.Y(a) - plane.Y(b)
	return 1.0 / (1.0 + dx*dx + dy*dy)
}

// rerank picks k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
//
// weight is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
// Of two candidates with equal scores the earlier is picked.
func rerank(plane *algoviz.Plane, table *algoviz.Grid, query int, points []int, weight float64, k int) []int {
	var relevance []float64
	for i := 0; i < len(points); i++ {
		plane.Pair(query, points[i])
		relevance = append(relevance, similarity(plane, query, points[i]))
		table.SetReal(i, relevanceCol, relevance[i])
	}

	var picked []int
	taken := make([]bool, len(points))
	for len(picked) < k && len(picked) < len(points) {
		best := -1
		bestScore := 0.0
		for i := 0; i < len(points); i++ {
			if taken[i] {
				continue
			}
			// How much candidate i repeats what is already picked: its similarity to the closest pick.
			repeat := 0.0
			closest := -1
			for _, p := range picked {
				s := similarity(plane, points[i], points[p])
				if closest < 0 || s > repeat {
					repeat = s
					closest = p
				}
			}
			if closest >= 0 {
				plane.Pair(points[i], points[closest])
				table.SetReal(i, repeatCol, repeat)
			}
			score := weight*relevance[i] - (1.0-weight)*repeat
			table.SetReal(i, scoreCol, score)
			if best < 0 || score > bestScore {
				best = i
				bestScore = score
			}
		}
		picked = append(picked, best)
		taken[best] = true
		plane.Mark(points[best], "path")
		table.Set(best, pickCol, len(picked))
		table.Mark(best, pickCol, "path")
	}
	return picked
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("candidates", input.Get("plane"))
	candidates := input.Get("candidates").Items()
	count := len(candidates)
	var rows []string
	for i := 0; i < count; i++ {
		rows = append(rows, names[i:i+1])
	}
	table := t.Table("scores", rows, []string{"relevance", "repeats a pick", "score", "pick"})
	t.Legend("path", "Picked")
	t.Legend("target", "Query")
	var points []int
	for i := 0; i < count; i++ {
		points = append(points, plane.AddPoint(candidates[i].At(0).Float(), candidates[i].At(1).Float(), rows[i], "dot"))
	}
	at := input.Get("query")
	query := plane.AddPoint(at.At(0).Float(), at.At(1).Float(), "q", "diamond")
	plane.Mark(query, "target")
	weight := input.Get("lambda").Float()
	k := input.Get("k").Int()
	t.Set("lambda", weight)
	t.Set("k", k)
	picked := rerank(plane, table, query, points, weight, k)
	var chosen []string
	for _, i := range picked {
		chosen = append(chosen, rows[i])
	}
	t.Set("picks", strings.Join(chosen, ", "))
}
