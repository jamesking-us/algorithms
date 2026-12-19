// Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//
// A calibration set the classifier has not seen gives one number per example: how far the classifier was from
// being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
// every class that is not further off than the threshold goes into the prediction set. If the new examples
// are like the calibration ones, the true class is in the set at least as often as was asked for.
//
// The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
package conformalprediction

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// everything is a threshold no score can exceed: every class is included.
const everything = 2.0

func softmax(logits []float64) []float64 {
	exps := make([]float64, len(logits))
	for k := range logits {
		exps[k] = fmath.Exp(logits[k])
	}
	total := 0.0
	for _, e := range exps {
		total += e
	}
	for k := range exps {
		exps[k] /= total
	}
	return exps
}

// example is one example: its true class, and the probabilities the stand-in classifier gives to each class.
type example struct {
	label         int
	probabilities []float64
}

func newExample(prng *algoviz.Prng, classes int, strength float64) *example {
	e := &example{label: prng.NextInt(classes)}
	logits := make([]float64, classes)
	for k := 0; k < classes; k++ {
		noise := prng.NextGaussian()
		boost := 0.0
		if k == e.label {
			boost = strength
		}
		logits[k] = boost + noise
	}
	e.probabilities = softmax(logits)
	return e
}

// score is the non-conformity score of class k: 1 minus its probability. Small means "fits well".
func (e *example) score(k int) float64 {
	return 1.0 - e.probabilities[k]
}

// inOrder is a sorted copy, smallest first, by insertion sort.
func inOrder(scores []float64) []float64 {
	ordered := slices.Clone(scores)
	for a := 1; a < len(ordered); a++ {
		b := a
		for b > 0 && ordered[b] < ordered[b-1] {
			ordered[b], ordered[b-1] = ordered[b-1], ordered[b]
			b--
		}
	}
	return ordered
}

// rankNeeded says which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
//
// The "+ 1" stands for the new example itself; without it the sets come out slightly too small.
func rankNeeded(count, target int) int {
	return ((count+1)*target + 99) / 100
}

func thresholdFrom(ordered []float64, rank int) float64 {
	if rank <= len(ordered) {
		return ordered[rank-1]
	}
	return everything
}

