// Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//
// Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
// rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
// row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
// residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
// numbers instead of m * n, and the error is exactly what the residual still holds.
package svdcompression

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

const (
	maxSteps = 500   // power iteration steps allowed per layer
	settled  = 1e-12 // a step that moves the unit vector v by less than this (squared) ends the iteration
	empty    = 1e-20 // a residual holding less than this share of the image's energy is treated as zero
	sharp    = 3     // field samples along each side of a pixel, so that pixels show as blocks
)

// shown tells the ranks whose storage and error are spelled out.
func shown(k int) bool {
	return k == 1 || k == 2 || k == 4 || k == 8
}

// squareRoot is Newton's method from above: each step lands nearer the root, until it stops getting smaller.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	r := 1.0
	if x > 1.0 {
		r = x
	}
	for {
		next := 0.5 * (r + x/r)
		if next >= r {
			return r
		}
		r = next
	}
}

// decimal writes the number to one decimal place, the same way in every language.
func decimal(value float64) string {
	tenths := int(value*10.0 + 0.5)
	return strconv.Itoa(tenths/10) + "." + strconv.Itoa(tenths%10)
}

// energy is the sum of the squares of all entries (the squared Frobenius norm), in reading order.
func energy(a [][]float64) float64 {
	total := 0.0
	for _, row := range a {
		for _, x := range row {
			total += x * x
		}
	}
	return total
}

func sumOfSquares(x []float64) float64 {
	total := 0.0
	for _, value := range x {
		total += value * value
	}
	return total
}

// layer is the strongest layer of a matrix: sigma, u, v and the number of power iteration steps taken.
type layer struct {
	sigma float64
	u, v  []float64
	steps int
}

// topLayer runs power iteration on A^T A from the unit vector v.
func topLayer(a [][]float64, v []float64) layer {
	m := len(a)
	n := len(a[0])
	steps := 0
	for steps < maxSteps {
		steps++
		w := make([]float64, m) // w = A v
		for i := 0; i < m; i++ {
			for j := 0; j < n; j++ {
				w[i] += a[i][j] * v[j]
			}
		}
		z := make([]float64, n) // z = A^T w = A^T A v
		for j := 0; j < n; j++ {
			for i := 0; i < m; i++ {
				z[j] += a[i][j] * w[i]
			}
		}
		length := squareRoot(sumOfSquares(z))
		if length == 0.0 {
			break
		}
		moved := 0.0
		for j := 0; j < n; j++ {
			z[j] /= length
			moved += (z[j] - v[j]) * (z[j] - v[j])
		}
		v = z
		if moved <= settled {
			break
		}
	}
	u := make([]float64, m) // u = A v / sigma
	for i := 0; i < m; i++ {
		for j := 0; j < n; j++ {
			u[i] += a[i][j] * v[j]
		}
	}
	sigma := squareRoot(sumOfSquares(u))
	if sigma > 0.0 {
		for i := 0; i < m; i++ {
			u[i] /= sigma
		}
	}
	return layer{sigma, u, v, steps}
}

// hundredths is the value rounded to two decimal places, for display.
func hundredths(value float64) float64 {
	steps := int(math.Abs(value)*100.0 + 0.5)
	if steps == 0 {
		return 0.0
	}
	if value < 0.0 {
		return float64(-steps) / 100.0
	}
	return float64(steps) / 100.0
}

// show colours the plane with the matrix, row 0 along the top, each entry a square block.
func show(plane *algoviz.Plane, a [][]float64, lo, hi float64) {
	m := len(a)
	n := len(a[0])
	plane.SetFieldScale(sharp*n, sharp*m, func(x, y float64) float64 {
		return hundredths(a[m-1-min(m-1, int(y+0.5))][min(n-1, int(x+0.5))])
	}, false, lo, hi)
}

func brightest(image [][]float64) float64 {
	best := image[0][0]
	for _, row := range image {
		for _, x := range row {
			best = math.Max(best, x)
		}
	}
	return best
}

