// Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
//
// Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
// the residual r = b − A·x points straight downhill and is zero exactly at the solution.
package conjugategradient

import (
	"strconv"

	"algoviz"
)

type vec = [2]float64

// times is the matrix-vector product A·v.
func times(a [2][2]float64, v vec) vec {
	return vec{a[0][0]*v[0] + a[0][1]*v[1], a[1][0]*v[0] + a[1][1]*v[1]}
}

func dot(u, v vec) float64 {
	return u[0]*v[0] + u[1]*v[1]
}

// energy is f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down.
func energy(a [2][2]float64, b vec, x, y float64) float64 {
	v := vec{x, y}
	return 0.5*dot(v, times(a, v)) - dot(b, v)
}

// residual is r = b − A·x: how far A·x is from b, and the downhill direction.
func residual(a [2][2]float64, b, x vec) vec {
	ax := times(a, x)
	return vec{b[0] - ax[0], b[1] - ax[1]}
}

func show(vectors *algoviz.Grid, row int, v vec) {
	vectors.SetReal(row, 0, v[0])
	vectors.SetReal(row, 1, v[1])
}

// race runs both methods from the same start, one step each in turn, until the residual is below the tolerance.
func race(plane *algoviz.Plane, vectors *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, a [2][2]float64,
	b, start vec, tolerance float64, maxSteps int) {
	limit := tolerance * tolerance // compare squared lengths, so no square root is needed

	// Conjugate gradient: the first direction is the residual itself.
	x := start
	r := residual(a, b, x)
	p := r
	rr := dot(r, r)
	show(vectors, 0, x)
	show(vectors, 1, r)
	show(vectors, 2, p)
	cg := plane.AddPoint(x[0], x[1], "conjugate gradient", "dot")
	plane.Path("conjugate gradient trail", [][2]float64{{x[0], x[1]}}, false, "tree")
	chart.Add("conjugate gradient", 0, rr)

	// Steepest descent: always along the residual, as far as the bowl keeps going down.
	sdX := start
	sdR := residual(a, b, sdX)
	sdRr := dot(sdR, sdR)
	sd := plane.AddPoint(sdX[0], sdX[1], "steepest descent", "dot")
	plane.Path("steepest descent trail", [][2]float64{{sdX[0], sdX[1]}}, false, "active")
	chart.Add("steepest descent", 0, sdRr)

	cgRunning := rr >= limit
	sdRunning := sdRr >= limit
	for step := 1; step <= maxSteps; step++ {
		if !cgRunning && !sdRunning {
			break
		}
		t.Set("step", step)
		if cgRunning {
			ap := times(a, p)
			// Go along p to the lowest point of the bowl on that line.
			alpha := rr / dot(p, ap)
			t.Set("alpha", alpha)
			plane.Path("direction", [][2]float64{{x[0], x[1]}, {x[0] + alpha*p[0], x[1] + alpha*p[1]}}, false, "frontier")
			x = vec{x[0] + alpha*p[0], x[1] + alpha*p[1]}
			r = vec{r[0] - alpha*ap[0], r[1] - alpha*ap[1]}
			show(vectors, 0, x)
			show(vectors, 1, r)
			plane.Move(cg, x[0], x[1])
			plane.Extend("conjugate gradient trail", x[0], x[1])
			rrNext := dot(r, r)
			chart.Add("conjugate gradient", float64(step), rrNext)
			if rrNext < limit {
				cgRunning = false
				plane.Mark(cg, "done")
				plane.Path("direction", nil, false, nil)
				t.Set("conjugate gradient solved after", step)
			} else {
				// The next direction: the new residual plus a share of the old direction, chosen so that
				// the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
				beta := rrNext / rr
				t.Set("beta", beta)
				p = vec{r[0] + beta*p[0], r[1] + beta*p[1]}
				show(vectors, 2, p)
				rr = rrNext
			}
		}
		if sdRunning {
			ar := times(a, sdR)
			alpha := sdRr / dot(sdR, ar)
			sdX = vec{sdX[0] + alpha*sdR[0], sdX[1] + alpha*sdR[1]}
			sdR = vec{sdR[0] - alpha*ar[0], sdR[1] - alpha*ar[1]}
			sdRr = dot(sdR, sdR)
			plane.Move(sd, sdX[0], sdX[1])
			plane.Extend("steepest descent trail", sdX[0], sdX[1])
			chart.Add("steepest descent", float64(step), sdRr)
			if sdRr < limit {
				sdRunning = false
				plane.Mark(sd, "done")
				t.Set("steepest descent solved after", step)
			}
		}
	}

	if cgRunning || sdRunning {
		t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	m := input.Get("matrix")
	a := [2][2]float64{
		{m.At(0).At(0).Float(), m.At(0).At(1).Float()},
		{m.At(1).At(0).Float(), m.At(1).At(1).Float()},
	}
	b := vec{input.Get("rhs").At(0).Float(), input.Get("rhs").At(1).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return energy(a, b, x, y) }, false)
	// The exact answer, by Cramer's rule, so the reader can see where both walks are going.
	det := a[0][0]*a[1][1] - a[0][1]*a[1][0]
	answer := plane.AddPoint((b[0]*a[1][1]-a[0][1]*b[1])/det, (a[0][0]*b[1]-b[0]*a[1][0])/det, "solution", "diamond")
	plane.Mark(answer, "target")
	t.Legend("frontier", "Search direction")
	t.Legend("tree", "Conjugate gradient")
	t.Legend("active", "Steepest descent")
	t.Note("Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill")
	vectors := t.Table("conjugate gradient", []string{"x", "residual r", "direction p"}, []string{"1", "2"})
	chart := t.Plot("residual", []string{"conjugate gradient", "steepest descent"}, "step",
		"squared length of the residual")
	start := vec{input.Get("start").At(0).Float(), input.Get("start").At(1).Float()}
	race(plane, vectors, chart, t, a, b, start, input.Get("tolerance").Float(), input.Get("max_steps").Int())
}
