// Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.
package girvannewman

import (
	"slices"

	"algoviz"
)

// edgeBetweenness gives, for every edge still present, the number of shortest paths between pairs
// of nodes that cross it.
//
// A pair joined by several shortest paths shares its one unit equally among them. This is Brandes' method:
// one breadth-first search per source, then a pass back from the farthest nodes.
func edgeBetweenness(n int, ends [][2]int, present []bool) []float64 {
	adjacent := make([][][2]int, n) // (neighbour, edge number)
	for k := range ends {
		if present[k] {
			adjacent[ends[k][0]] = append(adjacent[ends[k][0]], [2]int{ends[k][1], k})
			adjacent[ends[k][1]] = append(adjacent[ends[k][1]], [2]int{ends[k][0], k})
		}
	}
	score := make([]float64, len(ends))
	for s := 0; s < n; s++ {
		distance := make([]int, n)
		for i := range distance {
			distance[i] = -1
		}
		paths := make([]int, n)
		before := make([][][2]int, n)
		var order []int
		distance[s] = 0
		paths[s] = 1
		queue := []int{s}
		for head := 0; head < len(queue); head++ {
			v := queue[head]
			order = append(order, v)
			for _, next := range adjacent[v] {
				w := next[0]
				if distance[w] < 0 {
					distance[w] = distance[v] + 1
					queue = append(queue, w)
				}
				if distance[w] == distance[v]+1 {
					paths[w] += paths[v]
					before[w] = append(before[w], [2]int{v, next[1]})
				}
			}
		}
		dependency := make([]float64, n)
		for i := len(order) - 1; i >= 0; i-- {
			w := order[i]
			for _, previous := range before[w] {
				v := previous[0]
				share := float64(paths[v]) / float64(paths[w]) * (1.0 + dependency[w])
				score[previous[1]] += share
				dependency[v] += share
			}
		}
	}
	for k := range ends {
		score[k] /= 2 // every pair was counted from both ends
	}
	return score
}

// communities numbers the connected components 0, 1, 2, ... in order of their smallest node.
func communities(n int, ends [][2]int, present []bool) []int {
	adjacent := make([][]int, n)
	for k := range ends {
		if present[k] {
			adjacent[ends[k][0]] = append(adjacent[ends[k][0]], ends[k][1])
			adjacent[ends[k][1]] = append(adjacent[ends[k][1]], ends[k][0])
		}
	}
	group := make([]int, n)
	for i := range group {
		group[i] = -1
	}
	count := 0
	for s := 0; s < n; s++ {
		if group[s] != -1 {
			continue
		}
		group[s] = count
		queue := []int{s}
		for head := 0; head < len(queue); head++ {
			for _, w := range adjacent[queue[head]] {
				if group[w] == -1 {
					group[w] = count
					queue = append(queue, w)
				}
			}
		}
		count += 1
	}
	return group
}

// modularity is how much more the communities hold of the original edges than random wiring with
// the same degrees would.
//
// Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
// the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
func modularity(n int, ends [][2]int, group []int) float64 {
	m := len(ends)
	if m == 0 {
		return 0.0
	}
	inside := make([]int, n)
	degree := make([]int, n)
	for _, edge := range ends {
		degree[group[edge[0]]] += 1
		degree[group[edge[1]]] += 1
		if group[edge[0]] == group[edge[1]] {
			inside[group[edge[0]]] += 1
		}
	}
	numerator := 0
	for c := 0; c < n; c++ {
		numerator += 4*m*inside[c] - degree[c]*degree[c]
	}
	return float64(numerator) / float64(4*m*m)
}

// show writes each node's community number beside it, where it changed.
func show(g *algoviz.Graph, t *algoviz.Tracer, shown, group []int) {
	highest := -1
	for x := 0; x < g.Size(); x++ {
		if shown[x] != group[x] {
			shown[x] = group[x]
			g.SetValue(x, float64(group[x]))
		}
		highest = max(highest, group[x])
	}
	t.Set("communities", highest+1)
}

// girvanNewman removes every edge in turn and returns the split into communities with the highest
// modularity, and that modularity.
func girvanNewman(g *algoviz.Graph, chart *algoviz.Plot, t *algoviz.Tracer) ([]int, float64) {
	n := g.Size()
	edges := g.Edges()
	m := len(edges)
	ends := make([][2]int, m)
	for k := 0; k < m; k++ {
		ends[k] = [2]int{edges[k].U, edges[k].V}
	}
	present := make([]bool, m)
	for i := range present {
		present[i] = true
	}
	shown := make([]int, n)
	for i := range shown {
		shown[i] = -1
	}
	group := communities(n, ends, present)
	show(g, t, shown, group)
	q := modularity(n, ends, group)
	t.Set("modularity", q)
	chart.Add("modularity", 0, q)
	best := q
	bestGroup := group

	for step := 1; step <= m; step++ {
		score := edgeBetweenness(n, ends, present)
		cut := -1
		for k := 0; k < m; k++ {
			if present[k] {
				a := ends[k][0]
				b := ends[k][1]
				if score[k] != g.Weight(a, b) {
					g.SetWeight(a, b, score[k])
				}
				if cut == -1 || score[k] > score[cut]+1e-9 {
					cut = k // the first edge with the highest score
				}
			}
		}
		u := ends[cut][0]
		v := ends[cut][1]
		g.MarkEdge(u, v, "active")
		present[cut] = false
		g.MarkEdge(u, v, "rejected")

		split := communities(n, ends, present)
		if !slices.Equal(split, group) {
			group = split
			show(g, t, shown, group)
			q = modularity(n, ends, group)
			t.Set("modularity", q)
			if q > best+1e-9 {
				best = q
				bestGroup = group
			}
		}
		chart.Add("modularity", float64(step), q)
	}

	t.Note("The split with the highest modularity is the answer")
	show(g, t, shown, bestGroup)
	t.Set("modularity", best)
	for _, edge := range ends {
		if bestGroup[edge[0]] == bestGroup[edge[1]] {
			g.MarkEdge(edge[0], edge[1], "done")
		} else {
			g.MarkEdge(edge[0], edge[1], "rejected")
		}
	}
	return bestGroup, best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Most crossed")
	t.Legend("rejected", "Removed")
	t.Legend("done", "Inside a community")
	g := t.Graph("g", input.Get("graph"))
	chart := t.Plot("modularity", []string{"modularity"}, "edges removed", "modularity")
	girvanNewman(g, chart, t)
}
