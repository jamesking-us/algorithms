// Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//
// Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
// Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
// which the noised data are more likely. A real model learns the score with a network. Here the data are a
// few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
// form: no network is trained.
package diffusionmodel

import (
	"slices"

	"algoviz"
	"algoviz/fmath"
)

// squareRoot is Newton's method for the square root, written out so every language rounds the same way.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	guess := 1.0
	if x > 1.0 {
		guess = x
	}
	for k := 0; k < 60; k++ {
		guess = 0.5 * (guess + x/guess)
	}
	return guess
}

// schedule says how much noise each step adds. beta[t] rises in a straight line; signal[t] is what
// is left of the data: the product of (1 - beta) so far, usually written alpha-bar. Index 0 is the
// clean data.
type schedule struct {
	steps  int
	beta   []float64
	signal []float64
}

func newSchedule(steps int, first, last float64) *schedule {
	s := &schedule{steps: steps, beta: make([]float64, steps+1), signal: make([]float64, steps+1)}
	s.signal[0] = 1.0
	for t := 1; t <= steps; t++ {
		b := first
		if steps != 1 {
			b = first + (last-first)*float64(t-1)/float64(steps-1)
		}
		s.beta[t] = b
		s.signal[t] = s.signal[t-1] * (1.0 - b)
	}
	return s
}

// noiseStep is one forward step: keep sqrt(1 - beta) of the point and add noise of variance beta.
func noiseStep(x, y, beta float64, prng *algoviz.Prng) []float64 {
	keep := squareRoot(1.0 - beta)
	spread := squareRoot(beta)
	noiseX := prng.NextGaussian()
	noiseY := prng.NextGaussian()
	return []float64{keep*x + spread*noiseX, keep*y + spread*noiseY}
}

// score is the exact score of the noised data at (x, y): the slope of the log of their density.
// After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The
// score of that mixture points from (x, y) towards a weighted average of the centres, nearer ones
// weighing more.
func score(x, y float64, data [][]float64, signal float64) [2]float64 {
	scale := squareRoot(signal)
	variance := 1.0 - signal
	exponents := make([]float64, len(data))
	for k := range data {
		dx := x - scale*data[k][0]
		dy := y - scale*data[k][1]
		exponents[k] = -(dx*dx + dy*dy) / (2.0 * variance)
	}
	top := exponents[0]
	for _, e := range exponents {
		top = max(top, e)
	}
	total := 0.0
	meanX := 0.0
	meanY := 0.0
	for k := range data {
		weight := fmath.Exp(exponents[k] - top)
		total += weight
		meanX += weight * scale * data[k][0]
		meanY += weight * scale * data[k][1]
	}
	return [2]float64{(meanX/total - x) / variance, (meanY/total - y) / variance}
}

// denoiseStep is one backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back.
func denoiseStep(x, y float64, data [][]float64, sched *schedule, t int, prng *algoviz.Prng) []float64 {
	beta := sched.beta[t]
	s := score(x, y, data, sched.signal[t])
	grow := squareRoot(1.0 - beta)
	meanX := (x + beta*s[0]) / grow
	meanY := (y + beta*s[1]) / grow
	if t == 1 {
		return []float64{meanX, meanY} // the last step adds no noise
	}
	spread := squareRoot(beta)
	noiseX := prng.NextGaussian()
	noiseY := prng.NextGaussian()
	return []float64{meanX + spread*noiseX, meanY + spread*noiseY}
}

// distanceToData is the mean squared distance from each point to the nearest data point, shrunk as
// that noise level shrinks it. At level 0 this is the distance to the data themselves: 0 when every
// point sits on the shape.
func distanceToData(cloud, data [][]float64, signal float64) float64 {
	scale := squareRoot(signal)
	total := 0.0
	for _, p := range cloud {
		best := -1.0
		for _, d := range data {
			dx := p[0] - scale*d[0]
			dy := p[1] - scale*d[1]
			square := dx*dx + dy*dy
			if best < 0.0 || square < best {
				best = square
			}
		}
		total += best
	}
	return total / float64(len(cloud))
}

func show(plane *algoviz.Plane, points []int, cloud [][]float64) {
	for i := range points {
		plane.Move(points[i], cloud[i][0], cloud[i][1])
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var data [][]float64
	for _, item := range input.Get("data").Items() {
		data = append(data, []float64{item.At(0).Float(), item.At(1).Float()})
	}
	steps := input.Get("steps").Int()
	every := input.Get("every").Int()
	sched := newSchedule(steps, input.Get("beta_first").Float(), input.Get("beta_last").Float())
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	t.Legend("target", "Data")
	t.Legend("active", "Sample")

	// Forward: the data themselves are noised, step by step.
	noising := t.Plane("noising", input.Get("plane"))
	chart := t.Plot("distance", []string{"noising", "sampling"}, "noise level",
		"squared distance to the nearest data point")
	cloud := make([][]float64, len(data))
	var points []int
	for i := range data {
		cloud[i] = slices.Clone(data[i])
		points = append(points, noising.Add(cloud[i][0], cloud[i][1]))
	}
	noising.MarkAll(points, "target")
	t.Set("noise level", 0)
	chart.Add("noising", 0, 0.0)
	for level := 1; level <= steps; level++ {
		for i := range cloud {
			cloud[i] = noiseStep(cloud[i][0], cloud[i][1], sched.beta[level], prng)
		}
		if level%every == 0 || level == steps {
			t.Set("noise level", level)
			t.Set("signal left", sched.signal[level])
			show(noising, points, cloud)
			chart.Add("noising", float64(level), distanceToData(cloud, data, sched.signal[level]))
		}
	}
	t.Note("The shape is gone: what is left is almost pure noise, whatever the data were")

	// Backward: start from fresh noise and step back with the score of the noised data.
	sampling := t.Plane("sampling", input.Get("plane"))
	var shape []int
	for _, d := range data {
		shape = append(shape, sampling.AddPoint(d[0], d[1], nil, "diamond"))
	}
	sampling.MarkAll(shape, "target")
	count := input.Get("samples").Int()
	drawn := make([][]float64, count)
	for i := 0; i < count; i++ {
		x := prng.NextGaussian()
		y := prng.NextGaussian()
		drawn[i] = []float64{x, y}
	}
	var samples []int
	for _, p := range drawn {
		samples = append(samples, sampling.Add(p[0], p[1]))
	}
	sampling.MarkAll(samples, "active")
	t.Set("noise level", steps)
	t.Set("signal left", sched.signal[steps])
	chart.Add("sampling", float64(steps), distanceToData(drawn, data, sched.signal[steps]))
	for level := steps; level >= 1; level-- {
		for i := range drawn {
			drawn[i] = denoiseStep(drawn[i][0], drawn[i][1], data, sched, level, prng)
		}
		if (level-1)%every == 0 {
			t.Set("noise level", level-1)
			t.Set("signal left", sched.signal[level-1])
			show(sampling, samples, drawn)
			chart.Add("sampling", float64(level-1), distanceToData(drawn, data, sched.signal[level-1]))
		}
	}
	off := distanceToData(drawn, data, 1.0)
	t.Set("distance to the data", off)
	if off < 0.01 {
		t.Note("Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back")
	} else {
		t.Note("The steps were too coarse: the samples stop short of the shape, between the data points")
	}
}
