// Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.
package naivebayes

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// layout says where the counts live. Row 0 of the table counts the examples of each class; feature
// f's value v has the row firstRow[f] + v, counting the examples of each class that had it.
type layout struct {
	firstRow  []int // the row of each feature's first value
	choices   []int // how many different values each feature can take
	smoothing int   // added to every count, so that nothing unseen is impossible
}

// learn: training is only counting: add one example to the table.
func learn(counts *algoviz.Grid, l *layout, example []int, label int) {
	counts.Set(0, label, counts.Value(0, label)+1)
	for f := range example {
		row := l.firstRow[f] + example[f]
		counts.Set(row, label, counts.Value(row, label)+1)
	}
}

// logScore is log P(class) plus log P(value | class) for each of the query's values. False if one
// of them is zero.
//
// Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
func logScore(counts *algoviz.Grid, t *algoviz.Tracer, l *layout, query []int, c int, name string) (float64, bool) {
	examples := 0
	for k := 0; k < counts.Cols(); k++ {
		examples += counts.Value(0, k)
	}
	inClass := counts.Get(0, c)
	if inClass == 0 {
		return 0, false
	}
	score := fmath.Log(float64(inClass) / float64(examples)) // the prior: how common the class is
	t.Set(name, score)
	for f := range query {
		seen := counts.Get(l.firstRow[f]+query[f], c)
		if seen+l.smoothing == 0 {
			return 0, false
		}
		likelihood := float64(seen+l.smoothing) / float64(inClass+l.smoothing*l.choices[f])
		t.Set("likelihood", likelihood)
		score += fmath.Log(likelihood)
		t.Set(name, score)
	}
	return score, true
}

// probabilities turns log scores into probabilities that add up to 1. All zero if every class was
// ruled out.
func probabilities(scores []float64, valid []bool) []float64 {
	top := 0.0
	hasTop := false
	for k, score := range scores {
		if valid[k] && (!hasTop || score > top) {
			top = score
			hasTop = true
		}
	}
	// Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
	var weights []float64
	total := 0.0
	for k, score := range scores {
		weight := 0.0
		if valid[k] && hasTop {
			weight = fmath.Exp(score - top)
		}
		weights = append(weights, weight)
		total += weight
	}
	var shares []float64
	for _, weight := range weights {
		if total > 0.0 {
			shares = append(shares, weight/total)
		} else {
			shares = append(shares, 0.0)
		}
	}
	return shares
}

// classify returns the class with the highest score, the earlier of two equal ones, or -1 if every
// class is ruled out.
func classify(counts *algoviz.Grid, t *algoviz.Tracer, l *layout, query []int, classes []string) int {
	var scores []float64
	var valid []bool
	best := -1
	for c := range classes {
		score, ok := logScore(counts, t, l, query, c, "log score for "+classes[c])
		if !ok {
			t.Set("log score for "+classes[c], "ruled out by a zero")
		} else if best < 0 || score > scores[best] {
			best = c
		}
		scores = append(scores, score)
		valid = append(valid, ok)
	}
	shares := probabilities(scores, valid)
	for c := range classes {
		t.Set("P("+classes[c]+")", shares[c])
	}
	return best
}

// encode returns the position of each word among the values its feature can take.
func encode(values [][]string, words []string) []int {
	var codes []int
	for f := range values {
		codes = append(codes, slices.Index(values[f], words[f]))
	}
	return codes
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	classes := input.Get("classes").Strs()
	var values [][]string
	rowLabels := []string{"all"}
	l := &layout{smoothing: input.Get("smoothing").Int()}
	for _, feature := range input.Get("features").Items() {
		choices := feature.Get("values").Strs()
		values = append(values, choices)
		l.firstRow = append(l.firstRow, len(rowLabels))
		l.choices = append(l.choices, len(choices))
		rowLabels = append(rowLabels, choices...)
	}
	counts := t.Table("counts", rowLabels, classes)
	t.Set("smoothing", l.smoothing)

	t.Note("Count the examples: how often does each value occur with each class?")
	number := 0
	for _, item := range input.Get("examples").Items() {
		words := item.Strs()
		example := encode(values, words)
		label := slices.Index(classes, words[len(values)])
		number++
		t.Note("Example " + strconv.Itoa(number) + " (" + classes[label] + "): " + strings.Join(words[:len(values)], ", "))
		learn(counts, l, example, label)
	}
	// Write down the combinations that never occurred: the zeros are what smoothing is for.
	for row := 0; row < counts.Rows(); row++ {
		for c := 0; c < counts.Cols(); c++ {
			if counts.Value(row, c) == 0 {
				counts.Set(row, c, 0)
			}
		}
	}

	answered := -1
	for _, item := range input.Get("queries").Items() {
		words := item.Strs()
		query := encode(values, words)
		if answered >= 0 {
			counts.Mark(0, answered, "idle")
		}
		t.Note("Classify: " + strings.Join(words, ", "))
		answered = classify(counts, t, l, query, classes)
		if answered >= 0 {
			t.Set("answer", classes[answered])
		} else {
			t.Set("answer", "none")
		}
		if answered >= 0 {
			counts.Mark(0, answered, "done")
		}
	}
}
