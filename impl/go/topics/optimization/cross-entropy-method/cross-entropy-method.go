// Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.
package crossentropymethod

import (
	"algoviz"
	"algoviz/fmath"
)

// hill is one hill of the landscape: its centre, its height and how wide it spreads.
type hill struct {
	cx, cy, tall, wide float64
}

const outlineCorners = 24 // corners of the polygon drawn for the Gaussian's outline

// height is the landscape: a sum of smooth hills. Higher is better.
func height(hills []hill, x, y float64) float64 {
	total := 0.0
	for _, h := range hills {
		dx := x - h.cx
		dy := y - h.cy
		total += h.tall * fmath.Exp(-(dx*dx+dy*dy)/(2.0*h.wide*h.wide))
	}
	return total
}

// squareRoot is the square root by Newton's iteration, written out so that all four languages get the
// same digits. Starting above the root, each step at least halves the distance to it, and 60 steps are
// plenty for the spreads and radii met here. In your own code, call math.Sqrt.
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

// gaussianPair makes two independent standard normal numbers from two uniform ones (the Box-Muller transform).
func gaussianPair(prng *algoviz.Prng) (float64, float64) {
	u := 1.0 - prng.NextDouble() // in (0, 1], so its logarithm is finite
	v := prng.NextDouble()
	radius := squareRoot(-2.0 * fmath.Log(u))
	angle := 2.0 * fmath.Pi * v
	return radius * fmath.Cos(angle), radius * fmath.Sin(angle)
}

// outline is the ellipse two spreads out from the mean along each axis: most samples land inside it.
func outline(mx, my, sx, sy float64) [][2]float64 {
	var points [][2]float64
	for k := 0; k < outlineCorners; k++ {
		angle := 2.0 * fmath.Pi * float64(k) / outlineCorners
		points = append(points, [2]float64{mx + 2.0*sx*fmath.Cos(angle), my + 2.0*sy*fmath.Sin(angle)})
	}
	return points
}

// bestFirst gives sample numbers from the highest value to the lowest. Of equal values the earlier sample
// comes first.
func bestFirst(values []float64) []int {
	order := make([]int, len(values))
	for i := range order {
		order[i] = i
	}
	for i := 1; i < len(order); i++ {
		for k := i; k > 0 && values[order[k]] > values[order[k-1]]; k-- {
			order[k], order[k-1] = order[k-1], order[k]
		}
	}
	return order
}

// crossEntropy runs the given number of generations. Returns the final mean.
func crossEntropy(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, hills []hill, mean,
	spread [2]float64, samples, elite int, smoothing float64, generations int, prng *algoviz.Prng) (float64, float64) {
	mx := mean[0]
	my := mean[1]
	sx := spread[0]
	sy := spread[1]
	centre := plane.AddPoint(mx, my, "mean", "diamond")
	plane.Path("two spreads", outline(mx, my, sx, sy), true, "frontier")
	var population []int

	for generation := 1; generation <= generations; generation++ {
		t.Set("generation", generation)
		plane.RemoveAll(population)
		// Sample a generation from the current Gaussian, kept on the map.
		population = nil
		var values []float64
		for s := 0; s < samples; s++ {
			z0, z1 := gaussianPair(prng)
			x := min(max(mx+sx*z0, plane.XMin()), plane.XMax())
			y := min(max(my+sy*z1, plane.YMin()), plane.YMax())
			population = append(population, plane.Add(x, y))
			values = append(values, height(hills, x, y))
		}

		// Keep the elite: the best elite samples.
		order := bestFirst(values)
		var chosenPoints, otherPoints []int
		for k := 0; k < samples; k++ {
			if k < elite {
				chosenPoints = append(chosenPoints, population[order[k]])
			} else {
				otherPoints = append(otherPoints, population[order[k]])
			}
		}
		plane.MarkAll(chosenPoints, "done")
		plane.MarkAll(otherPoints, "rejected")
		chart.Add("best sample", float64(generation), values[order[0]])

		// Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
		sumX := 0.0
		sumY := 0.0
		for k := 0; k < elite; k++ {
			sumX += plane.X(population[order[k]])
			sumY += plane.Y(population[order[k]])
		}
		fitX := sumX / float64(elite)
		fitY := sumY / float64(elite)
		squareX := 0.0
		squareY := 0.0
		for k := 0; k < elite; k++ {
			dx := plane.X(population[order[k]]) - fitX
			dy := plane.Y(population[order[k]]) - fitY
			squareX += dx * dx
			squareY += dy * dy
		}
		mx = smoothing*fitX + (1.0-smoothing)*mx
		my = smoothing*fitY + (1.0-smoothing)*my
		sx = smoothing*squareRoot(squareX/float64(elite)) + (1.0-smoothing)*sx
		sy = smoothing*squareRoot(squareY/float64(elite)) + (1.0-smoothing)*sy
		plane.Move(centre, mx, my)
		plane.Path("two spreads", outline(mx, my, sx, sy), true, "frontier")
		t.Set("spread x", sx)
		t.Set("spread y", sy)
		chart.Add("height at the mean", float64(generation), height(hills, mx, my))
	}

	plane.Mark(centre, "path")
	return mx, my
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var hills []hill
	for _, h := range input.Get("hills").Items() {
		hills = append(hills, hill{h.At(0).Float(), h.At(1).Float(), h.At(2).Float(), h.At(3).Float()})
	}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return height(hills, x, y) }, true)
	t.Legend("done", "Elite")
	t.Legend("rejected", "Not elite")
	t.Legend("frontier", "Two spreads from the mean")
	chart := t.Plot("progress", []string{"best sample", "height at the mean"}, "generation", "height")
	mean := [2]float64{input.Get("mean").At(0).Float(), input.Get("mean").At(1).Float()}
	spread := [2]float64{input.Get("spread").At(0).Float(), input.Get("spread").At(1).Float()}
	crossEntropy(plane, chart, t, hills, mean, spread, input.Get("samples").Int(), input.Get("elite").Int(),
		input.Get("smoothing").Float(), input.Get("generations").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
