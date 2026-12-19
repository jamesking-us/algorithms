// Package fmath has elementary functions that give the same bits in every language.
//
// The standard exp, log, sin, cos and tanh are allowed to differ in the last digit between
// languages and platforms, and a single different digit can change which way a randomized
// algorithm goes. These versions use only +, -, * and /, which IEEE 754 defines exactly, in the
// same order in all the tracer libraries, so they always agree. They are accurate to about 15
// significant digits. Square root, floor, abs, min and max are exact everywhere: use math.Sqrt,
// math.Floor, math.Abs, min and max.
//
// Go may fuse x*y + z into one multiply-add instruction, which rounds once instead of twice
// (on arm64, and on amd64 built with GOAMD64=v3). An explicit conversion, float64(x*y) + z,
// forbids that, so every product below that meets a sum is converted.
package fmath

import "math"

// Pi is the double nearest to pi.
const Pi = 3.141592653589793

const (
	ln2Hi     = 0.6931471803691238
	ln2Lo     = 1.9082149292705877e-10
	invLn2    = 1.4426950408889634
	pio2Hi    = 1.5707963267341256
	pio2Lo    = 6.077100506506192e-11
	twoOverPi = 0.6366197723675814
	sqrt2     = 1.4142135623730951
	sqrtHalf  = 0.7071067811865476
)

// Exp returns e to the power x.
func Exp(x float64) float64 {
	if x > 709.0 {
		x = 709.0
	}
	if x < -745.0 {
		return 0.0
	}
	kf := math.Floor(float64(x*invLn2) + 0.5)
	r := (x - float64(kf*ln2Hi)) - float64(kf*ln2Lo)
	p := 1.0
	for n := 13; n > 0; n-- {
		p = 1.0 + float64(r*p)/float64(n)
	}
	for k := int(kf); k > 0; k-- {
		p *= 2.0
	}
	for k := int(kf); k < 0; k++ {
		p *= 0.5
	}
	return p
}

// Log returns the natural logarithm of x, which must be positive.
func Log(x float64) float64 {
	k := 0
	for x >= sqrt2 {
		x *= 0.5
		k++
	}
	for x < sqrtHalf {
		x *= 2.0
		k--
	}
	s := (x - 1.0) / (x + 1.0)
	s2 := s * s
	p := 0.0
	for n := 21; n > 1; n -= 2 {
		p = (p + 1.0/float64(n)) * s2
	}
	kf := float64(k)
	return float64(kf*ln2Hi) + (float64(2.0*s*(1.0+p)) + float64(kf*ln2Lo))
}

// reduce writes x as k * pi/2 + r with r in [-pi/4, pi/4] and returns k mod 4 and r.
func reduce(x float64) (int, float64) {
	k := math.Floor(float64(x*twoOverPi) + 0.5)
	r := (x - float64(k*pio2Hi)) - float64(k*pio2Lo)
	quarter := int64(k)
	return int(((quarter % 4) + 4) % 4), r
}

func sinSmall(r float64) float64 {
	r2 := r * r
	p := 1.0
	for n := 15; n > 1; n -= 2 {
		p = 1.0 - float64(r2*p)/float64((n-1)*n)
	}
	return r * p
}

func cosSmall(r float64) float64 {
	r2 := r * r
	p := 1.0
	for n := 16; n > 0; n -= 2 {
		p = 1.0 - float64(r2*p)/float64((n-1)*n)
	}
	return p
}

// Sin returns the sine of x (radians).
func Sin(x float64) float64 {
	quadrant, r := reduce(x)
	switch quadrant {
	case 0:
		return sinSmall(r)
	case 1:
		return cosSmall(r)
	case 2:
		return -sinSmall(r)
	default:
		return -cosSmall(r)
	}
}

// Cos returns the cosine of x (radians).
func Cos(x float64) float64 {
	quadrant, r := reduce(x)
	switch quadrant {
	case 0:
		return cosSmall(r)
	case 1:
		return -sinSmall(r)
	case 2:
		return -cosSmall(r)
	default:
		return sinSmall(r)
	}
}

// Tanh returns the hyperbolic tangent of x.
func Tanh(x float64) float64 {
	if x > 20.0 {
		return 1.0
	}
	if x < -20.0 {
		return -1.0
	}
	if -1.0 < x && x < 1.0 {
		// Near zero, sinh / cosh from their series; the formula below would lose digits.
		x2 := x * x
		s := 1.0
		c := 1.0
		for n := 19; n > 1; n -= 2 {
			s = 1.0 + float64(x2*s)/float64((n-1)*n)
			c = 1.0 + float64(x2*c)/float64((n-2)*(n-1))
		}
		return x * s / c
	}
	e := Exp(2.0 * x)
	return (e - 1.0) / (e + 1.0)
}

// Sigmoid is the logistic function 1 / (1 + e^-x).
func Sigmoid(x float64) float64 {
	return 1.0 / (1.0 + Exp(-x))
}