func hundredths(x float64) int {
	return int(x*100.0 + 0.5)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("classes").Strs()
	classes := len(names)
	target := input.Get("target").Int()
	count := input.Get("calibration").Int()
	tests := input.Get("test").Int()
	runs := input.Get("runs").Int()
	shown := input.Get("shown").Int()
	every := input.Get("every").Int()
	strength := input.Get("strength").Float()
	testStrength := input.Get("test_strength").Float()
	shifted := testStrength != strength
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	t.Legend("active", "In the prediction set")
	t.Legend("target", "True class left out")
	t.Set("coverage asked for %", target)
	t.Set("calibration points", count)

	var table *algoviz.Grid
	var coverage *algoviz.Plot
	var sizes *algoviz.Plot
	var summary *algoviz.Grid
	lowest := tests // the fewest and the most test sets that any one run covered
	highest := 0
	coveredOverall := 0
	for attempt := 0; attempt < runs; attempt++ {
		// Calibrate: score every calibration example by its true class, and read off the threshold.
		scores := make([]float64, count)
		for n := 0; n < count; n++ {
			e := newExample(prng, classes, strength)
			scores[n] = e.score(e.label)
		}
		ordered := inOrder(scores)
		rank := rankNeeded(count, target)
		threshold := thresholdFrom(ordered, rank)
		if attempt == 0 {
			ranks := t.Plot(
				"calibration scores", []string{"sorted scores", "threshold"}, "rank", "calibration score")
			for k := 0; k < count; k++ {
				ranks.Add("sorted scores", float64(k+1), ordered[k])
			}
			t.Set("rank needed", rank)
			if rank <= count {
				ranks.Add("threshold", 1, threshold)
				ranks.Add("threshold", float64(count), threshold)
				t.Set("threshold", threshold)
				t.Note("The calibration scores in order: the threshold is score number " + strconv.Itoa(rank) + " of " + strconv.Itoa(count) +
					", so " + strconv.Itoa(rank) + " of the " + strconv.Itoa(count) + " fall at or below it")
			} else {
				t.Note(strconv.Itoa(count) + " calibration points are too few for " + strconv.Itoa(target) + "%: the rank needed, " + strconv.Itoa(rank) +
					", is past the end, so every class has to go into every set")
			}
			columns := append(slices.Clone(names), "set size")
			table = t.Table("test points", []string{}, columns)
			coverage = t.Plot("coverage", []string{"covered so far", "asked for"}, "test points", "coverage %")
			sizes = t.Plot("set size", []string{"average set size"}, "test points", "classes per set")
			coverage.Add("asked for", 0, float64(target))
			coverage.Add("asked for", float64(tests), float64(target))
		}

		// Predict: a class goes into the set when its score is within the threshold.
		covered := 0
		sizeTotal := 0
		for j := 0; j < tests; j++ {
			e := newExample(prng, classes, testStrength)
			size := 0
			holdsTruth := false
			row := -1
			if attempt == 0 && j < shown {
				row = table.AddRow(strconv.Itoa(j+1) + " " + names[e.label])
			}
			for k := 0; k < classes; k++ {
				inside := e.score(k) <= threshold
				if inside {
					size++
					if k == e.label {
						holdsTruth = true
					}
				}
				if row >= 0 {
					table.Set(row, k, hundredths(e.probabilities[k]))
					if inside {
						table.Mark(row, k, "active")
					} else if k == e.label {
						table.Mark(row, k, "target")
					}
				}
			}
			if row >= 0 {
				table.Set(row, classes, size)
			}
			if holdsTruth {
				covered++
			}
			sizeTotal += size
			if attempt == 0 && ((j+1)%every == 0 || j+1 == tests) {
				coverage.Add("covered so far", float64(j+1), float64(covered)*100.0/float64(j+1))
				sizes.Add("average set size", float64(j+1), float64(sizeTotal)/float64(j+1))
			}
		}

		if covered < lowest {
			lowest = covered
		}
		if covered > highest {
			highest = covered
		}
		coveredOverall += covered
		if attempt == 0 {
			t.Set("coverage %", float64(covered)*100.0/float64(tests))
			t.Set("average set size", float64(sizeTotal)/float64(tests))
		}
		if runs > 1 {
			if attempt == 0 {
				summary = t.Table("runs", []string{}, []string{"threshold", "coverage %", "average set size"})
				t.Note("That was one calibration set. " + strconv.Itoa(runs-1) +
					" more runs follow, each with fresh calibration and test points")
			}
			line := summary.AddRow("run " + strconv.Itoa(attempt+1))
			if rank <= count {
				summary.SetReal(line, 0, threshold)
			} else {
				summary.SetText(line, 0, "none")
			}
			summary.SetReal(line, 1, float64(covered)*100.0/float64(tests))
			summary.SetReal(line, 2, float64(sizeTotal)/float64(tests))
			if covered*100 < target*tests {
				summary.Mark(line, 1, "target")
			}
		}
	}

	total := tests * runs
	met := coveredOverall*100 >= target*total
	held := strconv.Itoa(coveredOverall) + " of the " + strconv.Itoa(total) + " test sets hold the true class"
	if runs > 1 {
		t.Set("coverage over all runs %", float64(coveredOverall)*100.0/float64(total))
		t.Note("Between " + strconv.Itoa(lowest) + " and " + strconv.Itoa(highest) + " of each run's " + strconv.Itoa(tests) +
			" test sets hold the true class: with " + strconv.Itoa(count) +
			" calibration points the threshold is partly luck")
	}
	switch {
	case met && runs > 1:
		t.Note("Over all the runs " + held + "; " + strconv.Itoa(target) +
			"% was asked for. The promise is about this average, not about any one run")
	case met:
		t.Note(held + "; " + strconv.Itoa(target) + "% was asked for")
	case shifted:
		t.Note("The test points are not like the calibration points, so the promise no longer applies: only " +
			held + ", short of " + strconv.Itoa(target) + "%")
	default:
		t.Note(held + ", below " + strconv.Itoa(target) +
			"%: the promise is an average over calibration sets, and a single test set can fall either side")
	}
}
