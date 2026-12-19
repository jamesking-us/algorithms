// Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//
// Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
// undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random in
// proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some remaining tile of
// the changed cell allows next to it, and every cell that loses a tile passes the change on. If a cell is left
// with no tile at all, that is a contradiction: start again.
package wavefunctioncollapse

import (
	"math/bits"
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

var tileStates = []string{"tree", "frontier", "done", "rejected", "pivot", "visited"}
var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}}

// count is the number of tiles in a set of options (one bit per tile).
func count(options int) int {
	return bits.OnesCount(uint(options))
}

// highest is the highest tile in a set of options: the only one, for a decided cell.
func highest(options int) int {
	return bits.Len(uint(options)) - 1
}

// choose picks one of the options, at random in proportion to its weight.
func choose(options int, weights []int, prng *algoviz.Prng) int {
	total := 0
	for tile := 0; tile < len(weights); tile++ {
		if options>>tile&1 != 0 {
			total += weights[tile]
		}
	}
	x := prng.NextInt(total)
	for tile := 0; tile < len(weights); tile++ {
		if options>>tile&1 != 0 {
			if x < weights[tile] {
				return tile
			}
			x -= weights[tile]
		}
	}
	panic("unreachable")
}

// lowest picks an undecided cell {r, c} with the fewest options, at random among the ties; false when every cell is decided.
func lowest(possible [][]int, prng *algoviz.Prng) ([2]int, bool) {
	best := 0
	var ties [][2]int
	for r := 0; r < len(possible); r++ {
		for c := 0; c < len(possible[r]); c++ {
			k := count(possible[r][c])
			if k > 1 && (len(ties) == 0 || k < best) {
				best = k
				ties = ties[:0]
				ties = append(ties, [2]int{r, c})
			} else if k > 1 && k == best {
				ties = append(ties, [2]int{r, c})
			}
		}
	}
	if len(ties) == 0 {
		return [2]int{}, false
	}
	return ties[prng.NextInt(len(ties))], true
}

// show writes the number of options; a decided cell takes its tile's colour, an empty one the contradiction's.
func show(world *algoviz.Grid, r, c, options int) {
	k := count(options)
	world.Set(r, c, k)
	switch k {
	case 1:
		world.Mark(r, c, tileStates[highest(options)])
	case 0:
		world.Mark(r, c, "path")
	}
}

// propagate spreads the change at (r, c) to its neighbours, and theirs. False on a contradiction.
func propagate(world *algoviz.Grid, possible [][]int, allowed []int, r, c int) bool {
	stack := [][2]int{{r, c}}
	for len(stack) > 0 {
		cell := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		r = cell[0]
		c = cell[1]
		support := 0 // every tile that some remaining tile of (r, c) allows next to it
		for tile := 0; tile < len(allowed); tile++ {
			if possible[r][c]>>tile&1 != 0 {
				support |= allowed[tile]
			}
		}
		for _, step := range steps {
			rr := r + step[0]
			cc := c + step[1]
			if 0 <= rr && rr < world.Rows() && 0 <= cc && cc < world.Cols() {
				narrowed := possible[rr][cc] & support
				if narrowed != possible[rr][cc] {
					possible[rr][cc] = narrowed
					show(world, rr, cc, narrowed)
					if narrowed == 0 {
						return false
					}
					stack = append(stack, [2]int{rr, cc})
				}
			}
		}
	}
	return true
}

// waveFunctionCollapse fills the grid; it starts over after a contradiction. Returns the tile of every cell.
func waveFunctionCollapse(world *algoviz.Grid, t *algoviz.Tracer, allowed, weights []int, prng *algoviz.Prng) [][]int {
	full := (1 << len(weights)) - 1
	possible := make([][]int, world.Rows())
	for r := range possible {
		possible[r] = make([]int, world.Cols())
		for c := range possible[r] {
			possible[r][c] = full
		}
	}
	attempt := 1
	t.Set("attempt", attempt)
	for {
		cell, ok := lowest(possible, prng)
		if !ok {
			result := make([][]int, world.Rows())
			for r := 0; r < world.Rows(); r++ {
				result[r] = make([]int, world.Cols())
				for c := 0; c < world.Cols(); c++ {
					result[r][c] = highest(possible[r][c])
				}
			}
			return result
		}
		row := cell[0]
		col := cell[1]
		world.Mark(row, col, "active")
		possible[row][col] = 1 << choose(possible[row][col], weights, prng)
		show(world, row, col, possible[row][col])
		if !propagate(world, possible, allowed, row, col) {
			t.Note("Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid and start again.")
			for r := 0; r < world.Rows(); r++ {
				for c := 0; c < world.Cols(); c++ {
					if possible[r][c] != full {
						world.Set(r, c, len(weights))
						world.Mark(r, c, "idle")
						possible[r][c] = full
					}
				}
			}
			attempt++
			t.Set("attempt", attempt)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	tiles := input.Get("tiles").Strs()
	n := len(tiles)
	allowed := make([]int, n) // allowed[a]: the tiles that may sit next to tile a, one bit each
	for _, pair := range input.Get("neighbours").Items() {
		a := slices.Index(tiles, pair.At(0).Str())
		b := slices.Index(tiles, pair.At(1).Str())
		allowed[a] |= 1 << b
		allowed[b] |= 1 << a
	}
	t.Legend("active", "Collapsing")
	for k := 0; k < n; k++ {
		name := tiles[k]
		t.Legend(tileStates[k], strings.ToUpper(name[:1])+name[1:])
	}
	t.Legend("path", "Contradiction: no tile fits")
	var rules, labels []string
	for a := 0; a < n; a++ {
		var row []string
		for b := 0; b < n; b++ {
			row = append(row, strconv.Itoa(allowed[a]>>b&1))
		}
		rules = append(rules, "["+strings.Join(row, ", ")+"]")
		labels = append(labels, "\""+tiles[a]+"\"") // tile names are plain words
	}
	names := "[" + strings.Join(labels, ", ") + "]"
	// 1: the two tiles may be neighbours
	t.Grid("rules", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rules, ", ")+"], \"row_labels\": "+names+
		", \"col_labels\": "+names+"}"))
	rows := input.Get("rows").Int()
	cols := input.Get("cols").Int()
	var cells []string
	for c := 0; c < cols; c++ {
		cells = append(cells, strconv.Itoa(n))
	}
	var values []string
	for r := 0; r < rows; r++ {
		values = append(values, "["+strings.Join(cells, ", ")+"]")
	}
	world := t.Grid("world", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"]}"))
	weights := input.Get("weights").Ints()[:n]
	waveFunctionCollapse(world, t, allowed, weights, algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
