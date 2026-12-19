// Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
// pixels that carries the least energy.
//
// The energy of a pixel is how much the image changes across it: the difference between its left and right
// neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
// row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
// to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
// bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
package seamcarving

import (
	"slices"
	"strconv"

	"algoviz"
)

const gone = 0  // the grey level shown where removed columns used to be
const sharp = 3 // field samples along each side of a pixel, so that pixels show as blocks

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

func formatFloat(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

// energy is how much the image changes across pixel (r, c); at an edge the pixel stands in for its
// missing neighbour.
func energy(image [][]int, r, c int) int {
	h := len(image)
	w := len(image[0])
	left := image[r][max(c-1, 0)]
	right := image[r][min(c+1, w-1)]
	up := image[max(r-1, 0)][c]
	down := image[min(r+1, h-1)][c]
	return abs(right-left) + abs(down-up)
}

// above is the column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c,
// then to the left.
func above(cost *algoviz.Grid, r, c, w int) int {
	best := c
	if c > 0 && cost.Value(r-1, c-1) < cost.Value(r-1, best) {
		best = c - 1
	}
	if c+1 < w && cost.Value(r-1, c+1) < cost.Value(r-1, best) {
		best = c + 1
	}
	return best
}

// findSeam fills the cost table for the current width and returns the cheapest seam's column in every row.
func findSeam(energies [][]int, cost *algoviz.Grid) []int {
	h := len(energies)
	w := len(energies[0])
	for c := 0; c < w; c++ {
		cost.Set(0, c, energies[0][c])
	}
	for r := 1; r < h; r++ {
		for c := 0; c < w; c++ {
			cost.Set(r, c, energies[r][c]+cost.Value(r-1, above(cost, r, c, w)))
		}
	}
	end := 0
	for c := 1; c < w; c++ {
		if cost.Value(h-1, c) < cost.Value(h-1, end) {
			end = c
		}
	}
	seam := make([]int, h)
	seam[h-1] = end
	for r := h - 1; r > 0; r-- {
		seam[r-1] = above(cost, r, seam[r], w)
	}
	return seam
}

// show colours the plane with the image, row 0 along the top, each pixel a square block; removed
// columns show as gone.
func show(plane *algoviz.Plane, image [][]int, width, hi int) {
	h := len(image)
	w := len(image[0])
	plane.SetFieldScale(sharp*width, sharp*h, func(x, y float64) float64 {
		r := h - 1 - min(h-1, int(y+0.5))
		c := min(width-1, int(x+0.5))
		if c < w {
			return float64(image[r][c])
		}
		return gone
	}, false, 0, float64(hi))
}

func energies(image [][]int) [][]int {
	var out [][]int
	for r := 0; r < len(image); r++ {
		var row []int
		for c := 0; c < len(image[0]); c++ {
			row = append(row, energy(image, r, c))
		}
		out = append(out, row)
	}
	return out
}

func points(xy ...float64) [][2]float64 {
	var out [][2]float64
	for k := 0; k < len(xy); k += 2 {
		out = append(out, [2]float64{xy[k], xy[k+1]})
	}
	return out
}

// seamCarving removes `seams` seams from the image, showing each. It returns, for every row, the
// original columns removed.
func seamCarving(image [][]int, seams int, picture, heat *algoviz.Plane, cost *algoviz.Grid, t *algoviz.Tracer) [][]int {
	h := len(image)
	width := len(image[0])
	var original [][]int // where each remaining pixel started
	removed := make([][]int, h)
	for r := 0; r < h; r++ {
		var row []int
		for c := 0; c < width; c++ {
			row = append(row, c)
		}
		original = append(original, row)
	}
	hottest := 0
	for k := 1; k <= seams; k++ {
		w := len(image[0])
		energies := energies(image)
		if k == 1 {
			hottest = energies[0][0]
			for _, row := range energies {
				for _, e := range row {
					hottest = max(hottest, e)
				}
			}
		}
		show(heat, energies, width, hottest)
		seam := findSeam(energies, cost)
		for r := 0; r < h; r++ {
			cost.Mark(r, seam[r], "path")
		}
		var line [][2]float64
		for r := 0; r < h; r++ {
			line = append(line, [2]float64{float64(seam[r]), float64(h - 1 - r)})
		}
		heat.Path("seam", line, false, "path")
		picture.Path("seam", line, false, "path")
		total := cost.Value(h-1, seam[h-1])
		t.Set("seam energy", total)
		t.Note("Seam " + strconv.Itoa(k) + " costs " + strconv.Itoa(total) + ": remove its pixel from every row")
		for r := 0; r < h; r++ {
			removed[r] = append(removed[r], original[r][seam[r]])
			image[r] = slices.Delete(image[r], seam[r], seam[r]+1)
			original[r] = slices.Delete(original[r], seam[r], seam[r]+1)
			cost.Mark(r, seam[r], "idle")
			cost.Clear(r, w-1)
		}
		picture.Path("seam", nil, false, nil)
		heat.Path("seam", nil, false, nil)
		show(picture, image, width, 9)
		picture.FilledPath("removed", points(float64(w)-1.5, -0.5, float64(width)-0.5, -0.5,
			float64(width)-0.5, float64(h)-0.5, float64(w)-1.5, float64(h)-0.5), "rejected")
	}
	return removed
}

// cheapestColumns gives the `count` columns whose energies add up to least, ties to the left, in
// left-to-right order.
func cheapestColumns(energies [][]int, count int) []int {
	w := len(energies[0])
	totals := make([]int, w)
	for c := 0; c < w; c++ {
		for _, row := range energies {
			totals[c] += row[c]
		}
	}
	var chosen []int
	for k := 0; k < count; k++ {
		pick := -1
		for c := 0; c < w; c++ {
			if !slices.Contains(chosen, c) && (pick < 0 || totals[c] < totals[pick]) {
				pick = c
			}
		}
		chosen = append(chosen, pick)
	}
	slices.Sort(chosen)
	return chosen
}

// lost is the energy, in the original image, of the pixels removed.
func lost(energies [][]int, removed [][]int) int {
	total := 0
	for r := 0; r < len(energies); r++ {
		for _, c := range removed[r] {
			total += energies[r][c]
		}
	}
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Seam")
	t.Legend("rejected", "Removed")
	var start [][]int
	for _, row := range input.Get("image").Items() {
		start = append(start, row.Ints())
	}
	h := len(start)
	width := len(start[0])
	seams := input.Get("seams").Int()
	spec := "{\"x_min\":-0.5,\"x_max\":" + formatFloat(float64(width)-0.5) + ",\"y_min\":-0.5,\"y_max\":" +
		formatFloat(float64(h)-0.5) + "}"
	picture := t.Plane("picture", algoviz.MustParseJSON(spec))
	heat := t.Plane("energy", algoviz.MustParseJSON(spec))
	var rows []string
	for r := 0; r < h; r++ {
		rows = append(rows, strconv.Itoa(r))
	}
	var cols []string
	for c := 0; c < width; c++ {
		cols = append(cols, strconv.Itoa(c))
	}
	cost := t.Table("cost", rows, cols)
	show(picture, start, width, 9)
	var image [][]int
	for _, row := range start {
		image = append(image, slices.Clone(row))
	}
	carved := seamCarving(image, seams, picture, heat, cost, t)

	// Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
	energies := energies(start)
	columns := cheapestColumns(energies, seams)
	var cropped, dropped [][]int
	for r := 0; r < h; r++ {
		var right []int
		for c := width - seams; c < width; c++ {
			right = append(right, c)
		}
		cropped = append(cropped, right)
		dropped = append(dropped, slices.Clone(columns))
	}
	t.Set("energy lost by cropping", lost(energies, cropped))
	t.Set("energy lost by dropping columns", lost(energies, dropped))
	t.Set("energy lost by seams", lost(energies, carved))
	narrow := width - seams
	var kept [][][]int
	for _, removed := range [][][]int{cropped, dropped, carved} {
		var pictureKept [][]int
		for r := 0; r < h; r++ {
			var row []int
			for c := 0; c < width; c++ {
				if !slices.Contains(removed[r], c) {
					row = append(row, start[r][c])
				}
			}
			pictureKept = append(pictureKept, row)
		}
		kept = append(kept, pictureKept)
	}
	across := 3*narrow + 2 // three pictures with a column between each
	side := t.Plane("crop, columns, seams", algoviz.MustParseJSON("{\"x_min\":-0.5,\"x_max\":"+
		formatFloat(float64(across)-0.5)+",\"y_min\":-2.5,\"y_max\":"+formatFloat(float64(h)-0.5)+"}"))
	side.SetFieldScale(sharp*across, sharp*(h+2), func(x, y float64) float64 {
		c := min(across-1, int(x+0.5))
		row := min(h+1, int(y+2.5)) // rows 0 and 1 are blank, for the names
		if row < 2 || c%(narrow+1) == narrow {
			return gone
		}
		return float64(kept[c/(narrow+1)][h+1-row][c%(narrow+1)])
	}, false, 0, 9)
	names := []string{"cropped", "columns", "seams"}
	for k := 0; k < len(names); k++ {
		side.AddPoint(float64(k*(narrow+1))+float64(narrow-1)/2.0, -1.0, names[k], "diamond")
	}
	t.Note("Left to right: cropped, " + strconv.Itoa(seams) + " cheapest columns dropped, " + strconv.Itoa(seams) +
		" seams carved")
}
