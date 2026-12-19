// Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
// the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
// agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these
// pass rates would reach by chance.
package judgeagreement

import (
	"strconv"

	"algoviz"
)

const (
	human = 0 // the rows of the table of labels
	judge = 1
	pass  = 0 // rows and columns of the confusion matrix
	fail  = 1
)

// biasedJudge is a stand-in for a model judging each item: it gives the human's label, except that it turns
// a pass into a fail with probability passToFail percent and a fail into a pass with failToPass percent.
func biasedJudge(humanLabels []int, passToFail, failToPass int, prng *algoviz.Prng) []int {
	out := make([]int, len(humanLabels))
	for item := 0; item < len(humanLabels); item++ {
		label := humanLabels[item]
		chance := failToPass
		if label == 1 {
			chance = passToFail
		}
		flip := prng.NextInt(100) < chance
		if flip {
			out[item] = 1 - label
		} else {
			out[item] = label
		}
	}
	return out
}

// confusion counts the items by (human label, judge label). Rows are the human's label, columns the judge's.
func confusion(labels, matrix *algoviz.Grid) [2][2]int {
	var counts [2][2]int
	for item := 0; item < labels.Cols(); item++ {
		h := fail
		if labels.Get(human, item) == 1 {
			h = pass
		}
		j := fail
		if labels.Get(judge, item) == 1 {
			j = pass
		}
		counts[h][j]++
		matrix.Set(h, j, counts[h][j])
	}
	return counts
}

// agreement is raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both
// labellers always give the same single label, where the formula would divide by zero.
func agreement(counts [2][2]int) (float64, float64, float64) {
	n := counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1]
	agree := counts[0][0] + counts[1][1]
	humanPass := counts[0][0] + counts[0][1]
	judgePass := counts[0][0] + counts[1][0]
	// By chance both say pass with probability (humanPass / n) * (judgePass / n), and likewise for fail.
	chance := humanPass*judgePass + (n-humanPass)*(n-judgePass) // times n * n
	observed := float64(agree) / float64(n)
	expected := float64(chance) / float64(n*n)
	if chance == n*n {
		return observed, expected, 0.0
	}
	return observed, expected, float64(agree*n-chance) / float64(n*n-chance)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Agree")
	t.Legend("rejected", "Disagree")
	humanLabels := input.Get("human").Ints()
	var judgeLabels []int
	if input.Has("judge") {
		judgeLabels = input.Get("judge").Ints()
	} else {
		judgeLabels = biasedJudge(humanLabels, input.Get("pass_to_fail").Int(), input.Get("fail_to_pass").Int(),
			algoviz.NewPrng(uint64(input.Get("seed").Int())))
	}
	n := len(humanLabels)
	var columns []string
	for i := 1; i <= n; i++ {
		columns = append(columns, strconv.Itoa(i))
	}
	labels := t.Table("labels", []string{"human", "judge"}, columns)
	for item := 0; item < n; item++ {
		labels.Set(human, item, humanLabels[item])
		labels.Set(judge, item, judgeLabels[item])
		if judgeLabels[item] == humanLabels[item] {
			labels.Mark(judge, item, "done")
		} else {
			labels.Mark(judge, item, "rejected")
		}
	}
	matrix := t.Table("confusion matrix", []string{"human: pass", "human: fail"},
		[]string{"judge: pass", "judge: fail"})
	for row := 0; row < 2; row++ {
		for column := 0; column < 2; column++ {
			matrix.Set(row, column, 0)
			if row == column {
				matrix.Mark(row, column, "done")
			} else {
				matrix.Mark(row, column, "rejected")
			}
		}
	}
	counts := confusion(labels, matrix)
	observed, expected, kappa := agreement(counts)
	t.Set("raw agreement", observed)
	t.Set("agreement by chance", expected)
	t.Set("kappa", kappa)
	agree := counts[pass][pass] + counts[fail][fail]
	t.Note("The judge agrees with the human on " + strconv.Itoa(agree) + " of " + strconv.Itoa(n) +
		" items. Labellers who pass " + strconv.Itoa(counts[pass][pass]+counts[pass][fail]) + " and " +
		strconv.Itoa(counts[pass][pass]+counts[fail][pass]) + " of " + strconv.Itoa(n) + " would agree on about " +
		strconv.Itoa(int(expected*float64(n)+0.5)) + " by chance alone")
	if counts[fail][pass] > counts[pass][fail] &&
		counts[fail][pass]*2 >= counts[fail][pass]+counts[fail][fail] {
		t.Note("The judge is lenient: it passes " + strconv.Itoa(counts[fail][pass]) + " of the " +
			strconv.Itoa(counts[fail][pass]+counts[fail][fail]) + " items the human failed")
	}
}
