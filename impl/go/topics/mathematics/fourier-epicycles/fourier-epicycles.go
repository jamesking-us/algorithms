// Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//
// Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
// the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
// starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
// of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
// only the largest few gives the closest outline that so few circles can draw.
package fourierepicycles

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	tau  = 6.283185307179586
	rows = 8 // how many of the largest circles the table lists
)

const (
	turnsCol  = 0 // its columns
	radiusCol = 1
)

// squareRoot is the square root by Newton's iteration, written out so that all four languages get the same digits.
//
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
// sizes met here. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for i := 0; i < 60; i++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// twoPlaces writes a number that is not negative to two decimal places.
func twoPlaces(value float64) string {
	hundredths := int(value*100.0 + 0.5)
	return strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths/10%10) + strconv.Itoa(hundredths%10)
}

// epicycles is the transform of an outline, and the circles it stands for, largest first.
type epicycles struct {
	xs, ys []float64
	n      int
	re, im []float64
	order  []int
}

func newEpicycles(xs, ys []float64) *epicycles {
	e := &epicycles{xs: xs, ys: ys, n: len(xs), re: make([]float64, len(xs)), im: make([]float64, len(xs))}
	e.transform()
	// The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
	for k := 1; k < e.n; k++ {
		e.order = append(e.order, k)
	}
	slices.SortStableFunc(e.order, func(a, b int) int {
		if bySize := cmp.Compare(e.size2(b), e.size2(a)); bySize != 0 {
			return bySize
		}
		return cmp.Compare(a, b)
	})
	return e
}

// transform computes c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k.
func (e *epicycles) transform() {
	n := e.n
	for k := 0; k < n; k++ {
		sumRe := 0.0
		sumIm := 0.0
		for j := 0; j < n; j++ {
			angle := tau * float64(k*j%n) / float64(n)
			c := fmath.Cos(angle)
			s := fmath.Sin(angle)
			sumRe += e.xs[j]*c + e.ys[j]*s // (x + iy)(c - is)
			sumIm += e.ys[j]*c - e.xs[j]*s
		}
		e.re[k] = sumRe / float64(n)
		e.im[k] = sumIm / float64(n)
	}
}

// size2 is the squared radius of circle k.
func (e *epicycles) size2(k int) float64 {
	return e.re[k]*e.re[k] + e.im[k]*e.im[k]
}

// turns is how often circle k turns per trip round the outline: the upper half of the k turn backwards.
func (e *epicycles) turns(k int) int {
	if k <= e.n/2 {
		return k
	}
	return k - e.n
}

// chain is the joints of the chain of the largest circles circles, step of steps of the way round: the centre, then
// the end of each radius in turn. The last joint is the pen.
func (e *epicycles) chain(circles, step, steps int) [][2]float64 {
	x := e.re[0]
	y := e.im[0]
	var joints [][2]float64
	joints = append(joints, [2]float64{x, y})
	count := min(circles, len(e.order))
	for i := 0; i < count; i++ {
		k := e.order[i]
		turning := e.turns(k)
		size := turning
		if size < 0 {
			size = -size
		}
		angle := tau * float64(size*step%steps) / float64(steps)
		c := fmath.Cos(angle)
		s := fmath.Sin(angle)
		if turning < 0 {
			s = -s
		}
		x += e.re[k]*c - e.im[k]*s // (re + i im)(c + is)
		y += e.re[k]*s + e.im[k]*c
		joints = append(joints, [2]float64{x, y})
	}
	return joints
}

// rmsError is the root-mean-square distance from the outline's points to where the pen is at their moments.
func (e *epicycles) rmsError(circles int) float64 {
	total := 0.0
	for j := 0; j < e.n; j++ {
		joints := e.chain(circles, j, e.n)
		x := joints[len(joints)-1][0]
		y := joints[len(joints)-1][1]
		total += (x-e.xs[j])*(x-e.xs[j]) + (y-e.ys[j])*(y-e.ys[j])
	}
	return squareRoot(total / float64(e.n))
}

func least(values []float64) float64 {
	best := values[0]
	for _, v := range values {
		if v < best {
			best = v
		}
	}
	return best
}

func most(values []float64) float64 {
	best := values[0]
	for _, v := range values {
		if v > best {
			best = v
		}
	}
	return best
}

// outside is how far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside.
func (e *epicycles) outside(x, y float64) float64 {
	over := 0.0
	for _, gap := range []float64{least(e.xs) - x, x - most(e.xs), least(e.ys) - y, y - most(e.ys)} {
		if gap > over {
			over = gap
		}
	}
	return over
}

// draw turns the chain once, drawing it every few steps and the pen's path at every step. It returns how far the
// pen strays outside the outline's box.
func (e *epicycles) draw(circles, steps, armEvery int, plane *algoviz.Plane) float64 {
	plane.Path("pen", nil, false, "path")
	strayed := 0.0
	for step := 0; step <= steps; step++ {
		joints := e.chain(circles, step%steps, steps)
		if step%armEvery == 0 {
			plane.Path("chain", joints, false, "active")
		}
		x := joints[len(joints)-1][0]
		y := joints[len(joints)-1][1]
		plane.Extend("pen", x, y)
		over := e.outside(x, y)
		if over > strayed {
			strayed = over
		}
	}
	return strayed
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Chain of radii")
	t.Legend("path", "Path of the pen")
	t.Legend("done", "Circle in use")
	points := input.Get("points").Items()
	xs := make([]float64, len(points))
	ys := make([]float64, len(points))
	var outline [][2]float64
	for i := range xs {
		xs[i] = points[i].At(0).Float()
		ys[i] = points[i].At(1).Float()
		outline = append(outline, [2]float64{xs[i], ys[i]})
	}
	plane := t.Plane("drawing", input.Get("plane"))
	plane.Path("outline", outline, true, nil)
	circles := newEpicycles(xs, ys)
	shown := min(rows, len(xs)-1)
	names := []string{}
	for i := 0; i < shown; i++ {
		names = append(names, strconv.Itoa(i+1))
	}
	table := t.Table("circles", names, []string{"turns", "radius"})
	chart := t.Plot("error", []string{"rms error"}, "circles", "distance")
	t.Set("points", len(xs))
	for i := 0; i < shown; i++ {
		k := circles.order[i]
		table.Set(i, turnsCol, circles.turns(k))
		radius := squareRoot(circles.size2(k))
		table.SetReal(i, radiusCol, float64(int(radius*100.0+0.5))/100.0) // to two places
	}
	chart.Add("rms error", 0, circles.rmsError(0))
	steps := input.Get("steps").Int()
	armEvery := input.Get("arm_every").Int()
	used := 0
	for _, item := range input.Get("circles").Items() {
		count := item.Int()
		t.Set("circles", count)
		for i := used; i < min(count, shown); i++ {
			table.Mark(i, turnsCol, "done")
		}
		for i := min(count, shown); i < used; i++ {
			table.Mark(i, turnsCol, "idle")
		}
		used = min(count, shown)
		strayed := circles.draw(count, steps, armEvery, plane)
		chart.Add("rms error", float64(count), circles.rmsError(count))
		t.Set("furthest outside the outline's box", twoPlaces(strayed))
	}
}
