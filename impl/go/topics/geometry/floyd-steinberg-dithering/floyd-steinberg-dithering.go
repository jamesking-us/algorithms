// Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//
// Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
// shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
// repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
// error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
// rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
// 1/16 below right. What one pixel gets wrong, the next ones make up for.
package floydsteinbergdithering

import (
	"strconv"
	"strings"

	"algoviz"
)

var (
	bayer  = [4][4]int{{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}}
	shares = [4][3]int{{0, 1, 7}, {1, -1, 3}, {1, 0, 5}, {1, 1, 1}} // (down, right, sixteenths)
)

const (
	detailedRows = 2    // rows shown pixel by pixel; the rest are shown a row at a time
	gap          = -0.5 // the shade of the border between the four pictures
	sharp        = 3    // field samples along each side of a pixel, so that pixels show as blocks
)

func newImage(h, w int) [][]float64 {
	out := make([][]float64, h)
	for r := range out {
		out[r] = make([]float64, w)
	}
	return out
}

// threshold is white where the grey is at least one half, black elsewhere.
func threshold(grey [][]float64) [][]float64 {
	out := newImage(len(grey), len(grey[0]))
	for r := range grey {
		for c := range grey[0] {
			if grey[r][c] >= 0.5 {
				out[r][c] = 1.0
			}
		}
	}
	return out
}

// ordered is white where the grey is above the pixel's own threshold from the tiled Bayer matrix.
func ordered(grey [][]float64) [][]float64 {
	out := newImage(len(grey), len(grey[0]))
	for r := range grey {
		for c := range grey[0] {
			if grey[r][c] > (float64(bayer[r%4][c%4])+0.5)/16.0 {
				out[r][c] = 1.0
			}
		}
	}
	return out
}

// diffuse is Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image.
func diffuse(buffer *algoviz.Grid, t *algoviz.Tracer, h, w int, shown [][]float64, update func()) [][]float64 {
	work := newImage(h, w)
	for r := 0; r < h; r++ {
		for c := 0; c < w; c++ {
			work[r][c] = buffer.RealValue(r, c)
		}
	}
	out := newImage(h, w)
	for r := 0; r < h; r++ {
		detailed := r < detailedRows
		if r == detailedRows {
			t.Note("The other rows go the same way; each is shown when it is done")
		}
		if !detailed {
			t.Pause()
		}
		for c := 0; c < w; c++ {
			old := work[r][c]
			now := 0.0
			if old >= 0.5 {
				now = 1.0
			}
			errorTerm := old - now
			out[r][c] = now
			buffer.SetReal(r, c, now)
			if now == 1.0 {
				buffer.Mark(r, c, "visited")
			} else {
				buffer.Mark(r, c, "done")
			}
			for _, share := range shares {
				nr := r + share[0]
				nc := c + share[1]
				if nr < h && 0 <= nc && nc < w {
					work[nr][nc] += errorTerm * float64(share[2]) / 16.0
					buffer.SetReal(nr, nc, work[nr][nc])
				}
			}
		}
		if !detailed {
			t.Resume()
			for c := 0; c < w; c++ {
				buffer.SetReal(r, c, out[r][c])
				if out[r][c] == 1.0 {
					buffer.Mark(r, c, "visited")
				} else {
					buffer.Mark(r, c, "done")
				}
			}
		}
		copy(shown[r], out[r])
		update()
	}
	return out
}

// whiteShare is the share of white pixels, in percent, rounded down.
func whiteShare(picture [][]float64) int {
	white := 0
	for _, row := range picture {
		for _, v := range row {
			if v == 1.0 {
				white++
			}
		}
	}
	return white * 100 / (len(picture) * len(picture[0]))
}

// whiteShareOfGrey is the average grey, in percent of white, rounded down.
func whiteShareOfGrey(grey [][]float64) int {
	total := 0.0
	for _, row := range grey {
		for _, v := range row {
			total += v
		}
	}
	return int(total * 100.0 / float64(len(grey)*len(grey[0])))
}

func quotedNumbers(count int) string {
	var out []string
	for k := 0; k < count; k++ {
		out = append(out, "\""+strconv.Itoa(k)+"\"")
	}
	return "[" + strings.Join(out, ",") + "]"
}

func formatReal(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "White")
	t.Legend("done", "Black")
	levels := input.Get("levels").Int()
	rows := input.Get("image").Items()
	h := len(rows)
	w := rows[0].Len()
	grey := newImage(h, w)
	for r := 0; r < h; r++ {
		for c := 0; c < w; c++ {
			grey[r][c] = float64(rows[r].At(c).Int()) / float64(levels)
		}
	}
	// Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
	// between them and a row above each pair for its name.
	var quadrants [4][][]float64
	quadrants[0] = grey
	for q := 1; q < 4; q++ {
		quadrants[q] = newImage(h, w)
		for _, row := range quadrants[q] {
			for c := range row {
				row[c] = gap
			}
		}
	}
	mosaic := t.Plane("pictures", algoviz.MustParseJSON("{\"x_min\":-0.5,\"x_max\":"+formatReal(float64(2*w)+0.5)+
		",\"y_min\":-0.5,\"y_max\":"+formatReal(float64(2*h)+1.5)+"}"))

	update := func() {
		mosaic.SetFieldScale(sharp*(2*w+1), sharp*(2*h+2), func(x, y float64) float64 {
			c := min(2*w, int(x+0.5))
			row := min(2*h+1, int(y+0.5))
			if c == w || row == h || row == 2*h+1 {
				return gap
			}
			index := 2
			if row > h {
				index = 0
			}
			if c > w {
				index++
			}
			picture := quadrants[index]
			pr := h - 1 - row
			if row > h {
				pr = 2*h - row
			}
			pc := c
			if c > w {
				pc = c - w - 1
			}
			value := picture[pr][pc]
			if value > 0.0 {
				return float64(int(value*100.0+0.5)) / 100.0 // to two places, for display
			}
			return value
		}, false, gap, 1.0)
	}

	names := []string{"grey", "threshold", "Bayer 4x4", "error diffusion"}
	for k, name := range names {
		y := float64(h)
		if k < 2 {
			y = float64(2*h + 1)
		}
		mosaic.AddPoint(float64((w+1)*(k%2))+float64(w-1)/2.0, y, name, "diamond")
	}
	update()
	t.Set("grey", whiteShareOfGrey(grey))

	quadrants[1] = threshold(grey)
	update()
	t.Set("threshold", whiteShare(quadrants[1]))
	t.Note("Threshold at one half: every shade becomes black or white, and the steps between them are lost")

	quadrants[2] = ordered(grey)
	update()
	t.Set("Bayer", whiteShare(quadrants[2]))
	t.Note("Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix")

	t.Note("Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below")
	var lines []string
	for _, row := range grey {
		var cells []string
		for _, v := range row {
			cells = append(cells, formatReal(v))
		}
		lines = append(lines, "["+strings.Join(cells, ",")+"]")
	}
	buffer := t.Grid("buffer", algoviz.MustParseJSON("{\"values\":["+strings.Join(lines, ",")+"],\"row_labels\":"+
		quotedNumbers(h)+",\"col_labels\":"+quotedNumbers(w)+"}"))
	out := diffuse(buffer, t, h, w, quadrants[3], update)
	t.Set("diffusion", whiteShare(out))
}
