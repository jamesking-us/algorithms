// Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//
// The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
// share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
// is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
// negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
package calibration

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const golden = 0.6180339887498949 // (sqrt(5) - 1) / 2

// predictions is what the stand-in classifier said, and whether each prediction turned out right.
type predictions struct {
	scores []float64
	right  []bool
}

// makePredictions is the stand-in classifier. Each prediction has a true margin m: it is right with
// probability sigmoid(m). What the classifier reports is a distorted score: m times a factor
// ("scale"), or m * m / pivot ("twist"), which is too small below the pivot and too large above it.
func makePredictions(prng *algoviz.Prng, count int, maxMargin float64, rule algoviz.JSON) predictions {
	scores := make([]float64, count)
	right := make([]bool, count)
	scale := rule.Get("kind").Str() == "scale"
	for k := 0; k < count; k++ {
		margin := maxMargin * prng.NextDouble()
		chance := prng.NextDouble()
		right[k] = chance < fmath.Sigmoid(margin)
		if scale {
			scores[k] = margin * rule.Get("factor").Float()
		} else {
			scores[k] = margin * margin / rule.Get("pivot").Float()
		}
	}
	return predictions{scores, right}
}

// logSigmoid is log(sigmoid(x)), arranged so that neither tail overflows.
func logSigmoid(x float64) float64 {
	if x >= 0.0 {
		return -fmath.Log(1.0 + fmath.Exp(-x))
	}
	return x - fmath.Log(1.0+fmath.Exp(x))
}

// negativeLogLikelihood is the mean of -log(probability given to what actually happened), with every score divided by T.
func negativeLogLikelihood(made predictions, temperature float64) float64 {
	total := 0.0
	for k := range made.scores {
		scaled := made.scores[k] / temperature
		if made.right[k] {
			total -= logSigmoid(scaled)
		} else {
			total -= logSigmoid(-scaled)
		}
	}
	return total / float64(len(made.scores))
}

// bins groups predictions by confidence, in equal slices of the range from 0.5 to 1.
type bins struct {
	count      []int
	confidence []float64 // the sum of the confidences in the bin
	right      []int
	total      int
}

func newBins(made predictions, temperature float64, n int) *bins {
	bs := &bins{count: make([]int, n), confidence: make([]float64, n), right: make([]int, n), total: len(made.scores)}
	for k := 0; k < bs.total; k++ {
		c := fmath.Sigmoid(made.scores[k] / temperature)
		b := min(n-1, int((c-0.5)*2.0*float64(n)))
		bs.count[b]++
		bs.confidence[b] += c
		if made.right[k] {
			bs.right[b]++
		}
	}
	return bs
}

func (bs *bins) meanConfidence(b int) float64 {
	return bs.confidence[b] / float64(bs.count[b])
}

func (bs *bins) accuracy(b int) float64 {
	return float64(bs.right[b]) / float64(bs.count[b])
}

// expectedCalibrationError is the gap between confidence and accuracy in each bin, weighted by the share of predictions in it.
func (bs *bins) expectedCalibrationError() float64 {
	sum := 0.0
	for b := range bs.count {
		if bs.count[b] > 0 {
			gap := bs.accuracy(b) - bs.meanConfidence(b)
			if gap < 0.0 {
				gap = -gap
			}
			sum += float64(bs.count[b]) * gap
		}
	}
	return sum / float64(bs.total)
}

// percent writes a share between 0 and 1 as a whole percentage.
func percent(x float64) int {
	return int(x*100.0 + 0.5)
}

// show fills the table and draws one point per bin on the reliability diagram, joined by a line.
func show(bs *bins, table *algoviz.Grid, diagram *algoviz.Plane, name, state string) []int {
	var points []int
	var line [][2]float64
	for b := range bs.count {
		table.Set(b, 0, bs.count[b])
		if bs.count[b] == 0 {
			for column := 1; column < 4; column++ {
				table.SetText(b, column, "-")
			}
			continue
		}
		confidence := bs.meanConfidence(b)
		accuracy := bs.accuracy(b)
		table.Set(b, 1, percent(confidence))
		table.Set(b, 2, percent(accuracy))
		table.Set(b, 3, percent(accuracy)-percent(confidence))
		points = append(points, diagram.AddPoint(confidence, accuracy, nil, "diamond"))
		line = append(line, [2]float64{confidence, accuracy})
	}
	diagram.Path(name, line, false, state)
	return points
}

