// Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//
// At a constrained minimum the contour line of f through the point touches the constraint curve,
// so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
// g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
// three directions, and Newton's method solves them: a 3-by-3 linear system per step.
package lagrangemultipliers

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	ln10        = 2.302585092994046
	ringCorners = 48   // corners of the polygons drawn for circles and ellipses
	arrow       = 0.25 // gradients are drawn this many times their length
)

// objective: f = (x − a)² + stretch·(y − b)²: elliptical contour lines round (a, b).
type objective struct {
	a, b, stretch float64
}

// constraint: g = curve·(x² + y²) + u·x + v·y − w: a circle, or a line if curve is 0.
type constraint struct {
	curve, u, v, w float64
}

// squareRoot is the square root by Newton's iteration, written out so that all four languages get the
// same digits.
//
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
// for the sizes met here. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for k := 0; k < 60; k++ {
		root = (root + value/root) / 2.0
	}
	return root
}

func fValue(o objective, x, y float64) float64 {
	return (x-o.a)*(x-o.a) + o.stretch*(y-o.b)*(y-o.b)
}

func fGradient(o objective, x, y float64) (float64, float64) {
	return 2.0 * (x - o.a), 2.0 * o.stretch * (y - o.b)
}

func gValue(c constraint, x, y float64) float64 {
	return c.curve*(x*x+y*y) + c.u*x + c.v*y - c.w
}

func gGradient(c constraint, x, y float64) (float64, float64) {
	return 2.0*c.curve*x + c.u, 2.0*c.curve*y + c.v
}

// det3 is the determinant of a 3-by-3 matrix, expanded along the first row.
func det3(m [3][3]float64) float64 {
	return m[0][0]*(m[1][1]*m[2][2]-m[1][2]*m[2][1]) - m[0][1]*(m[1][0]*m[2][2]-m[1][2]*m[2][0]) +
		m[0][2]*(m[1][0]*m[2][1]-m[1][1]*m[2][0])
}

// solve3 solves m·d = rhs by Cramer's rule; false if m is singular.
func solve3(m [3][3]float64, rhs [3]float64) ([3]float64, bool) {
	det := det3(m)
	if det == 0.0 {
		return [3]float64{}, false
	}
	var answer [3]float64
	for col := 0; col < 3; col++ {
		var swapped [3][3]float64
		for r := 0; r < 3; r++ {
			for c := 0; c < 3; c++ {
				if c == col {
					swapped[r][c] = rhs[r]
				} else {
					swapped[r][c] = m[r][c]
				}
			}
		}
		answer[col] = det3(swapped) / det
	}
	return answer, true
}

// constraintCurve gives points along g = 0: a circle, or a line long enough to cross the plane.
func constraintCurve(plane *algoviz.Plane, con constraint, ring [][2]float64) [][2]float64 {
	var out [][2]float64
	if con.curve != 0.0 {
		cx := -con.u / (2.0 * con.curve)
		cy := -con.v / (2.0 * con.curve)
		r := squareRoot(con.w/con.curve + cx*cx + cy*cy)
		for _, p := range ring {
			out = append(out, [2]float64{cx + r*p[0], cy + r*p[1]})
		}
		return out
	}
	// u·x + v·y = w: the point nearest the origin, then far along the line both ways.
	n2 := con.u*con.u + con.v*con.v
	px := con.u * con.w / n2
	py := con.v * con.w / n2
	reach := (plane.XMax() - plane.XMin() + plane.YMax() - plane.YMin()) / squareRoot(n2)
	out = append(out, [2]float64{px - reach*con.v, py + reach*con.u})
	out = append(out, [2]float64{px + reach*con.v, py - reach*con.u})
	return out
}

// levelSet is the contour line f = level: an ellipse round (a, b).
func levelSet(o objective, level float64, ring [][2]float64) [][2]float64 {
	rx := squareRoot(level)
	ry := squareRoot(level / o.stretch)
	var out [][2]float64
	for _, p := range ring {
		out = append(out, [2]float64{o.a + rx*p[0], o.b + ry*p[1]})
	}
	return out
}

