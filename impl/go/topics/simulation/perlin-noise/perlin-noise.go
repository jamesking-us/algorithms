// Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//
// Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
// noise at a point between lattice points blends what the gradients of the surrounding lattice
// points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
// both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
// octaves, copies at double the frequency and half the amplitude, gives finer detail.
package perlinnoise

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

var tau = 6.283185307179586

// fade is 6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends.
func fade(u float64) float64 {
	return u * u * u * (u*(u*6.0-15.0) + 10.0)
}

// noise1d is the noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points.
func noise1d(gradients []float64, x float64, smooth bool) float64 {
	i := min(int(x), len(gradients)-2)
	u := x - float64(i)
	left := gradients[i] * u            // what the gradient at i predicts for x
	right := gradients[i+1] * (u - 1.0) // what the gradient at i + 1 predicts
	weight := u
	if smooth {
		weight = fade(u)
	}
	return left + weight*(right-left)
}

// noise2d is the noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point.
func noise2d(gradients [][][2]float64, x, y float64) float64 {
	cells := len(gradients) - 1
	i := min(int(x), cells-1)
	j := min(int(y), cells-1)
	u := x - float64(i)
	v := y - float64(j)
	g := gradients[j][i]
	corner00 := g[0]*u + g[1]*v
	g = gradients[j][i+1]
	corner10 := g[0]*(u-1.0) + g[1]*v
	g = gradients[j+1][i]
	corner01 := g[0]*u + g[1]*(v-1.0)
	g = gradients[j+1][i+1]
	corner11 := g[0]*(u-1.0) + g[1]*(v-1.0)
	fu := fade(u)
	fv := fade(v)
	bottom := corner00 + fu*(corner10-corner00)
	top := corner01 + fu*(corner11-corner01)
	return bottom + fv*(top-bottom)
}

// perlin1d samples the sum of the octaves samples times per cell. Octave k has 2^k times as many cells and half the
// amplitude of octave k - 1. Returns the samples.
func perlin1d(plane *algoviz.Plane, chart *algoviz.Plot, octaves [][]float64, samples int, smooth bool) []float64 {
	gradients := octaves[0]
	cells := len(gradients) - 1
	for i := 0; i <= cells; i++ {
		fi := float64(i)
		plane.Path("gradient "+strconv.Itoa(i), [][2]float64{{fi - 0.25, -0.25 * gradients[i]},
			{fi + 0.25, 0.25 * gradients[i]}}, false, "visited")
	}
	var values []float64
	for s := 0; s <= cells*samples; s++ {
		x := float64(s) / float64(samples)
		if s%samples == 0 && s < cells*samples {
			i := s / samples // a new cell: show the two lines the noise blends across it
			fi := float64(i)
			plane.Path("left line", [][2]float64{{fi, 0.0}, {fi + 1.0, gradients[i]}}, false, "frontier")
			plane.Path("right line", [][2]float64{{fi, -gradients[i+1]}, {fi + 1.0, 0.0}}, false, "pivot")
		}
		total := 0.0
		amplitude := 1.0
		frequency := 1.0
		for k := 0; k < len(octaves); k++ {
			value := amplitude * noise1d(octaves[k], x*frequency, smooth)
			if chart != nil {
				chart.Add("octave "+strconv.Itoa(k+1), x, value)
			}
			total += value
			amplitude *= 0.5
			frequency *= 2.0
		}
		plane.Extend("noise", x, total)
		values = append(values, total)
	}
	plane.Path("left line", nil, false, nil)
	plane.Path("right line", nil, false, nil)
	return values
}

// perlin2d fills the table with the noise at the centres of samples by samples squares in every cell, then
// colours the whole plane.
func perlin2d(plane *algoviz.Plane, table *algoviz.Grid, gradients [][][2]float64, samples int) {
	cells := len(gradients) - 1
	for j := 0; j <= cells; j++ {
		for i := 0; i <= cells; i++ {
			g := gradients[j][i]
			fi, fj := float64(i), float64(j)
			plane.Add(fi, fj)
			plane.Path("gradient "+strconv.Itoa(i)+","+strconv.Itoa(j), [][2]float64{{fi, fj},
				{fi + 0.4*g[0], fj + 0.4*g[1]}}, false, "visited")
		}
	}
	n := cells * samples
	probe := plane.AddPoint(0.0, 0.0, "sample", "diamond")
	for r := 0; r < n; r++ {
		y := float64(2*(n-1-r)+1) / float64(2*samples) // the table's top row is the top of the plane
		for c := 0; c < n; c++ {
			x := float64(2*c+1) / float64(2*samples)
			plane.Move(probe, x, y)
			table.SetReal(r, c, noise2d(gradients, x, y))
		}
	}
	plane.Remove(probe)
	plane.SetField(4*cells+1, 4*cells+1, func(x, y float64) float64 { return noise2d(gradients, x, y) }, false)
}

// label writes k / samples out, 5 / 2 as "2.5" and 4 / 2 as "2". samples must divide 100.
func label(k, samples int) string {
	whole := k / samples
	hundredths := k % samples * 100 / samples
	if hundredths == 0 {
		return strconv.Itoa(whole)
	}
	text := strconv.Itoa(whole) + "." + strconv.Itoa(hundredths/10) + strconv.Itoa(hundredths%10)
	for strings.HasSuffix(text, "0") {
		text = text[:len(text)-1]
	}
	return text
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Gradient")
	t.Legend("frontier", "Line of the left gradient")
	t.Legend("pivot", "Line of the right gradient")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	cells := input.Get("cells").Int()
	samples := input.Get("samples").Int()
	if input.Get("dimensions").Int() == 1 {
		plane := t.Plane("noise", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(cells)+
			", \"y_min\": -1, \"y_max\": 1, \"x_label\": \"x\", \"y_label\": \"noise\"}"))
		count := input.Get("octaves").Int()
		var octaves [][]float64
		for k := 0; k < count; k++ {
			gradients := make([]float64, (cells<<k)+1)
			for i := range gradients {
				gradients[i] = 2.0*prng.NextDouble() - 1.0
			}
			octaves = append(octaves, gradients)
		}
		var chart *algoviz.Plot
		if count > 1 {
			var series []string
			for k := 1; k <= count; k++ {
				series = append(series, "octave "+strconv.Itoa(k))
			}
			chart = t.Plot("octaves", series, "x", "noise")
		}
		perlin1d(plane, chart, octaves, samples, input.Get("smooth").Bool())
	} else {
		plane := t.Plane("noise", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(cells)+
			", \"y_min\": 0, \"y_max\": "+strconv.Itoa(cells)+"}"))
		gradients := make([][][2]float64, cells+1)
		for j := 0; j <= cells; j++ {
			gradients[j] = make([][2]float64, cells+1)
			for i := 0; i <= cells; i++ {
				angle := tau * prng.NextDouble()
				gradients[j][i] = [2]float64{fmath.Cos(angle), fmath.Sin(angle)}
			}
		}
		n := cells * samples
		var rows, cols []string
		for r := 0; r < n; r++ {
			rows = append(rows, label(2*(n-1-r)+1, 2*samples))
		}
		for c := 0; c < n; c++ {
			cols = append(cols, label(2*c+1, 2*samples))
		}
		table := t.Table("samples", rows, cols)
		perlin2d(plane, table, gradients, samples)
	}
}
