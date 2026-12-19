// Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//
// From the current point x, propose a point x' a random step away. If the target density is higher there,
// move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
// x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
// needed. In the long run the walk spends time in each region in proportion to the density there, so a
// histogram of the points it visits takes the target's shape.
package metropolishastings

import (
	"algoviz"
	"algoviz/fmath"
)

// density is the target, up to a constant: a sum of bell curves, each given as [centre, width, height].
func density(bumps [][]float64, x float64) float64 {
	total := 0.0
	for _, bump := range bumps {
		d := (x - bump[0]) / bump[1]
		total += bump[2] * fmath.Exp(-0.5*d*d)
	}
	return total
}

// binOf is the histogram bar that x falls in, or -1 if it is off the chart.
func binOf(plane *algoviz.Plane, bins int, x float64) int {
	if x < plane.XMin() || x >= plane.XMax() {
		return -1
	}
	return min(int((x-plane.XMin())/(plane.XMax()-plane.XMin())*float64(bins)), bins-1)
}

// sample runs the chain for steps steps. The first shown are drawn one by one, then a summary every every steps.
func sample(bumps [][]float64, plane *algoviz.Plane, histogram *algoviz.Array, chart *algoviz.Plot, t *algoviz.Tracer,
	start, stepSize float64, steps, shown, every int, prng *algoviz.Prng) {
	bins := histogram.Len()
	counts := make([]int, bins)
	x := start
	p := density(bumps, x)
	current := plane.AddPoint(x, p, "x", "diamond")
	proposal := plane.AddPoint(x, p, "proposal", "dot")
	flagged := false // whether the proposal is drawn as rejected
	accepted := 0
	for k := 1; k <= steps; k++ {
		// Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
		candidate := x + prng.NextGaussian()*stepSize
		q := density(bumps, candidate)
		if flagged {
			plane.Mark(proposal, "idle")
			flagged = false
		}
		plane.Move(proposal, candidate, q)
		// Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
		u := prng.NextDouble()
		if u*p < q {
			x = candidate
			p = q
			accepted++
			plane.Move(current, x, p)
		} else {
			plane.Mark(proposal, "rejected")
			flagged = true
		}
		// Either way the chain is now at x, and x is counted once more.
		b := binOf(plane, bins, x)
		if b >= 0 {
			counts[b]++
			if k <= shown {
				histogram.Set(b, counts[b])
			}
		}
		if k == shown {
			plane.Remove(proposal)
			t.Note("From here on the chain runs unseen; the histogram is redrawn every few steps")
		}
		if k >= shown && (k%every == 0 || k == shown || k == steps) {
			t.Resume()
			for i := 0; i < bins; i++ {
				if histogram.Peek(i) != counts[i] {
					histogram.Set(i, counts[i])
				}
			}
			if k > shown {
				plane.Move(current, x, p)
			}
			t.Set("step", k)
			t.Set("accepted %", accepted*100/k)
			chart.Add("acceptance", float64(k), float64(accepted)/float64(k))
		}
		if k >= shown {
			t.Pause() // the chain goes on, but its steps are no longer recorded
		}
	}
	t.Resume()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Rejected proposal")
	plane := t.Plane("target", input.Get("plane"))
	var bumps [][]float64
	for _, bump := range input.Get("bumps").Items() {
		bumps = append(bumps, []float64{bump.At(0).Float(), bump.At(1).Float(), bump.At(2).Float()})
	}
	// Draw the target density as a curve.
	var curve [][2]float64
	for i := 0; i < 61; i++ {
		x := plane.XMin() + (plane.XMax()-plane.XMin())*float64(i)/60
		curve = append(curve, [2]float64{x, density(bumps, x)})
	}
	plane.Path("density", curve, false, nil)
	histogram := t.Array("histogram", make([]int, input.Get("bins").Int()))
	chart := t.Plot("acceptance", []string{"acceptance"}, "step", "fraction accepted")
	sample(bumps, plane, histogram, chart, t, input.Get("start").Float(), input.Get("step_size").Float(),
		input.Get("steps").Int(), input.Get("shown").Int(), input.Get("every").Int(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