// newtonLagrange is Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ.
func newtonLagrange(plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer,
	obj objective, con constraint, startX, startY, tolerance float64, maxSteps int,
	ring [][2]float64) (float64, float64, float64) {
	curve := con.curve
	stretch := obj.stretch
	x := startX
	y := startY
	// The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
	f0, f1 := fGradient(obj, x, y)
	n0, n1 := gGradient(con, x, y)
	gg := n0*n0 + n1*n1
	lam := 0.0
	if gg > 0.0 {
		lam = (f0*n0 + f1*n1) / gg
	}
	point := plane.AddPoint(x, y, "x", "dot")
	plane.Path("trail", [][2]float64{{x, y}}, false, "path")
	for step := 0; step <= maxSteps; step++ {
		fx, fy := fGradient(obj, x, y)
		gx, gy := gGradient(con, x, y)
		g := gValue(con, x, y)
		// ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
		lx := fx - lam*gx
		ly := fy - lam*gy
		table.SetReal(0, 0, x)
		table.SetReal(0, 1, y)
		table.SetReal(0, 2, lam)
		table.SetReal(1, 0, lx)
		table.SetReal(1, 1, ly)
		table.SetReal(1, 2, -g)
		plane.Path("level set of f", levelSet(obj, fValue(obj, x, y), ring), true, "frontier")
		plane.Path("∇f", [][2]float64{{x, y}, {x + arrow*fx, y + arrow*fy}}, false, "active")
		plane.Path("λ·∇g", [][2]float64{{x, y}, {x + arrow*lam*gx, y + arrow*lam*gy}}, false, "pivot")
		t.Set("∇f × ∇g", fx*gy-fy*gx)
		residual := lx*lx + ly*ly + g*g
		chart.Add("residual", float64(step), fmath.Log(max(residual, 1e-32))/(2.0*ln10))
		if residual < tolerance*tolerance {
			t.Set("steps", step)
			// Second-order check: is f curving up or down along the constraint? Walk along its tangent.
			tx := -gy
			ty := gx
			bend := 2.0*(1.0-lam*curve)*tx*tx + 2.0*(stretch-lam*curve)*ty*ty
			if bend > 0 {
				plane.Mark(point, "done")
				t.Note("∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum")
			} else {
				plane.Mark(point, "rejected")
				t.Note("∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum")
			}
			return x, y, lam
		}
		if step == maxSteps {
			break
		}
		t.Set("step", step+1)
		// The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
		jacobian := [3][3]float64{
			{2.0 - lam*2.0*curve, 0.0, -gx},
			{0.0, 2.0*stretch - lam*2.0*curve, -gy},
			{-gx, -gy, 0.0},
		}
		d, ok := solve3(jacobian, [3]float64{-lx, -ly, g})
		if !ok {
			t.Note("The Newton system is singular here: stop")
			return x, y, lam
		}
		x = x + d[0]
		y = y + d[1]
		lam = lam + d[2]
		if !(plane.XMin() <= x && x <= plane.XMax() && plane.YMin() <= y && y <= plane.YMax()) {
			t.Note("Newton's step has left the map: this start is too far from a solution")
			return x, y, lam
		}
		plane.Move(point, x, y)
		plane.Extend("trail", x, y)
	}
	t.Note("Reached the steps limit, " + strconv.Itoa(maxSteps))
	return x, y, lam
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	o := input.Get("objective")
	c := input.Get("constraint")
	obj := objective{o.At(0).Float(), o.At(1).Float(), o.At(2).Float()}
	con := constraint{c.At(0).Float(), c.At(1).Float(), c.At(2).Float(), c.At(3).Float()}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(41, 41, func(x, y float64) float64 { return fValue(obj, x, y) }, false)
	var ring [][2]float64
	for k := 0; k < ringCorners; k++ {
		ring = append(ring, [2]float64{fmath.Cos(2.0 * fmath.Pi * float64(k) / ringCorners),
			fmath.Sin(2.0 * fmath.Pi * float64(k) / ringCorners)})
	}
	t.Legend("tree", "Constraint g = 0")
	t.Legend("frontier", "Contour line of f")
	t.Legend("active", "∇f")
	t.Legend("pivot", "λ·∇g")
	t.Legend("done", "Constrained minimum")
	t.Legend("rejected", "Not a minimum")
	plane.Path("g = 0", constraintCurve(plane, con, ring), con.curve != 0.0, "tree")
	centre := plane.AddPoint(obj.a, obj.b, "lowest f", "diamond")
	plane.Mark(centre, "target")
	table := t.Table("Newton on the Lagrangian", []string{"x, y, λ", "∇L"}, []string{"x", "y", "λ"})
	chart := t.Plot("residual", []string{"residual"}, "step", "log₁₀ of |∇L|")
	start := input.Get("start")
	newtonLagrange(plane, table, chart, t, obj, con, start.At(0).Float(), start.At(1).Float(),
		input.Get("tolerance").Float(), input.Get("max_steps").Int(), ring)
}
