// AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.
package adaboost

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

var axes = []string{"x", "y"}

// stump predicts sign (+1 or -1) where the coordinate on axis is below the threshold, and the
// opposite elsewhere.
type stump struct {
	axis      int
	threshold float64
	sign      int
}

func (s stump) predict(x, y float64) int {
	value := y
	if s.axis == 0 {
		value = x
	}
	if value < s.threshold {
		return s.sign
	}
	return -s.sign
}

// ensemble is the stumps and their votes.
type ensemble struct {
	stumps []stump
	alphas []float64
}

// decimal writes the number to two decimal places without trailing zeros, the same way in every
// language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// describe writes the stump as a rule, such as "x < 3.5 is +".
func describe(s stump) string {
	sign := "-"
	if s.sign > 0 {
		sign = "+"
	}
	return axes[s.axis] + " < " + decimal(s.threshold) + " is " + sign
}

// bestStump returns the stump with the smallest weighted error, and that error. False if every
// point is in the same place.
//
// Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
// round. Of equally good stumps the first one tried wins.
func bestStump(xs, ys []float64, labels []int, weights []float64) (stump, float64, bool) {
	var best stump
	found := false
	bestError := 0.0
	for axis := 0; axis < 2; axis++ {
		values := slices.Clone(ys)
		if axis == 0 {
			values = slices.Clone(xs)
		}
		slices.Sort(values)
		values = slices.Compact(values)
		for k := 0; k+1 < len(values); k++ {
			threshold := (values[k] + values[k+1]) / 2.0
			for _, sign := range []int{1, -1} {
				s := stump{axis, threshold, sign}
				e := 0.0
				for i := range xs {
					if s.predict(xs[i], ys[i]) != labels[i] {
						e += weights[i]
					}
				}
				if !found || e < bestError {
					best = s
					found = true
					bestError = e
				}
			}
		}
	}
	return best, bestError, found
}

// score is the weighted vote at a position: positive means class +, negative class -.
func score(stumps []stump, alphas []float64, x, y float64) float64 {
	total := 0.0
	for k := range stumps {
		total += alphas[k] * float64(stumps[k].predict(x, y))
	}
	return total
}

func boundary(plane *algoviz.Plane, s stump) [][2]float64 {
	if s.axis == 0 {
		return [][2]float64{{s.threshold, plane.YMin()}, {s.threshold, plane.YMax()}}
	}
	return [][2]float64{{plane.XMin(), s.threshold}, {plane.XMax(), s.threshold}}
}

func voteOf(score float64) int {
	if score > 0.0 {
		return 1
	}
	return -1
}

// adaboost boosts stumps for up to `rounds` rounds. Returns the stumps and their votes.
func adaboost(plane *algoviz.Plane, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, points,
	labels []int, rounds int) ensemble {
	n := len(points)
	var xs, ys []float64
	for _, p := range points {
		xs = append(xs, plane.X(p))
		ys = append(ys, plane.Y(p))
	}
	weights := make([]float64, n)
	for i := range weights {
		weights[i] = 1.0 / float64(n)
	}
	for i := 0; i < n; i++ {
		table.SetReal(0, i, weights[i])
	}
	var stumps []stump
	var alphas []float64
	for round := 1; round <= rounds; round++ {
		t.Set("round", round)
		s, e, ok := bestStump(xs, ys, labels, weights)
		if !ok {
			t.Note("Every point is in the same place, so no stump can split them")
			break
		}
		t.Set("weighted error", e)
		if e >= 0.5 {
			t.Note("No stump does better than a coin toss on these weights, so boosting stops")
			break
		}
		// The stump's say in the vote: large when its weighted error is small.
		alpha := 0.5 * fmath.Log((1.0-e)/max(e, 1e-10))
		t.Set("alpha", alpha)
		stumps = append(stumps, s)
		alphas = append(alphas, alpha)
		plane.Path("round "+strconv.Itoa(round)+": "+describe(s), boundary(plane, s), false, nil)

		// Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
		var wrong, right []int
		total := 0.0
		for i := 0; i < n; i++ {
			vote := s.predict(xs[i], ys[i])
			if vote != labels[i] {
				wrong = append(wrong, points[i])
			} else {
				right = append(right, points[i])
			}
			weights[i] *= fmath.Exp(-alpha * float64(labels[i]) * float64(vote))
			total += weights[i]
		}
		for i := 0; i < n; i++ {
			weights[i] /= total
			table.SetReal(0, i, weights[i])
		}
		plane.MarkAll(right, "idle")
		plane.MarkAll(wrong, "target")

		plane.SetField(21, 21, func(x, y float64) float64 { return score(stumps, alphas, x, y) }, false)
		mistakes := 0
		for i := 0; i < n; i++ {
			if voteOf(score(stumps, alphas, xs[i], ys[i])) != labels[i] {
				mistakes++
			}
		}
		chart.Add("weighted error", float64(round), e)
		chart.Add("vote's error", float64(round), float64(mistakes)/float64(n))
		if e == 0.0 {
			t.Note("This stump alone classifies every point correctly, so there is nothing left to boost")
			break
		}
	}
	return ensemble{stumps, alphas}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Misclassified")
	plane := t.Plane("data", input.Get("plane"))
	var points, labels []int
	var names []string
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.AddPoint(item.At(0).Float(), item.At(1).Float(), strconv.Itoa(len(points)+1), "dot")
		plane.Group(point, label)
		points = append(points, point)
		if label == 1 {
			labels = append(labels, 1)
		} else {
			labels = append(labels, -1)
		}
		names = append(names, strconv.Itoa(len(points)))
	}
	table := t.Table("weights", []string{"weight"}, names)
	chart := t.Plot("error", []string{"weighted error", "vote's error"}, "round", "error")
	result := adaboost(plane, table, chart, t, points, labels, input.Get("rounds").Int())

	// The final classifier is the weighted vote; show which points it still gets wrong.
	var wrong []int
	for i := range points {
		vote := score(result.stumps, result.alphas, plane.X(points[i]), plane.Y(points[i]))
		if voteOf(vote) != labels[i] {
			wrong = append(wrong, points[i])
		}
	}
	plane.MarkAll(points, "idle")
	plane.MarkAll(wrong, "target")
	t.Set("vote's mistakes", len(wrong))
}
