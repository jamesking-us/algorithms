// Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//
// A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
// pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
// into does not depend on the order in which unstable cells topple: that is what "abelian" means.
package abeliansandpile

import (
	"strconv"
	"strings"

	"algoviz"
)

var shades = []string{"idle", "tree", "done", "frontier"} // 0, 1, 2 and 3 grains; four or more is unstable
var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}}

func shade(height int) string {
	if height < 4 {
		return shades[height]
	}
	return "path"
}

// place writes a cell's new height, coloured by how many grains it holds.
func place(pile *algoviz.Grid, r, c, height int) {
	pile.Set(r, c, height)
	pile.Mark(r, c, shade(height))
}

// addGrain drops one grain on (r, c) and topples until no cell holds four. Returns the topplings and the grains lost.
func addGrain(pile *algoviz.Grid, unstable *algoviz.Queue[int], r, c int) (int, int) {
	height := pile.Value(r, c) + 1
	place(pile, r, c, height)
	if height == 4 {
		unstable.Push(pile.Cell(r, c))
	}
	topplings := 0
	lost := 0
	for !unstable.Empty() {
		cell := unstable.Pop()
		r = pile.Row(cell)
		c = pile.Col(cell)
		height = pile.Value(r, c) - 4
		place(pile, r, c, height)
		topplings++
		for _, step := range steps {
			nr := r + step[0]
			nc := c + step[1]
			if nr < 0 || nr >= pile.Rows() || nc < 0 || nc >= pile.Cols() {
				lost++ // over the edge: this grain leaves the pile
				continue
			}
			grown := pile.Value(nr, nc) + 1
			place(pile, nr, nc, grown)
			if grown == 4 {
				unstable.Push(pile.Cell(nr, nc))
			}
		}
		if height >= 4 {
			unstable.Push(cell) // it still holds four or more: it topples again later
		}
	}
	return topplings, lost
}

func heights(pile *algoviz.Grid) [][]int {
	out := make([][]int, pile.Rows())
	for r := range out {
		out[r] = make([]int, pile.Cols())
		for c := range out[r] {
			out[r][c] = pile.Value(r, c)
		}
	}
	return out
}

// sandpile drops grains grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
//
// The first detailed grains are shown toppling by toppling. After that the pile is shown
// every showEvery grains: only the cells that changed are redrawn.
func sandpile(pile *algoviz.Grid, unstable *algoviz.Queue[int], chart *algoviz.Plot, t *algoviz.Tracer, grains int,
	prng *algoviz.Prng, detailed, showEvery int) int {
	for r := 0; r < pile.Rows(); r++ {
		for c := 0; c < pile.Cols(); c++ {
			if pile.Value(r, c) > 0 {
				pile.Mark(r, c, shade(pile.Value(r, c)))
			}
		}
	}
	var shown [][]int       // what the picture shows while recording is paused
	var avalanches [][2]int // (grain, topplings), charted when the pile is next shown
	lost := 0
	for grain := 1; grain <= grains; grain++ {
		if grain == detailed+1 {
			t.Note("Skipping ahead: from here on the pile is shown every " + strconv.Itoa(showEvery) + " grains.")
			shown = heights(pile)
			t.Pause()
		}
		r := pile.Rows() / 2
		c := pile.Cols() / 2
		if prng != nil {
			r = prng.NextInt(pile.Rows())
			c = prng.NextInt(pile.Cols())
		}
		topplings, gone := addGrain(pile, unstable, r, c)
		lost += gone
		if topplings > 0 {
			avalanches = append(avalanches, [2]int{grain, topplings})
		}
		if grain > detailed {
			if grain%showEvery != 0 && grain != grains {
				continue
			}
			t.Resume()
			for rr := 0; rr < pile.Rows(); rr++ {
				for cc := 0; cc < pile.Cols(); cc++ {
					if pile.Value(rr, cc) != shown[rr][cc] {
						place(pile, rr, cc, pile.Value(rr, cc))
					}
				}
			}
			shown = heights(pile)
		}
		for _, avalanche := range avalanches {
			chart.Add("topplings", float64(avalanche[0]), float64(avalanche[1]))
		}
		avalanches = avalanches[:0]
		t.Set("grains dropped", grain)
		t.Set("topplings", topplings)
		t.Set("grains lost", lost)
		if grain > detailed {
			t.Pause()
		}
	}
	t.Resume()
	return lost
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("tree", "1 grain")
	t.Legend("done", "2 grains")
	t.Legend("frontier", "3 grains")
	t.Legend("path", "Unstable: 4 or more")
	n := input.Get("size").Int()
	var prng *algoviz.Prng
	if input.Has("seed") {
		prng = algoviz.NewPrng(uint64(input.Get("seed").Int()))
	}
	randomStart := input.Has("start") && input.Get("start").Str() == "random"
	rows := make([]string, 0, n)
	for r := 0; r < n; r++ {
		row := make([]string, 0, n)
		for c := 0; c < n; c++ {
			v := 0
			if randomStart {
				v = prng.NextInt(4)
			}
			row = append(row, strconv.Itoa(v))
		}
		rows = append(rows, "["+strings.Join(row, ", ")+"]")
	}
	pile := t.Grid("pile", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rows, ", ")+"]}"))
	unstable := t.Queue("unstable", "pile")
	chart := t.Plot("avalanches", []string{"topplings"}, "grain", "topplings")
	var drops *algoviz.Prng
	if input.Get("drop").Str() == "random" {
		drops = prng
	}
	sandpile(pile, unstable, chart, t, input.Get("grains").Int(), drops,
		input.Get("detailed").Int(), input.Get("show_every").Int())
}