// fitTemperature scans a grid of temperatures for the lowest loss, then closes in on the minimum by
// golden-section search. The loss is convex in 1 / T, so it has a single valley in T and narrowing a
// bracket around it is safe.
func fitTemperature(made predictions, low, high float64, steps int, chart *algoviz.Plot) float64 {
	width := (high - low) / float64(steps-1)
	best := low
	bestLoss := 0.0
	for k := 0; k < steps; k++ {
		temperature := low + width*float64(k)
		loss := negativeLogLikelihood(made, temperature)
		chart.Add("loss", temperature, loss)
		if k == 0 || loss < bestLoss {
			best = temperature
			bestLoss = loss
		}
	}
	a := max(low, best-width)
	b := min(high, best+width)
	left := b - golden*(b-a)
	right := a + golden*(b-a)
	leftLoss := negativeLogLikelihood(made, left)
	rightLoss := negativeLogLikelihood(made, right)
	for b-a > 1e-4 {
		if leftLoss < rightLoss {
			b = right
			right = left
			rightLoss = leftLoss
			left = b - golden*(b-a)
			leftLoss = negativeLogLikelihood(made, left)
		} else {
			a = left
			left = right
			leftLoss = rightLoss
			right = a + golden*(b-a)
			rightLoss = negativeLogLikelihood(made, right)
		}
	}
	return (a + b) / 2.0
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	made := makePredictions(prng, input.Get("count").Int(), input.Get("max_margin").Float(), input.Get("rule"))
	count := input.Get("bins").Int()
	var labels []string
	for b := 0; b < count; b++ {
		labels = append(labels, strconv.Itoa(50+50*b/count)+"-"+strconv.Itoa(50+50*(b+1)/count)+"%")
	}
	t.Legend("target", "Before scaling")
	t.Legend("done", "After scaling")

	diagram := t.Plane("reliability", input.Get("plane"))
	diagram.Path("perfect calibration", [][2]float64{{0.5, 0.5}, {1.0, 1.0}}, false, nil)
	table := t.Table("bins", labels, []string{"count", "confidence %", "accuracy %", "gap"})
	before := newBins(made, 1.0, count)
	points := show(before, table, diagram, "before", "target")
	errorBefore := before.expectedCalibrationError()
	t.Set("ECE before", errorBefore)
	t.Set("loss before", negativeLogLikelihood(made, 1.0))

	chart := t.Plot("loss", []string{"loss"}, "temperature", "negative log-likelihood")
	search := input.Get("search")
	temperature := fitTemperature(made, search.Get("low").Float(), search.Get("high").Float(),
		search.Get("steps").Int(), chart)
	t.Set("temperature", temperature)
	t.Set("loss after", negativeLogLikelihood(made, temperature))
	if temperature > 0.95 && temperature < 1.05 {
		t.Note("The best temperature is almost exactly 1: dividing by it changes almost nothing")
	} else if temperature > 1.0 {
		t.Note("The best temperature is above 1: dividing by it pulls every confidence towards 50%")
	} else {
		t.Note("The best temperature is below 1: dividing by it pushes every confidence away from 50%")
	}

	diagram.RemoveAll(points)
	after := newBins(made, temperature, count)
	show(after, table, diagram, "after", "done")
	errorAfter := after.expectedCalibrationError()
	t.Set("ECE after", errorAfter)
	if errorBefore < 0.03 {
		t.Note("The classifier was already calibrated: every bin was within a few points of the diagonal, and still is")
	} else if errorAfter < errorBefore/2.0 {
		t.Note("One number was enough: the bins now lie along the diagonal, and no prediction changed its answer")
	} else {
		t.Note("One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways")
	}
}
