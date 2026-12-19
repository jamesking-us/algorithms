// Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.
package convolution

import (
	"strconv"

	"algoviz"
)

// covers reports whether the window whose top left corner is (top, left) covers cell (r, c).
func covers(top, left, size, r, c int) bool {
	return top <= r && r < top+size && left <= c && c < left+size
}

func onImage(image *algoviz.Grid, r, c int) bool {
	return 0 <= r && r < image.Rows() && 0 <= c && c < image.Cols()
}

// moveWindow shows where the window is now: clear the cells it has left and mark the cells it has
// reached.
func moveWindow(image *algoviz.Grid, size, oldTop, oldLeft, top, left int) {
	for r := oldTop; r < oldTop+size; r++ {
		for c := oldLeft; c < oldLeft+size; c++ {
			if onImage(image, r, c) && !covers(top, left, size, r, c) {
				image.Mark(r, c, "idle")
			}
		}
	}
	for r := top; r < top+size; r++ {
		for c := left; c < left+size; c++ {
			if onImage(image, r, c) && !covers(oldTop, oldLeft, size, r, c) {
				image.Mark(r, c, "active")
			}
		}
	}
}

// weightedSum is the sum of kernel weight times image value over the window at (top, left).
// Outside the image counts as zero.
func weightedSum(image, kernel *algoviz.Grid, t *algoviz.Tracer, top, left int) int {
	total := 0
	for u := 0; u < kernel.Rows(); u++ {
		for v := 0; v < kernel.Cols(); v++ {
			r := top + u
			c := left + v
			if onImage(image, r, c) {
				pixel := image.Get(r, c)
				weight := kernel.Get(u, v)
				total += pixel * weight
				t.Set("sum", total)
			}
		}
	}
	return total
}

// convolve fills output: cell (i, j) is the weighted sum for the window stride times (i, j) cells
// from the corner.
//
// padding is how far the first window hangs over the top and left edges. The first `shown`
// windows are recorded product by product; after that only each window's sum is.
func convolve(image, kernel, output *algoviz.Grid, t *algoviz.Tracer, stride, padding, shown int) {
	size := kernel.Rows()
	oldTop := -padding - size // before its first stop the window is off the image, above it
	oldLeft := -padding
	for i := 0; i < output.Rows(); i++ {
		for j := 0; j < output.Cols(); j++ {
			top := i*stride - padding
			left := j*stride - padding
			moveWindow(image, size, oldTop, oldLeft, top, left)
			oldTop = top
			oldLeft = left
			window := i*output.Cols() + j
			if window == shown {
				t.Note("The remaining windows work the same way: only their sums are shown")
			}
			if window >= shown {
				t.Pause()
			}
			total := weightedSum(image, kernel, t, top, left)
			if window >= shown {
				t.Resume()
				t.Set("sum", total)
			}
			output.Set(i, j, total)
		}
	}
	moveWindow(image, size, oldTop, oldLeft, image.Rows(), oldLeft)
}

func numbers(count int) []string {
	labels := []string{}
	for k := 0; k < count; k++ {
		labels = append(labels, strconv.Itoa(k))
	}
	return labels
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	image := t.Grid("image", input.Get("image"))
	kernel := t.Grid("kernel", input.Get("kernel"))
	stride := input.Get("stride").Int()
	padding := input.Get("padding").Int()
	rows := (image.Rows()+2*padding-kernel.Rows())/stride + 1
	cols := (image.Cols()+2*padding-kernel.Cols())/stride + 1
	output := t.Table("output", numbers(rows), numbers(cols))
	t.Set("stride", stride)
	t.Set("padding", padding)
	convolve(image, kernel, output, t, stride, padding, input.Get("shown").Int())
}
