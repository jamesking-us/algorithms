// Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//
// Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
// neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise it
// walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the cluster catch
// walkers before they can reach the fjords between the branches, so the tips grow fastest.
package diffusionlimitedaggregation

import (
	"strings"

	"algoviz"
)

var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}}

// border returns the cells {r, c} on the edge of the grid, clockwise from the top left corner.
func border(rows, cols int) [][2]int {
	var cells [][2]int
	for c := 0; c < cols; c++ {
		cells = append(cells, [2]int{0, c})
	}
	for r := 1; r < rows; r++ {
		cells = append(cells, [2]int{r, cols - 1})
	}
	if rows > 1 {
		for c := cols - 2; c >= 0; c-- {
			cells = append(cells, [2]int{rows - 1, c})
		}
	}
	if cols > 1 {
		for r := rows - 2; r > 0; r-- {
			cells = append(cells, [2]int{r, 0})
		}
	}
	return cells
}

// touches tells whether a cell next to (r, c) belongs to the cluster.
func touches(stuck [][]bool, r, c int) bool {
	for _, step := range steps {
		rr := r + step[0]
		cc := c + step[1]
		if 0 <= rr && rr < len(stuck) && 0 <= cc && cc < len(stuck[0]) && stuck[rr][cc] {
			return true
		}
	}
	return false
}

// walk follows one walker from start. Returns r, c and the steps where it stuck, or false if it was lost.
func walk(grid *algoviz.Grid, stuck [][]bool, start [2]int, stickiness float64, prng *algoviz.Prng) (int, int, int, bool) {
	r := start[0]
	c := start[1]
	count := 0
	grid.Mark(r, c, "active")
	for {
		if touches(stuck, r, c) && (stickiness >= 1.0 || prng.NextDouble() < stickiness) {
			return r, c, count, true
		}
		step := steps[prng.NextInt(4)]
		count++
		rr := r + step[0]
		cc := c + step[1]
		if 0 <= rr && rr < grid.Rows() && 0 <= cc && cc < grid.Cols() && stuck[rr][cc] {
			continue // the cluster is solid: the walker stays where it is
		}
		grid.Mark(r, c, "idle")
		r = rr
		c = cc
		if 0 > r || r >= grid.Rows() || 0 > c || c >= grid.Cols() {
			return 0, 0, 0, false
		}
		grid.Mark(r, c, "active")
	}
}

// aggregate grows the cluster from the seeds, releasing walkers from random cells of release, until particles
// walkers have stuck or one sticks on a release cell. Only the first detailed walkers are followed step by
// step; after that only where each one sticks is shown.
func aggregate(grid *algoviz.Grid, t *algoviz.Tracer, seeds, release [][2]int, particles int,
	stickiness float64, detailed int, prng *algoviz.Prng) [][]bool {
	stuck := make([][]bool, grid.Rows())
	for r := range stuck {
		stuck[r] = make([]bool, grid.Cols())
	}
	for _, seed := range seeds {
		stuck[seed[0]][seed[1]] = true
		grid.Mark(seed[0], seed[1], "pivot")
	}
	released := 0
	count := 0
	for count < particles {
		if released == detailed {
			t.Note("From here on only where each walker sticks is shown; the walks themselves are skipped.")
		}
		if released >= detailed {
			t.Pause()
		}
		released++
		r, c, walked, ok := walk(grid, stuck, release[prng.NextInt(len(release))], stickiness, prng)
		if !ok { // lost off the edge
			t.Set("walkers released", released) // not shown while paused
			t.Resume()
			continue
		}
		t.Resume()
		t.Set("walkers released", released)
		stuck[r][c] = true
		count++
		grid.Set(r, c, count)
		grid.Mark(r, c, "done")
		t.Set("stuck", count)
		t.Set("steps", walked)
		reached := false
		for _, cell := range release {
			if cell[0] == r && cell[1] == c {
				reached = true
			}
		}
		if reached {
			t.Note("The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.")
			break
		}
	}
	return stuck
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Seed")
	t.Legend("done", "Stuck: part of the cluster")
	t.Legend("active", "Walker")
	rows := input.Get("rows").Int()
	cols := input.Get("cols").Int()
	row := "\"" + strings.Repeat(".", cols) + "\""
	cells := make([]string, rows)
	for r := range cells {
		cells[r] = row
	}
	grid := t.Grid("world", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(cells, ", ")+"]}"))
	var seeds, release [][2]int
	if input.Get("seed").Str() == "centre" { // walkers start anywhere on the edge
		seeds = append(seeds, [2]int{rows / 2, cols / 2})
		release = border(rows, cols)
	} else { // the bottom row, like frost growing on a window ledge; walkers start on the top row
		for c := 0; c < cols; c++ {
			seeds = append(seeds, [2]int{rows - 1, c})
			release = append(release, [2]int{0, c})
		}
	}
	aggregate(grid, t, seeds, release, input.Get("particles").Int(), input.Get("stickiness").Float(),
		input.Get("detailed").Int(), algoviz.NewPrng(uint64(input.Get("random").Int())))
}
