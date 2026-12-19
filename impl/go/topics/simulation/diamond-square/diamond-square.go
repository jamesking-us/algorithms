// The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//
// Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
// diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
// step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
// border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
// first and small bumps last.
package diamondsquare

import (
	"strconv"

	"algoviz"
)

var around = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}} // above, right, below, left

// offset is a random number between -amplitude and amplitude.
func offset(amplitude float64, prng *algoviz.Prng) float64 {
	return (2.0*prng.NextDouble() - 1.0) * amplitude
}

// diamondStep sets the middle of every step-by-step square: the average of its corners plus an offset.
func diamondStep(heights *algoviz.Grid, h [][]float64, step int, amplitude float64, prng *algoviz.Prng) {
	n := len(h)
	half := step / 2
	for r := half; r < n; r += step {
		for c := half; c < n; c += step {
			average := (h[r-half][c-half] + h[r-half][c+half] + h[r+half][c+half] +
				h[r+half][c-half]) / 4.0
			h[r][c] = average + offset(amplitude, prng)
			heights.SetReal(r, c, h[r][c])
			heights.Mark(r, c, "frontier")
		}
	}
}

// squareStep sets the middle of every edge: the average of the points half a step away that exist, plus an offset.
func squareStep(heights *algoviz.Grid, h [][]float64, step int, amplitude float64, prng *algoviz.Prng) {
	n := len(h)
	half := step / 2
	for r := 0; r < n; r += half {
		for c := (r + half) % step; c < n; c += step {
			total := 0.0
			count := 0
			for _, a := range around {
				nr := r + a[0]*half
				nc := c + a[1]*half
				if nr >= 0 && nr < n && nc >= 0 && nc < n {
					total += h[nr][nc]
					count++
				}
			}
			h[r][c] = total/float64(count) + offset(amplitude, prng)
			heights.SetReal(r, c, h[r][c])
		}
	}
}

// showLandscape draws the heights known so far, every step-th row and column, as a landscape. Row 0 of the grid
// is the far edge of the plane.
func showLandscape(plane *algoviz.Plane, h [][]float64, step int) {
	n := len(h)
	points := (n-1)/step + 1
	plane.SetField(points, points, func(x, y float64) float64 { return h[n-1-int(y)][int(x)] }, true)
}

// diamondSquare fills in every height, pass by pass.
func diamondSquare(heights *algoviz.Grid, plane *algoviz.Plane, t *algoviz.Tracer, h [][]float64, amplitude,
	roughness float64, prng *algoviz.Prng) {
	n := len(h)
	step := n - 1
	showLandscape(plane, h, step)
	for step > 1 {
		t.Set("step", step)
		t.Set("offsets up to", amplitude)
		diamondStep(heights, h, step, amplitude, prng)
		squareStep(heights, h, step, amplitude, prng)
		step /= 2
		amplitude *= roughness
		showLandscape(plane, h, step)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Corner")
	t.Legend("frontier", "Set by a diamond step")
	n := input.Get("size").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	var labels []string
	for k := 0; k < n; k++ {
		labels = append(labels, strconv.Itoa(k))
	}
	heights := t.Table("heights", labels, labels)
	plane := t.Plane("landscape", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(n-1)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(n-1)+"}"))
	h := make([][]float64, n)
	for r := range h {
		h[r] = make([]float64, n)
	}
	corners := [][2]int{{0, 0}, {0, n - 1}, {n - 1, n - 1}, {n - 1, 0}}
	for k := 0; k < 4; k++ {
		r := corners[k][0]
		c := corners[k][1]
		h[r][c] = input.Get("corners").At(k).Float()
		heights.SetReal(r, c, h[r][c])
		heights.Mark(r, c, "done")
	}
	roughness := input.Get("roughness").Float()
	t.Set("roughness", roughness)
	diamondSquare(heights, plane, t, h, input.Get("amplitude").Float(), roughness, prng)
}
