// Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
// lightest cut found over many independent runs.
package kargermincut

import (
	"strconv"

	"algoviz"
)

// cutWeight is the total weight of the edges with one end on each side.
func cutWeight(edges []algoviz.Edge, side []bool) int {
	total := 0
	for _, e := range edges {
		if side[e.U] != side[e.V] {
			total += int(e.Weight)
		}
	}
	return total
}

// trueMinimum is the lightest cut, by trying every way to split the nodes in two (node 0 stays on
// the first side).
func trueMinimum(g *algoviz.Graph) int {
	n := g.Size()
	best := -1
	for mask := 1; mask < 1<<(n-1); mask++ {
		side := make([]bool, n)
		for u := 1; u < n; u++ {
			side[u] = (mask>>(u-1))&1 == 1
		}
		weight := cutWeight(g.Edges(), side)
		if best == -1 || weight < best {
			best = weight
		}
	}
	return best
}

// contract does one run: while more than two groups remain, pick an edge between two groups at
// random, with probability in proportion to its weight, and merge its groups. Returns the group of
// each node at the end.
func contract(g *algoviz.Graph, prng *algoviz.Prng, t *algoviz.Tracer) []int {
	edges := g.Edges()
	n := g.Size()
	group := make([]int, n) // every node starts as a group of its own
	for u := 0; u < n; u++ {
		group[u] = u
	}
	inside := make([]bool, len(edges)) // whether the edge now joins two nodes of one group
	groups := n
	for groups > 2 {
		total := 0
		for _, e := range edges {
			if group[e.U] != group[e.V] {
				total += int(e.Weight)
			}
		}
		if total == 0 {
			break // the graph is not connected: the groups left are already cut apart by nothing
		}
		pick := prng.NextInt(total) // a point along the crossing edges laid end to end
		chosen := -1
		for k, e := range edges {
			if group[e.U] != group[e.V] {
				if pick < int(e.Weight) {
					chosen = k
					break
				}
				pick -= int(e.Weight)
			}
		}
		u := edges[chosen].U
		v := edges[chosen].V
		keep := group[u]
		gone := group[v]
		g.MarkEdge(u, v, "tree")
		inside[chosen] = true
		for x := 0; x < n; x++ {
			if group[x] == gone {
				group[x] = keep
			}
		}
		groups--
		t.Set("groups", groups)
		for k, e := range edges {
			if !inside[k] && group[e.U] == group[e.V] {
				inside[k] = true
				g.MarkEdge(e.U, e.V, "rejected") // a loop on the merged group: it can never be cut
			}
		}
	}
	return group
}

// showCut colours the two groups and the edges between them.
func showCut(g *algoviz.Graph, group []int) {
	for u := 0; u < g.Size(); u++ {
		if group[u] == group[0] {
			g.MarkNode(u, "active")
		} else {
			g.MarkNode(u, "done")
		}
	}
	for _, e := range g.Edges() {
		if group[e.U] != group[e.V] {
			g.MarkEdge(e.U, e.V, "target")
		}
	}
}

func clearMarks(g *algoviz.Graph) {
	for u := 0; u < g.Size(); u++ {
		g.MarkNode(u, "idle")
	}
	for _, e := range g.Edges() {
		g.MarkEdge(e.U, e.V, "idle")
	}
}

// karger returns the lightest cut found in runs runs. The first shown runs are traced step by step.
func karger(g *algoviz.Graph, runs, shown int, prng *algoviz.Prng, t *algoviz.Tracer) int {
	n := g.Size()
	minimum := trueMinimum(g)
	chart := t.Plot("cuts", []string{"cut found", "best so far"}, "run", "cut weight",
		algoviz.Steps("best so far"))
	chart.Reference("minimum cut", float64(minimum))
	best := -1
	var bestGroup []int
	hits := 0
	for run := 1; run <= runs; run++ {
		quiet := run > shown
		if run == shown+1 {
			t.Note("Skipping ahead: the other " + strconv.Itoa(runs-shown) + " runs are shown only on the chart")
		}
		if quiet {
			t.Pause()
		}
		t.Set("run", run)
		if run > 1 {
			clearMarks(g)
		}
		group := contract(g, prng, t)
		side := make([]bool, n)
		for u := 0; u < n; u++ {
			side[u] = group[u] == group[0]
		}
		cut := cutWeight(g.Edges(), side)
		showCut(g, group)
		t.Resume()
		if !quiet {
			t.Note("Run " + strconv.Itoa(run) + ": two groups remain, and the edges between them weigh " + strconv.Itoa(cut))
		}
		if cut == minimum {
			hits++
		}
		if best == -1 || cut < best {
			best = cut
			bestGroup = group
		}
		chart.Add("cut found", float64(run), float64(cut))
		chart.Add("best so far", float64(run), float64(best))
	}
	if runs > shown {
		clearMarks(g)
		showCut(g, bestGroup)
	}
	t.Set("best cut", best)
	t.Set("runs that found the minimum", hits)
	pairs := n * (n - 1) / 2
	p := strconv.Itoa(pairs)
	t.Note(strconv.Itoa(hits) + " of " + strconv.Itoa(runs) + " runs found a cut of weight " + strconv.Itoa(minimum) + ", the minimum. For " + strconv.Itoa(n) +
		" nodes the theory promises at least 1 run in " + p + ": " + p +
		" runs all miss with probability below 1/e, and " + p + " times ln n runs below 1/n")
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "Contracted")
	t.Legend("rejected", "Inside a group")
	t.Legend("target", "Cut edge")
	t.Legend("active", "Side of the first node")
	t.Legend("done", "Other side")
	g := t.Graph("g", input.Get("graph"))
	karger(g, input.Get("runs").Int(), input.Get("shown").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
}
