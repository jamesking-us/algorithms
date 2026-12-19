// Active learning: let the model choose which points to have labelled, one at a time.
//
// A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
// to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
// least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
// unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
package activelearning

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// pool is the pool: each point's position and its hidden class.
type pool struct {
	xs     []float64
	ys     []float64
	labels []int
}

func (p *pool) size() int {
	return len(p.xs)
}

// makePool returns points scattered around each cluster's centre, each with its cluster's class.
func makePool(prng *algoviz.Prng, clusters algoviz.JSON) *pool {
	p := &pool{}
	for _, cluster := range clusters.Items() {
		count := cluster.Get("count").Int()
		spread := cluster.Get("spread").Float()
		for n := 0; n < count; n++ {
			dx := prng.NextGaussian()
			dy := prng.NextGaussian()
			p.xs = append(p.xs, cluster.Get("x").Float()+spread*dx)
			p.ys = append(p.ys, cluster.Get("y").Float()+spread*dy)
			p.labels = append(p.labels, cluster.Get("label").Int())
		}
	}
	return p
}

// fit is logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the two
// weights keeps them finite when the labelled points can be split perfectly.
func fit(p *pool, chosen []int, steps int, rate, penalty float64) []float64 {
	w := []float64{0.0, 0.0, 0.0}
	for step := 0; step < steps; step++ {
		slope := []float64{0.0, 0.0, 0.0}
		for _, k := range chosen {
			x := p.xs[k]
			y := p.ys[k]
			errorTerm := fmath.Sigmoid(w[0]+w[1]*x+w[2]*y) - float64(p.labels[k])
			slope[0] += errorTerm
			slope[1] += errorTerm * x
			slope[2] += errorTerm * y
		}
		w[0] -= rate * slope[0] / float64(len(chosen))
		w[1] -= rate * (slope[1]/float64(len(chosen)) + penalty*w[1])
		w[2] -= rate * (slope[2]/float64(len(chosen)) + penalty*w[2])
	}
	return w
}

// accuracy is the percentage of the whole pool the model classifies correctly.
func accuracy(w []float64, p *pool) int {
	right := 0
	for k := 0; k < p.size(); k++ {
		if (w[0]+w[1]*p.xs[k]+w[2]*p.ys[k] >= 0.0) == (p.labels[k] == 1) {
			right++
		}
	}
	return 100 * right / p.size()
}

// boundary is where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found.
func boundary(w []float64, plane *algoviz.Plane) [][2]float64 {
	var ends [][2]float64
	if w[2] != 0.0 {
		for _, x := range []float64{plane.XMin(), plane.XMax()} {
			y := -(w[0] + w[1]*x) / w[2]
			if plane.YMin() <= y && y <= plane.YMax() {
				ends = append(ends, [2]float64{x, y})
			}
		}
	}
	if w[1] != 0.0 {
		for _, y := range []float64{plane.YMin(), plane.YMax()} {
			x := -(w[0] + w[2]*y) / w[1]
			if plane.XMin() < x && x < plane.XMax() {
				ends = append(ends, [2]float64{x, y})
			}
		}
	}
	if len(ends) > 2 {
		return ends[:2]
	}
	return ends
}

// mostUncertain is the unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie).
func mostUncertain(w []float64, p *pool, labelled []bool) int {
	best := -1
	bestMargin := 0.0
	for k := 0; k < p.size(); k++ {
		if labelled[k] {
			continue
		}
		margin := w[0] + w[1]*p.xs[k] + w[2]*p.ys[k]
		if margin < 0.0 {
			margin = -margin
		}
		if best < 0 || margin < bestMargin {
			best = k
			bestMargin = margin
		}
	}
	return best
}

// anyUnlabelled is an unlabelled point chosen at random.
func anyUnlabelled(prng *algoviz.Prng, labelled []bool) int {
	var left []int
	for k := range labelled {
		if !labelled[k] {
			left = append(left, k)
		}
	}
	return left[prng.NextInt(len(left))]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	p := makePool(prng, input.Get("clusters"))
	steps := input.Get("steps").Int()
	rate := input.Get("rate").Float()
	penalty := input.Get("penalty").Float()
	queries := input.Get("queries").Int()
	size := p.size()
	t.Legend("done", "Asked by uncertainty sampling")
	t.Legend("frontier", "Asked by random sampling")

	plane := t.Plane("pool", input.Get("plane"))
	for k := 0; k < size; k++ {
		plane.Add(p.xs[k], p.ys[k])
	}
	chart := t.Plot("accuracy on the pool", []string{"uncertainty", "random"}, "labels", "accuracy %",
		algoviz.YRange(0, 100))
	var all []int
	for k := 0; k < size; k++ {
		all = append(all, k)
	}
	everything := fit(p, all, steps, rate, penalty)
	best := accuracy(everything, p)
	chart.Reference("every label", float64(best))

	// Both strategies start from the same two labels: the first point of each class.
	first := []int{slices.Index(p.labels, 0), slices.Index(p.labels, 1)}
	asked := [2][]int{}
	labelled := [2][]bool{make([]bool, size), make([]bool, size)}
	for _, k := range first {
		asked[0] = append(asked[0], k)
		asked[1] = append(asked[1], k)
	}
	for _, k := range first {
		labelled[0][k] = true
		labelled[1][k] = true
		plane.Group(k, p.labels[k])
		plane.Mark(k, "done")
	}
	names := []string{"uncertainty", "random"}
	reached := []int{0, 0} // how many labels each strategy needed to come within 2 points of the every-label model
	t.Note("One labelled point of each class to start. Each round both strategies fit a logistic regression and ask" +
		" for one more label")
	for round := 0; round <= queries; round++ {
		for s := 0; s < 2; s++ {
			w := fit(p, asked[s], steps, rate, penalty)
			state := "frontier"
			if s == 0 {
				state = "path"
			}
			plane.Path(names[s]+" boundary", boundary(w, plane), false, state)
			score := accuracy(w, p)
			chart.Add(names[s], float64(len(asked[s])), float64(score))
			if reached[s] == 0 && score >= best-2 {
				reached[s] = len(asked[s])
			}
			if round == queries {
				continue
			}
			var k int
			if s == 0 {
				k = mostUncertain(w, p, labelled[s])
			} else {
				k = anyUnlabelled(prng, labelled[s])
			}
			labelled[s][k] = true
			asked[s] = append(asked[s], k)
			plane.Group(k, p.labels[k])
			if s == 0 {
				plane.Mark(k, "done")
			} else if !labelled[0][k] {
				plane.Mark(k, "frontier")
			}
		}
		t.Set("labels", len(asked[0]))
	}

	every := "the model given every label (" + strconv.Itoa(best) + "%)"
	switch {
	case reached[0] > 0 && reached[1] > 0:
		t.Note("Within 2 points of " + every + ": uncertainty sampling after " + strconv.Itoa(reached[0]) +
			" labels, random sampling after " + strconv.Itoa(reached[1]))
	case reached[1] > 0:
		t.Note("Random sampling comes within 2 points of " + every + " after " + strconv.Itoa(reached[1]) +
			" labels; uncertainty sampling never does. Asking only near its own boundary, it never learns what" +
			" it does not know")
	case reached[0] > 0:
		t.Note("Uncertainty sampling comes within 2 points of " + every + " after " + strconv.Itoa(reached[0]) +
			" labels; random sampling never does")
	default:
		t.Note("Neither strategy comes within 2 points of " + every + " in " + strconv.Itoa(len(asked[0])) + " labels")
	}
}