// svdCompression peels off up to ranks layers, showing each, and returns their singular values.
func svdCompression(image [][]float64, ranks int, prng *algoviz.Prng, sumView, residualView *algoviz.Plane,
	table *algoviz.Grid, t *algoviz.Tracer) []float64 {
	m := len(image)
	n := len(image[0])
	residual := make([][]float64, m)
	for i := 0; i < m; i++ {
		residual[i] = slices.Clone(image[i])
	}
	approx := make([][]float64, m)
	for i := range approx {
		approx[i] = make([]float64, n)
	}
	total := energy(image)
	bright := brightest(image)
	var sigmas []float64
	for k := 1; k <= ranks; k++ {
		start := make([]float64, n)
		for j := 0; j < n; j++ {
			start[j] = 2.0*prng.NextDouble() - 1.0
		}
		length := squareRoot(sumOfSquares(start))
		for j := 0; j < n; j++ {
			start[j] /= length
		}
		top := topLayer(residual, start)
		sigmas = append(sigmas, top.sigma)
		for i := 0; i < m; i++ {
			for j := 0; j < n; j++ {
				piece := top.sigma * top.u[i] * top.v[j]
				residual[i][j] -= piece
				approx[i][j] += piece
			}
		}
		show(sumView, approx, 0.0, bright)
		show(residualView, residual, -bright/4.0, bright/4.0)
		left := energy(residual)
		done := left <= empty*total // nothing left but rounding error
		errorPercent := 0.0
		if !done {
			errorPercent = 100.0 * squareRoot(left/total)
		}
		numbers := k * (m + n + 1)
		row := table.AddRow(strconv.Itoa(k))
		table.SetReal(row, 0, top.sigma)
		table.Set(row, 1, top.steps)
		table.SetReal(row, 2, errorPercent)
		table.Set(row, 3, numbers)
		t.Set("rank", k)
		if shown(k) {
			t.Note("Rank " + strconv.Itoa(k) + ": " + strconv.Itoa(numbers) + " numbers instead of " + strconv.Itoa(m*n) +
				", error " + decimal(errorPercent) + "%")
		}
		if done {
			t.Note("Nothing is left: the image has rank " + strconv.Itoa(k) + ", and " + strconv.Itoa(k) + " layers rebuild it exactly")
			break
		}
	}
	return sigmas
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	var image [][]float64
	if input.Has("image") {
		for _, row := range input.Get("image").Items() {
			image = append(image, row.Floats())
		}
	} else { // random grey levels
		levels := input.Get("levels").Int()
		width := input.Get("width").Int()
		height := input.Get("height").Int()
		image = make([][]float64, height)
		for r := 0; r < height; r++ {
			image[r] = make([]float64, width)
			for c := 0; c < width; c++ {
				image[r][c] = float64(prng.NextInt(levels))
			}
		}
	}
	m := len(image)
	n := len(image[0])
	spec := "{\"x_min\":-0.5,\"x_max\":" + strconv.FormatFloat(float64(n)-0.5, 'g', -1, 64) + ",\"y_min\":-0.5,\"y_max\":" +
		strconv.FormatFloat(float64(m)-0.5, 'g', -1, 64) + "}"
	original := t.Plane("image", algoviz.MustParseJSON(spec))
	sumView := t.Plane("sum of layers", algoviz.MustParseJSON(spec))
	residualView := t.Plane("residual", algoviz.MustParseJSON(spec))
	table := t.Table("layers", []string{}, []string{"sigma", "steps", "error %", "numbers"})
	bright := brightest(image)
	if bright == 0.0 {
		t.Note("The image is black all over: there is nothing to compress")
		return
	}
	show(original, image, 0.0, bright)
	t.Note("The image: " + strconv.Itoa(m) + " rows of " + strconv.Itoa(n) + " grey levels, " + strconv.Itoa(m*n) + " numbers")
	svdCompression(image, input.Get("ranks").Int(), prng, sumView, residualView, table, t)
}
