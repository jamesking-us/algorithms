// Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
// force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
// H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).
package approximationalgorithms

import (
	"math"
	"math/bits"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// decimal writes the number to two decimal places without trailing zeros, the same way in every language.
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

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// -- Vertex cover ---------------------------------------------------------------------------------

// matchingCover walks the edges; whenever neither end of an edge is covered yet, it takes both
// ends. Returns the cover.
func matchingCover(g *algoviz.Graph, t *algoviz.Tracer) []int {
	covered := make([]bool, g.Size())
	var cover []int
	for _, e := range g.Edges() {
		u := e.U
		v := e.V
		g.Inspect(u, v)
		if !covered[u] && !covered[v] {
			covered[u] = true
			covered[v] = true
			cover = append(cover, u, v)
			g.MarkEdge(u, v, "path") // no other taken edge shares an end with this one
			g.MarkNode(u, "done")
			g.MarkNode(v, "done")
			t.Set("cover", len(cover))
		} else {
			g.MarkEdge(u, v, "visited") // already covered by an end taken earlier
		}
	}
	return cover
}

// smallestCover is the smallest set of nodes touching every edge, by trying every set in order of size.
func smallestCover(n int, edges []algoviz.Edge) []int {
	var best []int
	for u := 0; u < n; u++ {
		best = append(best, u)
	}
	for mask := 0; mask < 1<<n; mask++ {
		if bits.OnesCount(uint(mask)) >= len(best) {
			continue
		}
		touchesAll := true
		for _, e := range edges {
			if (mask>>e.U)&1 == 0 && (mask>>e.V)&1 == 0 {
				touchesAll = false
			}
		}
		if touchesAll {
			best = nil
			for u := 0; u < n; u++ {
				if (mask>>u)&1 == 1 {
					best = append(best, u)
				}
			}
		}
	}
	return best
}

func vertexCover(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Taken edge")
	t.Legend("done", "In the cover")
	t.Legend("visited", "Already covered")
	t.Legend("target", "In a smallest cover")
	g := t.Graph("g", input.Get("graph"))
	t.Note("Take any edge with neither end covered, and put both its ends in the cover")
	cover := matchingCover(g, t)
	taken := len(cover) / 2
	t.Note("The " + strconv.Itoa(taken) + " taken edges share no ends, so any cover needs a different node for each of them: at least " +
		strconv.Itoa(taken) + " nodes. This cover has " + strconv.Itoa(len(cover)) + ", so it is at most twice the smallest")
	best := smallestCover(g.Size(), g.Edges())
	var names []string
	for _, u := range best {
		g.MarkNode(u, "target")
		names = append(names, g.Label(u))
	}
	t.Set("smallest cover", len(best))
	t.Note("Trying every set of nodes finds a smallest cover: " + strings.Join(names, ", ") + ", " + strconv.Itoa(len(best)) +
		" nodes. The ratio is " + decimal(float64(len(cover))/float64(len(best))))
}

// -- Set cover ------------------------------------------------------------------------------------

// greedySetCover repeatedly takes the set that covers the most elements not yet covered. Returns the sets taken.
func greedySetCover(table *algoviz.Grid, members [][]int, elements int, t *algoviz.Tracer) []int {
	count := len(members)
	newCol := elements // the column that counts each set's uncovered elements
	covered := make([]bool, elements)
	taken := make([]bool, count)
	var chosen []int
	remaining := elements
	for remaining > 0 {
		best := -1
		bestGain := 0
		for s := 0; s < count; s++ {
			if taken[s] {
				continue
			}
			gain := 0
			for _, e := range members[s] {
				if !covered[e] {
					gain++
				}
			}
			table.Set(s, newCol, gain)
			if gain > bestGain {
				best = s
				bestGain = gain
			}
		}
		taken[best] = true
		chosen = append(chosen, best)
		table.Mark(best, newCol, "target")
		for _, e := range members[best] {
			table.Mark(best, e, "path")
			if !covered[e] {
				covered[e] = true
				remaining--
				for s := 0; s < count; s++ {
					if s != best && slices.Contains(members[s], e) {
						table.Mark(s, e, "rejected") // covered now: it no longer counts for this set
					}
				}
			}
		}
		t.Set("sets taken", len(chosen))
		t.Set("uncovered", remaining)
	}
	return chosen
}

// smallestSetCover is the fewest sets whose union is everything, by trying every choice of sets.
func smallestSetCover(members [][]int, elements int) []int {
	count := len(members)
	var best []int
	for s := 0; s < count; s++ {
		best = append(best, s)
	}
	for mask := 0; mask < 1<<count; mask++ {
		if bits.OnesCount(uint(mask)) >= len(best) {
			continue
		}
		covered := map[int]bool{}
		for s := 0; s < count; s++ {
			if (mask>>s)&1 == 1 {
				for _, e := range members[s] {
					covered[e] = true
				}
			}
		}
		if len(covered) == elements {
			best = nil
			for s := 0; s < count; s++ {
				if (mask>>s)&1 == 1 {
					best = append(best, s)
				}
			}
		}
	}
	return best
}

func setCover(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Taken")
	t.Legend("path", "Covered by a taken set")
	t.Legend("rejected", "Already covered")
	elements := input.Get("elements").Int()
	var labels []string
	var members [][]int
	for _, set := range input.Get("sets").Items() {
		labels = append(labels, set.Get("name").Str())
		var items []int
		for _, e := range set.Get("items").Items() {
			items = append(items, e.Int()-1)
		}
		members = append(members, items)
	}
	var columns []string
	for e := 0; e < elements; e++ {
		columns = append(columns, strconv.Itoa(e+1))
	}
	columns = append(columns, "new")
	table := t.Table("sets", labels, columns)
	for s := range members {
		for _, e := range members[s] {
			table.Set(s, e, 1)
		}
	}
	t.Note("Each round, count the uncovered elements in every set and take the set with the most")
	chosen := greedySetCover(table, members, elements, t)
	best := smallestSetCover(members, elements)
	largest := 0
	for _, m := range members {
		largest = max(largest, len(m))
	}
	bound := 0.0
	for k := 1; k <= largest; k++ {
		bound += 1.0 / float64(k)
	}
	t.Set("smallest cover", len(best))
	var chosenNames []string
	for _, s := range chosen {
		chosenNames = append(chosenNames, labels[s])
	}
	var bestNames []string
	for _, s := range best {
		bestNames = append(bestNames, labels[s])
	}
	t.Note("Greedy took " + strconv.Itoa(len(chosen)) + " sets: " + strings.Join(chosenNames, ", ") + ". Trying every choice finds " +
		strconv.Itoa(len(best)) + ": " + strings.Join(bestNames, ", ") + ". The guarantee is a factor of at most " +
		"1 + 1/2 + ... + 1/" + strconv.Itoa(largest) + " = " + decimal(bound))
}

// -- Christofides ---------------------------------------------------------------------------------

// distance is the city-block distance: a metric, so every detour is at least as long as the direct route.
func distance(points [][]int, a, b int) int {
	return abs(points[a][0]-points[b][0]) + abs(points[a][1]-points[b][1])
}

// spanningTree is Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join.
func spanningTree(points [][]int) [][2]int {
	n := len(points)
	joined := make([]bool, n)
	key := make([]int, n) // the shortest link from the tree to each point, or -1
	parent := make([]int, n)
	for v := 0; v < n; v++ {
		key[v] = -1
		parent[v] = -1
	}
	key[0] = 0
	var order [][2]int
	for step := 0; step < n; step++ {
		u := -1
		for v := 0; v < n; v++ {
			if !joined[v] && key[v] >= 0 && (u == -1 || key[v] < key[u]) {
				u = v
			}
		}
		joined[u] = true
		if parent[u] >= 0 {
			order = append(order, [2]int{parent[u], u})
		}
		for v := 0; v < n; v++ {
			d := distance(points, u, v)
			if !joined[v] && (key[v] < 0 || d < key[v]) {
				key[v] = d
				parent[v] = u
			}
		}
	}
	return order
}

// bestMatching is the pairing of the odd points with the least total distance, by trying every pairing.
func bestMatching(points [][]int, odd []int) [][2]int {
	if len(odd) == 0 {
		return nil
	}
	first := odd[0]
	var best [][2]int
	bestLength := -1
	for k := 1; k < len(odd); k++ {
		var others []int
		for i := 1; i < len(odd); i++ {
			if i != k {
				others = append(others, odd[i])
			}
		}
		rest := bestMatching(points, others)
		length := distance(points, first, odd[k])
		for _, pair := range rest {
			length += distance(points, pair[0], pair[1])
		}
		if bestLength == -1 || length < bestLength {
			bestLength = length
			best = [][2]int{{first, odd[k]}}
			best = append(best, rest...)
		}
	}
	return best
}

// eulerCircuit is Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once.
func eulerCircuit(n int, links [][2]int) []int {
	around := make([][]int, n) // the links at each point, by number
	for k := range links {
		around[links[k][0]] = append(around[links[k][0]], k)
		around[links[k][1]] = append(around[links[k][1]], k)
	}
	used := make([]bool, len(links))
	nextLink := make([]int, n)
	stack := []int{0}
	var circuit []int
	for len(stack) > 0 {
		u := stack[len(stack)-1]
		for nextLink[u] < len(around[u]) && used[around[u][nextLink[u]]] {
			nextLink[u]++
		}
		if nextLink[u] == len(around[u]) {
			circuit = append(circuit, u)
			stack = stack[:len(stack)-1]
		} else {
			k := around[u][nextLink[u]]
			used[k] = true
			link := links[k]
			if link[0] == u {
				stack = append(stack, link[1])
			} else {
				stack = append(stack, link[0])
			}
		}
	}
	slices.Reverse(circuit)
	return circuit
}

func tourLength(points [][]int, tour []int) int {
	length := 0
	for i := range tour {
		length += distance(points, tour[i], tour[(i+1)%len(tour)])
	}
	return length
}

// shortestTour is the length of the shortest tour, by trying every order of the points after the first.
func shortestTour(points [][]int) int {
	order := make([]int, len(points)-1)
	for i := range order {
		order[i] = i + 1
	}
	best := -1
	permute(points, order, 0, &best)
	return best
}

func permute(points [][]int, order []int, k int, best *int) {
	if k == len(order) {
		tour := []int{0}
		tour = append(tour, order...)
		length := tourLength(points, tour)
		if *best == -1 || length < *best {
			*best = length
		}
		return
	}
	for i := k; i < len(order); i++ {
		order[k], order[i] = order[i], order[k]
		permute(points, order, k+1, best)
		order[k], order[i] = order[i], order[k]
	}
}

func contains(pairs [][2]int, a, b int) bool {
	for _, p := range pairs {
		if (p[0] == a && p[1] == b) || (p[0] == b && p[1] == a) {
			return true
		}
	}
	return false
}

func christofides(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "Spanning tree")
	t.Legend("frontier", "Odd degree")
	t.Legend("path", "Matching")
	t.Legend("done", "Tour")
	listed := input.Get("points").Items()
	n := len(listed)
	points := make([][]int, n)
	for p := 0; p < n; p++ {
		points[p] = listed[p].Ints()
	}
	size := input.Get("size").Int()
	g := t.EmptyGraph("g", false)
	for p := 0; p < n; p++ {
		g.AddNodeAt(string(rune('A'+p)), 0.05+0.9*float64(points[p][0])/float64(size), 0.05+0.9*float64(points[p][1])/float64(size))
	}
	t.Note("Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree")
	tree := spanningTree(points)
	treeWeight := 0
	degree := make([]int, n)
	for _, edge := range tree {
		a := edge[0]
		b := edge[1]
		g.AddEdge(a, b, float64(distance(points, a, b)))
		g.MarkEdge(a, b, "tree")
		treeWeight += distance(points, a, b)
		degree[a]++
		degree[b]++
	}
	t.Set("tree", treeWeight)
	var odd []int
	for p := 0; p < n; p++ {
		if degree[p]%2 == 1 {
			odd = append(odd, p)
		}
	}
	for _, p := range odd {
		g.MarkNode(p, "frontier")
	}
	t.Note("Step 2: " + strconv.Itoa(len(odd)) + " points have odd degree. Pair them up as cheaply as possible (tried every pairing)")
	matching := bestMatching(points, odd)
	matchingWeight := 0
	var doubled [][2]int // tree edges that the matching uses a second time
	for _, pair := range matching {
		a := pair[0]
		b := pair[1]
		d := distance(points, a, b)
		matchingWeight += d
		if contains(tree, a, b) {
			g.LabelEdge(a, b, strconv.Itoa(d)+" x2") // the tree edge is used twice
			doubled = append(doubled, pair)
		} else {
			g.AddEdge(a, b, float64(d))
			g.MarkEdge(a, b, "path")
		}
	}
	t.Set("matching", matchingWeight)
	links := slices.Clone(tree)
	links = append(links, matching...)
	circuit := eulerCircuit(n, links)
	walk := t.SymbolList("Euler tour")
	t.Note("Step 3: now every point has even degree, so one closed walk uses every edge once")
	for _, p := range circuit {
		walk.Append(g.Label(p))
	}
	t.Note("Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer")
	tourList := t.SymbolList("tour")
	seen := make([]bool, n)
	var tour []int
	for _, p := range circuit[:len(circuit)-1] {
		if !seen[p] {
			seen[p] = true
			tour = append(tour, p)
			tourList.Append(g.Label(p))
			g.MarkNode(p, "done")
		}
	}
	inTour := make([][]bool, n)
	for i := range inTour {
		inTour[i] = make([]bool, n)
	}
	for i := 0; i < n; i++ {
		a := tour[i]
		b := tour[(i+1)%n]
		inTour[a][b] = true
		inTour[b][a] = true
	}
	for _, e := range g.Edges() {
		a := e.U
		b := e.V
		if inTour[a][b] {
			inTour[a][b] = false // drawn already
			inTour[b][a] = false
			g.MarkEdge(a, b, "done")
			if contains(doubled, a, b) {
				g.ClearEdgeLabel(a, b)
			}
		} else {
			g.RemoveEdge(a, b)
		}
	}
	for i := 0; i < n; i++ {
		a := tour[i]
		b := tour[(i+1)%n]
		if inTour[a][b] {
			inTour[a][b] = false
			inTour[b][a] = false
			g.AddEdge(a, b, float64(distance(points, a, b)))
			g.MarkEdge(a, b, "done")
		}
	}
	length := tourLength(points, tour)
	t.Set("tour", length)
	best := shortestTour(points)
	t.Set("shortest tour", best)
	t.Note("The tree weighs at most the shortest tour (" + strconv.Itoa(best) + "), the matching at most half of it, so the tour, " +
		strconv.Itoa(length) + ", is at most 1.5 times the shortest. Trying every order: ratio " +
		decimal(float64(length)/float64(best)))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	switch input.Get("problem").Str() {
	case "vertex cover":
		vertexCover(input, t)
	case "set cover":
		setCover(input, t)
	default:
		christofides(input, t)
	}
}
