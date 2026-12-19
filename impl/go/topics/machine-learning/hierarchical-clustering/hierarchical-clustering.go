// Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.
package hierarchicalclustering

import (
	"math"
	"strconv"

	"algoviz"
)

const letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"

func squaredDistance(plane *algoviz.Plane, a, b int) float64 {
	dx := plane.X(a) - plane.X(b)
	dy := plane.Y(a) - plane.Y(b)
	return dx*dx + dy*dy
}

// decimal writes the number to two decimal places without trailing zeros, the same way in every
// language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// linked: single linkage keeps the nearer of two distances, complete linkage the farther.
func linked(linkage string, a, b float64) float64 {
	if linkage == "single" {
		return min(a, b)
	}
	return max(a, b)
}

// beats reports whether a distance is a better witness than the best so far: nearer for single
// linkage, farther for complete.
func beats(linkage string, distance, best float64) bool {
	if linkage == "single" {
		return distance < best
	}
	return distance > best
}

// witnesses returns the two points, one from each cluster, whose distance is the clusters' linkage
// distance.
func witnesses(plane *algoviz.Plane, linkage string, first, second []int) (int, int) {
	bestP, bestQ := first[0], second[0]
	bestDistance := squaredDistance(plane, first[0], second[0])
	for _, p := range first {
		for _, q := range second {
			distance := squaredDistance(plane, p, q)
			if beats(linkage, distance, bestDistance) {
				bestP, bestQ = p, q
				bestDistance = distance
			}
		}
	}
	return bestP, bestQ
}

// agglomerate merges clusters until `clusters` are left, and returns them.
//
// The table keeps the distance between every two clusters, in the row of the lower-numbered
// one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
// cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
func agglomerate(plane *algoviz.Plane, table *algoviz.Grid, tree *algoviz.Nodes, t *algoviz.Tracer,
	points []int, linkage string, clusters int) [][]int {
	n := len(points)
	var members [][]int
	var roots []*algoviz.Node
	for i := 0; i < n; i++ {
		members = append(members, []int{points[i]})
		roots = append(roots, tree.Create(1, letters[i:i+1]))
	}
	alive := make([]bool, n)
	for i := range alive {
		alive[i] = true
	}

	// Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
	for i := 0; i < n; i++ {
		for j := i + 1; j < n; j++ {
			plane.Pair(points[i], points[j])
			table.SetReal(i, j, squaredDistance(plane, points[i], points[j]))
		}
	}

	left := n
	merges := 0
	for left > clusters {
		// The closest two clusters still alive; the first such pair in reading order wins a tie.
		bestI := -1
		bestJ := -1
		for i := 0; i < n; i++ {
			for j := i + 1; j < n; j++ {
				if alive[i] && alive[j] && (bestI < 0 || table.RealValue(i, j) < table.RealValue(bestI, bestJ)) {
					bestI = i
					bestJ = j
				}
			}
		}
		distance := table.GetReal(bestI, bestJ)
		table.Mark(bestI, bestJ, "path")
		t.Set("merge distance", distance)
		p, q := witnesses(plane, linkage, members[bestI], members[bestJ])
		plane.Pair(p, q)
		merges++
		plane.Path("merge "+strconv.Itoa(merges),
			[][2]float64{{plane.X(p), plane.Y(p)}, {plane.X(q), plane.Y(q)}}, false, nil)

		node := tree.Create(len(members[bestI])+len(members[bestJ]), decimal(distance))
		node.SetChild("a", roots[bestI])
		node.SetChild("b", roots[bestJ])
		roots[bestI] = node
		roots[bestJ] = nil
		members[bestI] = append(members[bestI], members[bestJ]...)
		alive[bestJ] = false
		left--

		// The merged cluster's distance to each other cluster, then row and column j are no longer needed.
		for c := 0; c < n; c++ {
			if alive[c] && c != bestI {
				toI := table.GetReal(min(bestI, c), max(bestI, c))
				toJ := table.GetReal(min(bestJ, c), max(bestJ, c))
				table.SetReal(min(bestI, c), max(bestI, c), linked(linkage, toI, toJ))
			}
		}
		for c := 0; c < n; c++ {
			if alive[c] || c == bestI {
				table.Clear(min(bestJ, c), max(bestJ, c))
			}
		}
		table.Mark(bestI, bestJ, "idle")
	}

	var result [][]int
	for i := 0; i < n; i++ {
		if alive[i] {
			for _, p := range members[i] {
				plane.Group(p, len(result))
			}
			result = append(result, members[i])
		}
	}
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Closest pair")
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	var names []string
	for _, at := range input.Get("points").Items() {
		name := letters[len(points) : len(points)+1]
		points = append(points, plane.AddPoint(at.At(0).Float(), at.At(1).Float(), name, "dot"))
		names = append(names, name)
	}
	table := t.Table("distances", names, names)
	tree := t.Nodes("dendrogram", "tree")
	linkage := input.Get("linkage").Str()
	t.Set("linkage", linkage)
	agglomerate(plane, table, tree, t, points, linkage, input.Get("clusters").Int())
}
