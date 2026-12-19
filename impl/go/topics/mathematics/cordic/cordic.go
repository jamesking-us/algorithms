// CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//
// Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
// atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
// factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
// to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
// gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//
// Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
package cordic

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	bits = 16
	one  = 1 << bits // 1.0 in fixed point
)

// angles is atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.
var angles = []int{51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2}

const quarterTurn = 102944 // π/2 in units of 2^−16

// The columns of the steps table.
const (
	atanCol = 0
	dCol    = 1
	xCol    = 2
	yCol    = 3
	leftCol = 4
)

// squareRoot is the square root by Newton's iteration.
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for step := 0; step < 60; step++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// gain is K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point.
func gain(steps int) int {
	k := 1.0
	scale := 1.0
	for i := 0; i < steps; i++ {
		k /= squareRoot(1.0 + scale*scale)
		scale /= 2.0
	}
	return int(k*one + 0.5)
}

// real is a fixed-point number as a float64.
func real(value int) float64 {
	return float64(value) / float64(one)
}

// degrees is a fixed-point angle in radians, in degrees.
func degrees(angle int) float64 {
	return real(angle) * 180.0 / fmath.Pi
}

// cordic returns (cos, sin) of the fixed-point angle, in fixed point. |angle| must be at most π.
// With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
// length without the final multiplication.
func cordic(angle, steps int, prescale bool, table *algoviz.Grid, plane *algoviz.Plane, chart *algoviz.Plot,
	t *algoviz.Tracer) (int, int) {
	k := gain(steps)
	t.Set("K", real(k))
	x := one
	if prescale {
		x = k
	}
	y := 0
	z := angle // the angle still to turn
	// The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
	if z > quarterTurn {
		oldX := x
		x = -y
		y = oldX
		z -= quarterTurn
		t.Note("More than 90° to go: turn a quarter first, which only swaps x and y")
	} else if z < -quarterTurn {
		oldX := x
		x = y
		y = -oldX
		z += quarterTurn
		t.Note("More than 90° the other way: turn a quarter first, which only swaps x and y")
	}
	tip := plane.AddPoint(real(x), real(y), "start", "dot")
	plane.Path("vector", [][2]float64{{0.0, 0.0}, {real(x), real(y)}}, false, "active")
	chart.Add("angle left", 0, degrees(z))
	for i := 0; i < steps; i++ {
		d := -1 // turn towards the target
		if z >= 0 {
			d = 1
		}
		table.SetReal(i, atanCol, degrees(angles[i]))
		table.Set(i, dCol, d)
		nextX := x - d*(y>>i) // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
		nextY := y + d*(x>>i)
		x = nextX
		y = nextY
		z -= d * angles[i]
		table.SetReal(i, xCol, real(x))
		table.SetReal(i, yCol, real(y))
		table.SetReal(i, leftCol, degrees(z))
		chart.Add("angle left", float64(i+1), degrees(z))
		plane.Mark(tip, "visited")
		tip = plane.AddPoint(real(x), real(y), strconv.Itoa(i+1), "dot")
		plane.Path("vector", [][2]float64{{0.0, 0.0}, {real(x), real(y)}}, false, "active")
	}
	if !prescale {
		t.Set("length", squareRoot(real(x)*real(x)+real(y)*real(y)))
		x = (x * k) >> bits // undo the stretching of all the steps at once
		y = (y * k) >> bits
		t.Note("Multiply by K to undo the stretch of every step: the vector returns to the unit circle")
	} else {
		t.Note("The vector started K long, so the stretch of the steps has brought it to the unit circle")
	}
	plane.Mark(tip, "visited")
	tip = plane.AddPoint(real(x), real(y), "cos, sin", "diamond")
	plane.Mark(tip, "path")
	plane.Path("vector", [][2]float64{{0.0, 0.0}, {real(x), real(y)}}, false, "path")
	t.Set("cos", real(x))
	t.Set("sin", real(y))
	return x, y
}

// unitCircle is points around the circle of radius 1, where the answer lies.
func unitCircle(segments int) [][2]float64 {
	var circle [][2]float64
	for k := 0; k < segments; k++ {
		angle := 2.0 * fmath.Pi * float64(k) / float64(segments)
		circle = append(circle, [2]float64{fmath.Cos(angle), fmath.Sin(angle)})
	}
	return circle
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Vector")
	t.Legend("path", "Result")
	steps := input.Get("steps").Int()
	radians := input.Get("degrees").Float() * fmath.Pi / 180.0
	var angle int
	if radians >= 0 {
		angle = int(radians*one + 0.5)
	} else {
		angle = -int(-radians*one + 0.5)
	}
	t.Set("angle", input.Get("degrees").Float())
	plane := t.Plane("rotation", input.Get("plane"))
	plane.Path("unit circle", unitCircle(48), true, nil)
	plane.Path("target", [][2]float64{{0.0, 0.0}, {1.2 * fmath.Cos(radians), 1.2 * fmath.Sin(radians)}}, false, nil)
	var rows []string
	for i := 0; i < steps; i++ {
		rows = append(rows, strconv.Itoa(i))
	}
	table := t.Table("steps", rows, []string{"atan 2^-i (°)", "d", "x", "y", "angle left (°)"})
	chart := t.Plot("angle", []string{"angle left"}, "step", "degrees")
	prescale := input.Has("prescale") && input.Get("prescale").Bool()
	cordic(angle, steps, prescale, table, plane, chart, t)
}
