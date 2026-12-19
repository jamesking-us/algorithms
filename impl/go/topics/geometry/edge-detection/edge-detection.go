// Edge detection (Canny) and the Hough transform on a small grey image.
//
// Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
// at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
// neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
// pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
// weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
// written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
package edgedetection

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

var (
	gauss  = [3][3]int{{1, 2, 1}, {2, 4, 2}, {1, 2, 1}} // weights out of 16
	sobelX = [3][3]int{{-1, 0, 1}, {-2, 0, 2}, {-1, 0, 1}}
	sobelY = [3][3]int{{-1, -2, -1}, {0, 0, 0}, {1, 2, 1}}
)

const (
	tan225 = 0.41421356237309503 // below this slope the gradient counts as horizontal
	tan675 = 2.414213562373095   // above this it counts as vertical
	angles = 12                  // theta = 0, 15, ..., 165 degrees
	step   = 15
	sharp  = 3 // field samples along each side of a pixel, so that pixels show as blocks
)

var cosines, sines = tables()

func tables() ([angles]float64, [angles]float64) {
	var cs, ss [angles]float64
	for k := 0; k < angles; k++ {
		cs[k] = fmath.Cos(float64(k) * fmath.Pi / angles)
		ss[k] = fmath.Sin(float64(k) * fmath.Pi / angles)
	}
	return cs, ss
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

// tenths is a value that is never negative, rounded to one decimal place for display.
func tenths(value float64) float64 {
	return float64(int(value*10.0+0.5)) / 10.0
}

func newImage(h, w int) [][]float64 {
	out := make([][]float64, h)
	for r := range out {
		out[r] = make([]float64, w)
	}
	return out
}

// filtered is the image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied
// (blur) or 0.
func filtered(image [][]float64, kernel [3][3]int, scale float64) [][]float64 {
	h := len(image)
	w := len(image[0])
	out := newImage(h, w)
	for r := 0; r < h; r++ {
		for c := 0; c < w; c++ {
			if scale > 1.0 {
				out[r][c] = image[r][c]
			} else {
				out[r][c] = 0.0
			}
		}
	}
	for r := 1; r < h-1; r++ {
		for c := 1; c < w-1; c++ {
			total := 0.0
			for i := 0; i < 3; i++ {
				for j := 0; j < 3; j++ {
					total += float64(kernel[i][j]) * image[r-1+i][c-1+j]
				}
			}
			out[r][c] = total / scale
		}
	}
	return out
}

// across is the step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of
// four directions.
func across(gx, gy float64) (int, int) {
	ax := math.Abs(gx)
	ay := math.Abs(gy)
	if ay <= tan225*ax {
		return 0, 1 // the gradient runs left to right: the edge is vertical
	}
	if ay >= tan675*ax {
		return 1, 0 // the gradient runs up and down: the edge is horizontal
	}
	if gx*gy > 0.0 {
		return 1, 1
	}
	return 1, -1
}

// thin is non-maximum suppression: keep a pixel only where its gradient is at least as strong as both
// neighbours across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
func thin(magnitude, gx, gy [][]float64) [][]float64 {
	h := len(magnitude)
	w := len(magnitude[0])
	out := newImage(h, w)
	for r := 1; r < h-1; r++ {
		for c := 1; c < w-1; c++ {
			dr, dc := across(gx[r][c], gy[r][c])
			m := magnitude[r][c]
			if m > magnitude[r-dr][c-dc] && m >= magnitude[r+dr][c+dc] {
				out[r][c] = m
			}
		}
	}
	return out
}

// hysteresis finds strong and weak pixels and keeps the weak ones joined to a strong one. Returns the
// edge pixels.
func hysteresis(picture *algoviz.Plane, thinned [][]float64, low, high float64, t *algoviz.Tracer) [][2]int {
	h := len(thinned)
	w := len(thinned[0])
	point := make([][]int, h)
	var strong, weak []int
	for r := 0; r < h; r++ {
		point[r] = make([]int, w)
		for c := 0; c < w; c++ {
			point[r][c] = -1
			if thinned[r][c] >= low {
				point[r][c] = picture.Add(float64(c), float64(h-1-r))
				if thinned[r][c] >= high {
					strong = append(strong, point[r][c])
				} else {
					weak = append(weak, point[r][c])
				}
			}
		}
	}
	picture.MarkAll(strong, "done")
	picture.MarkAll(weak, "frontier")
	t.Set("strong", len(strong))
	t.Set("weak", len(weak))
	t.Note("Keep each weak pixel that a chain of weak pixels joins to a strong one")
	kept := make([][]bool, h)
	var queue [][2]int
	for r := 0; r < h; r++ {
		kept[r] = make([]bool, w)
		for c := 0; c < w; c++ {
			kept[r][c] = thinned[r][c] >= high
			if kept[r][c] {
				queue = append(queue, [2]int{r, c})
			}
		}
	}
	for len(queue) > 0 {
		cell := queue[0]
		queue = queue[1:]
		for dr := -1; dr <= 1; dr++ {
			for dc := -1; dc <= 1; dc++ {
				nr := cell[0] + dr
				nc := cell[1] + dc
				if 0 <= nr && nr < h && 0 <= nc && nc < w && point[nr][nc] >= 0 && !kept[nr][nc] {
					kept[nr][nc] = true
					picture.Mark(point[nr][nc], "done")
					queue = append(queue, [2]int{nr, nc})
				}
			}
		}
	}
	var lonely []int
	var edges [][2]int
	for r := 0; r < h; r++ {
		for c := 0; c < w; c++ {
			if point[r][c] < 0 {
				continue
			}
			if kept[r][c] {
				edges = append(edges, [2]int{r, c})
			} else {
				lonely = append(lonely, point[r][c])
			}
		}
	}
	if len(lonely) > 0 {
		picture.MarkAll(lonely, "rejected")
		picture.RemoveAll(lonely)
	}
	t.Set("edge pixels", len(strong)+len(weak)-len(lonely))
	return edges
}

// reach is the smallest whole number at least as large as the image's diagonal: no rho is larger.
func reach(h, w int) int {
	d := 0
	for d*d < (w-1)*(w-1)+(h-1)*(h-1) {
		d++
	}
	return d
}

// hough has every edge pixel vote once for each angle. Returns the accumulator, indexed [angle][rho + w - 1].
func hough(votes *algoviz.Plane, edges [][2]int, h, w int, t *algoviz.Tracer) [][]int {
	lowest := 1 - w // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
	bins := reach(h, w) - lowest + 1
	acc := make([][]int, angles)
	for k := range acc {
		acc[k] = make([]int, bins)
	}
	for n := range edges {
		r := edges[n][0]
		c := edges[n][1]
		x := float64(c)
		y := float64(h - 1 - r)
		for k := 0; k < angles; k++ {
			rho := x*cosines[k] + y*sines[k]
			acc[k][int(math.Floor(rho+0.5))-lowest]++
		}
		if n+1 == len(edges) || edges[n+1][0] != r { // show the votes after each row of the image
			votes.SetFieldScale(angles, bins, func(a, p float64) float64 {
				return float64(acc[int(a+0.5)/step][int(p-float64(lowest)+0.5)])
			}, false, 0, float64(h))
			t.Set("votes cast", (n+1)*angles)
		}
	}
	return acc
}

func abs(v int) int {
	if v < 0 {
		return -v
	}
	return v
}

// strongest gives up to count (angle, rho bin) cells with the most votes, at least least, none next to
// one already taken (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
func strongest(acc [][]int, count, least int) [][2]int {
	var taken [][2]int
	for n := 0; n < count; n++ {
		var pick [2]int
		found := false
		most := least - 1
		for k := 0; k < angles; k++ {
			for b := 0; b < len(acc[k]); b++ {
				near := false
				for _, cell := range taken {
					dk := (k - cell[0] + angles) % angles
					if (dk <= 1 || dk == angles-1) && abs(b-cell[1]) <= 1 {
						near = true
					}
				}
				if acc[k][b] > most && !near {
					pick = [2]int{k, b}
					found = true
					most = acc[k][b]
				}
			}
		}
		if !found {
			break
		}
		taken = append(taken, pick)
	}
	return taken
}

func show(picture *algoviz.Plane, a [][]float64, hi float64) {
	h := len(a)
	w := len(a[0])
	picture.SetFieldScale(sharp*w, sharp*h, func(x, y float64) float64 {
		return tenths(a[h-1-min(h-1, int(y+0.5))][min(w-1, int(x+0.5))])
	}, false, 0, hi)
}

func formatReal(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Edge")
	t.Legend("frontier", "Weak, not yet joined")
	t.Legend("rejected", "Weak, alone")
	t.Legend("target", "Line found")
	rows := input.Get("image").Items()
	h := len(rows)
	w := rows[0].Len()
	image := newImage(h, w)
	for r := 0; r < h; r++ {
		for c := 0; c < w; c++ {
			image[r][c] = rows[r].At(c).Float()
		}
	}
	if input.Has("noise") && input.Get("noise").Int() > 0 {
		prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
		spread := input.Get("noise").Int()
		for r := 0; r < h; r++ {
			for c := 0; c < w; c++ {
				shaken := image[r][c] + float64(prng.NextInt(2*spread+1)) - float64(spread)
				image[r][c] = float64(min(9, max(0, int(shaken))))
			}
		}
	}
	picture := t.Plane("picture", algoviz.MustParseJSON("{\"x_min\":-0.5,\"x_max\":"+formatReal(float64(w)-0.5)+
		",\"y_min\":-0.5,\"y_max\":"+formatReal(float64(h)-0.5)+"}"))
	votes := t.Plane("votes", algoviz.MustParseJSON("{\"x_min\":0,\"x_max\":"+strconv.Itoa((angles-1)*step)+
		",\"y_min\":"+strconv.Itoa(1-w)+",\"y_max\":"+strconv.Itoa(reach(h, w))+
		",\"x_label\":\"theta (degrees)\",\"y_label\":\"rho\"}"))

	show(picture, image, 9)
	t.Note("Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less")
	blurred := filtered(image, gauss, 16.0)
	show(picture, blurred, 9)
	gx := filtered(blurred, sobelX, 1.0)
	gy := filtered(blurred, sobelY, 1.0)
	magnitude := newImage(h, w)
	for r := 0; r < h; r++ {
		for c := 0; c < w; c++ {
			magnitude[r][c] = squareRoot(gx[r][c]*gx[r][c] + gy[r][c]*gy[r][c])
		}
	}
	t.Note("Sobel: the gradient's strength at each pixel")
	show(picture, magnitude, 36)
	t.Note("Keep only pixels at least as strong as both neighbours across the edge")
	thinned := thin(magnitude, gx, gy)
	show(picture, thinned, 36)
	low := input.Get("low").Int()
	high := input.Get("high").Int()
	t.Set("low", low)
	t.Set("high", high)
	edges := hysteresis(picture, thinned, float64(low), float64(high), t)
	show(picture, image, 9)

	t.Note("Hough: each edge pixel votes for every line through it, one per angle")
	acc := hough(votes, edges, h, w, t)
	for _, cell := range strongest(acc, input.Get("lines").Int(), input.Get("votes").Int()) {
		k := cell[0]
		b := cell[1]
		rho := b + 1 - w
		found := votes.AddPoint(float64(k*step), float64(rho), strconv.Itoa(acc[k][b])+" votes", "diamond")
		votes.Mark(found, "target")
		var ends [][2]float64
		fr := float64(rho)
		if math.Abs(sines[k]) >= math.Abs(cosines[k]) { // closer to horizontal: run across from left to right
			ends = [][2]float64{{-0.5, (fr + 0.5*cosines[k]) / sines[k]},
				{float64(w) - 0.5, (fr - (float64(w)-0.5)*cosines[k]) / sines[k]}}
		} else {
			ends = [][2]float64{{(fr + 0.5*sines[k]) / cosines[k], -0.5},
				{(fr - (float64(h)-0.5)*sines[k]) / cosines[k], float64(h) - 0.5}}
		}
		picture.Path("theta "+strconv.Itoa(k*step)+", rho "+strconv.Itoa(rho), ends, false, "target")
	}
}
