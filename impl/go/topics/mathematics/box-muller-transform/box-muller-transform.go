// Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//
// Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
// the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
// distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
package boxmullertransform

import (
	"math"

	"algoviz"
	"algoviz/fmath"
)

const (
	lowest = -3.0 // the histogram counts samples from -3 to 3 in bins of width 0.5
	width  = 0.5
)

// boxMuller makes two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1).
func boxMuller(u1, u2 float64) [2]float64 {
	radius := math.Sqrt(-2.0 * fmath.Log(u1))
	angle := 2.0 * fmath.Pi * u2
	return [2]float64{radius * fmath.Cos(angle), radius * fmath.Sin(angle)}
}

// count adds z to its bin. It returns false if z lies outside the bins.
func count(histogram *algoviz.Array, z float64) bool {
	position := int(math.Floor((z - lowest) / width))
	if position < 0 || position >= histogram.Len() {
		return false
	}
	histogram.Set(position, histogram.Peek(position)+1)
	return true
}

// sample draws pairs uniform pairs, transforms each and counts the results. It returns the normal numbers in order.
func sample(pairs int, prng *algoviz.Prng, uniform, normal *algoviz.Plane, histogram *algoviz.Array,
	t *algoviz.Tracer) []float64 {
	var values []float64
	outside := 0
	for pair := 0; pair < pairs; pair++ {
		u1 := 1.0 - prng.NextDouble() // NextDouble is in [0, 1); log needs u1 > 0
		u2 := prng.NextDouble()
		quarter := int(math.Floor(u2 * 4.0)) // which quarter turn the angle falls in, shown as a colour on both planes
		before := uniform.Add(u1, u2)
		uniform.Group(before, quarter)
		z := boxMuller(u1, u2)
		after := normal.Add(z[0], z[1])
		normal.Group(after, quarter)
		for _, value := range z {
			values = append(values, value)
			if !count(histogram, value) {
				outside++
			}
		}
	}
	total := 0.0
	for _, z := range values {
		total += z
	}
	mean := total / float64(len(values))
	spread := 0.0
	for _, z := range values {
		spread += (z - mean) * (z - mean)
	}
	t.Set("samples", len(values))
	t.Set("mean", mean)
	t.Set("variance", spread/float64(len(values)))
	t.Set("outside the bins", outside)
	return values
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	uniform := t.Plane("uniform pairs", algoviz.MustParseJSON(
		"{\"x_min\": 0, \"x_max\": 1, \"y_min\": 0, \"y_max\": 1, \"x_label\": \"u1\", \"y_label\": \"u2\"}"))
	normal := t.Plane("normal pairs", algoviz.MustParseJSON(
		"{\"x_min\": -3.5, \"x_max\": 3.5, \"y_min\": -3.5, \"y_max\": 3.5, \"x_label\": \"z0\", \"y_label\": \"z1\"}"))
	histogram := t.Array("histogram", make([]int, 12))
	sample(input.Get("pairs").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())), uniform, normal, histogram, t)
}
