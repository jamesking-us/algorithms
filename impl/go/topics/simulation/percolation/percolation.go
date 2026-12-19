// Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//
// Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
// joined to every open site in the first row and a virtual bottom joined to every open site in the
// last, turn "does any top site connect to any bottom site?" into one question: are the virtual
// top and the virtual bottom in the same set?
package percolation

import (
	"strconv"

	"algoviz"
)

// unionFind holds disjoint sets over 0..count-1, with union by size and path compression.
type unionFind struct {
	parent []int
	size   []int
}

func newUnionFind(count int) *unionFind {
	u := &unionFind{parent: make([]int, count), size: make([]int, count)}
	for x := 0; x < count; x++ {
		u.parent[x] = x
		u.size[x] = 1
	}
	return u
}

func (u *unionFind) find(x int) int {
	root := x
	for u.parent[root] != root {
		root = u.parent[root]
	}
	for x != root { // path compression: point every node passed straight at the root
		above := u.parent[x]
		u.parent[x] = root
		x = above
	}
	return root
}

func (u *unionFind) union(a, b int) {
	rootA := u.find(a)
	rootB := u.find(b)
	if rootA == rootB {
		return
	}
	if u.size[rootA] > u.size[rootB] {
		rootA, rootB = rootB, rootA
	}
	u.parent[rootA] = rootB // the smaller tree goes under the larger
	u.size[rootB] += u.size[rootA]
}

// neighbours returns the sites above, right of, below and left of this one.
func neighbours(site, n int) []int {
	r := site / n
	c := site % n
	steps := [][2]int{{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}}
	var out []int
	for _, step := range steps {
		if 0 <= step[0] && step[0] < n && 0 <= step[1] && step[1] < n {
			out = append(out, step[0]*n+step[1])
		}
	}
	return out
}

// fill: water reaches site; let it run on into every open site joined to it that is not yet full.
func fill(grid *algoviz.Grid, n int, isOpen, full []bool, site int) {
	stack := []int{site}
	full[site] = true
	for len(stack) > 0 {
		here := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		grid.Mark(here/n+1, here%n, "visited")
		for _, other := range neighbours(here, n) {
			if isOpen[other] && !full[other] {
				full[other] = true
				stack = append(stack, other)
			}
		}
	}
}

// percolate opens sites in the given order until the system percolates. Returns how many were opened.
// Site s is row s / n and column s % n of the n-by-n system, drawn one row lower on the grid:
// the grid's first and last rows are the virtual top and bottom.
func percolate(grid *algoviz.Grid, t *algoviz.Tracer, n int, order []int) int {
	top := n * n
	bottom := n*n + 1
	sets := newUnionFind(n*n + 2)
	isOpen := make([]bool, n*n)
	full := make([]bool, n*n)
	for c := 0; c < n; c++ {
		grid.Mark(0, c, "visited")
		grid.Mark(n+1, c, "target")
	}
	opened := 0
	for _, site := range order {
		isOpen[site] = true
		opened++
		grid.Mark(site/n+1, site%n, "frontier")
		t.Set("open sites", opened)
		if site < n {
			sets.union(site, top)
		}
		if site >= n*(n-1) {
			sets.union(site, bottom)
		}
		for _, other := range neighbours(site, n) {
			if isOpen[other] {
				sets.union(site, other)
			}
		}
		if sets.find(site) == sets.find(top) {
			fill(grid, n, isOpen, full, site)
		}
		if sets.find(top) == sets.find(bottom) {
			for c := 0; c < n; c++ {
				grid.Mark(n+1, c, "visited")
			}
			t.Set("fraction open", float64(opened)/float64(n*n))
			t.Note("The virtual top and bottom are in one set: the system percolates with " + strconv.Itoa(opened) +
				" of " + strconv.Itoa(n*n) + " sites open.")
			return opened
		}
	}
	return opened
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	grid := t.Grid("sites", input.Get("grid"))
	n := grid.Cols()
	order := make([]int, 0, n*n)
	for s := 0; s < n*n; s++ {
		order = append(order, s)
	}
	algoviz.Shuffle(algoviz.NewPrng(uint64(input.Get("seed").Int())), order)
	percolate(grid, t, n, order)
}
