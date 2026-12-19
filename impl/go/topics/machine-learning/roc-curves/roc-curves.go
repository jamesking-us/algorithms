// ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//
// Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
// Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
// moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
// let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
// checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
package roccurves

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

// makeScores gives scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier.
func makeScores(prng *algoviz.Prng, count int, mean, spread float64, step int) []int {
	var scores []int
	for n := 0; n < count; n++ {
		value := mean + spread*prng.NextGaussian()
		value = min(max(value, 0.0), 100.0)
		whole := int(value + 0.5)
		scores = append(scores, (whole+step/2)/step*step)
	}
	return scores
}

// ranked orders the examples from the highest score to the lowest; on a tie positives first, then by number.
func ranked(scores []int, positive []bool) []int {
	order := make([]int, len(scores))
	for k := range order {
		order[k] = k
	}
	slices.SortStableFunc(order, func(a, b int) int {
		if scores[a] != scores[b] {
			return cmp.Compare(scores[b], scores[a])
		}
		if positive[a] != positive[b] {
			if positive[a] {
				return -1
			}
			return 1
		}
		return cmp.Compare(a, b)
	})
	return order
}

// pairAuc is the other meaning of AUC: the share of (positive, negative) pairs where the positive
// scores higher, a tie counting one half. Every pair is compared.
func pairAuc(scores []int, positive []bool) float64 {
	halves := 0
	pairs := 0
	for p := range scores {
		if !positive[p] {
			continue
		}
		for n := range scores {
			if positive[n] {
				continue
			}
			pairs++
			high := scores[p]
			low := scores[n]
			if high > low {
				halves += 2
			} else if high == low {
				halves++
			}
		}
	}
	return float64(halves) / (2.0 * float64(pairs))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	step := input.Get("step").Int()
	totalPositive := input.Get("positives").Int()
	totalNegative := input.Get("negatives").Int()
	spread := input.Get("spread").Float()
	scores := makeScores(prng, totalPositive, input.Get("positive_mean").Float(), spread, step)
	scores = append(scores, makeScores(prng, totalNegative, input.Get("negative_mean").Float(), spread, step)...)
	positive := make([]bool, len(scores))
	for k := range positive {
		positive[k] = k < totalPositive
	}
	t.Legend("done", "True positive (let in)")
	t.Legend("rejected", "False positive (let in)")

	order := ranked(scores, positive)
	values := make([]int, len(order))
	var labels []string
	for i := range order {
		values[i] = scores[order[i]]
		if positive[order[i]] {
			labels = append(labels, "+")
		} else {
			labels = append(labels, "-")
		}
	}
	bars := t.LabelledArray("scores", values, labels)
	roc := t.Plane("ROC curve", input.Get("plane"))
	roc.Path("chance", [][2]float64{{0.0, 0.0}, {1.0, 1.0}}, false, "visited")
	roc.Path("ROC", [][2]float64{{0.0, 0.0}}, false, "path")
	curve := [][2]float64{{0.0, 0.0}}
	chart := t.Plot("precision-recall", []string{"precision"}, "recall", "precision",
		algoviz.YRange(0, 1))
	chart.Reference("share of positives", float64(totalPositive)/float64(totalPositive+totalNegative))

	truePositives := 0
	falsePositives := 0
	area := 0.0
	i := 0
	for i < len(order) {
		threshold := scores[order[i]]
		t.Set("threshold", threshold)
		// Everything scoring at least the threshold is let in together: tied examples move as one.
		for i < len(order) && scores[order[i]] == threshold {
			if positive[order[i]] {
				truePositives++
				bars.Mark(i, "done")
			} else {
				falsePositives++
				bars.Mark(i, "rejected")
			}
			i++
		}
		bars.Pointer("threshold", i-1)
		t.Set("true positives", truePositives)
		t.Set("false positives", falsePositives)
		x := float64(falsePositives) / float64(totalNegative)
		y := float64(truePositives) / float64(totalPositive)
		previous := curve[len(curve)-1]
		area += (x - previous[0]) * (y + previous[1]) / 2.0
		curve = append(curve, [2]float64{x, y})
		roc.Extend("ROC", x, y)
		chart.Add("precision", float64(truePositives)/float64(totalPositive),
			float64(truePositives)/float64(truePositives+falsePositives))
	}

	region := append(slices.Clone(curve), [2]float64{1.0, 0.0})
	roc.FilledPath("area", region, "path")
	t.Set("AUC by trapezoids", area)
	t.Set("AUC by pairs", pairAuc(scores, positive))
	t.Note("The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting half: " +
		strconv.Itoa(totalPositive*totalNegative) + " pairs, the same number both ways")
	if totalNegative >= 4*totalPositive {
		t.Note("With " + strconv.Itoa(totalNegative) + " negatives to " + strconv.Itoa(totalPositive) +
			" positives a small false positive rate is still many false positives: the ROC curve looks good" +
			" while precision falls towards the share of positives")
	} else if area < 0.6 {
		t.Note("The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half")
	}
}
