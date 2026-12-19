// Model routing by cascade: every request goes to a cheap model first, which answers and says how
// confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
// answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
// depends on whether the cheap model's confidence can be trusted.
package modelcascade

import (
	"strconv"

	"algoviz"
)

const (
	difficultyRow  = 0 // the rows of the table of requests
	confidenceRow  = 1
	cheapRightRow  = 2
	costlyRightRow = 3
	escalatedCol   = 0 // the columns of the sweep
	costCol        = 1
	correctCol     = 2
)

// result is what one threshold gives: how many requests escalated, the total cost, the correct answers.
type result struct {
	escalated int
	cost      int
	correct   int
}

func bit(b bool) int {
	if b {
		return 1
	}
	return 0
}

// standInModels are stand-ins for the two models. The cheap one is right with probability (100 - difficulty)
// percent; its confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has
// nothing to do with the difficulty if it is overconfident. The costly one is right costlyAccuracy
// percent of the time whatever the difficulty.
func standInModels(difficulties []int, overconfident bool, costlyAccuracy int, prng *algoviz.Prng,
	requests *algoviz.Grid) {
	for r := 0; r < len(difficulties); r++ {
		difficulty := difficulties[r]
		cheapRight := prng.NextInt(100) >= difficulty
		noise := prng.NextInt(21)
		confidence := 100 - difficulty + noise - 10
		if overconfident {
			confidence = 75 + noise
		}
		confidence = max(0, min(99, confidence))
		costlyRight := prng.NextInt(100) < costlyAccuracy
		requests.Set(difficultyRow, r, difficulty)
		requests.Set(confidenceRow, r, confidence)
		requests.Set(cheapRightRow, r, bit(cheapRight))
		requests.Set(costlyRightRow, r, bit(costlyRight))
	}
}

// cascade routes every request at one threshold. Return how many escalated, the total cost and the number of
// correct answers.
func cascade(requests *algoviz.Grid, threshold, cheapCost, costlyCost int) result {
	escalated := 0
	cost := 0
	correct := 0
	for r := 0; r < requests.Cols(); r++ {
		cost += cheapCost // the cheap model always runs
		if requests.Value(confidenceRow, r) < threshold {
			escalated++
			cost += costlyCost
			correct += requests.Value(costlyRightRow, r)
			requests.Mark(confidenceRow, r, "frontier")
		} else {
			correct += requests.Value(cheapRightRow, r)
		}
	}
	return result{escalated, cost, correct}
}

// sweep runs the cascade at each threshold in turn, lowest first, and charts cost against accuracy.
func sweep(requests *algoviz.Grid, thresholds []int, cheapCost, costlyCost int,
	table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) []result {
	var results []result
	n := requests.Cols()
	for _, threshold := range thresholds {
		t.Set("threshold", threshold)
		res := cascade(requests, threshold, cheapCost, costlyCost)
		row := table.AddRow("below " + strconv.Itoa(threshold))
		table.Set(row, escalatedCol, res.escalated)
		table.Set(row, costCol, res.cost)
		table.Set(row, correctCol, res.correct)
		chart.Add("cascade", float64(res.cost), float64(res.correct)/float64(n))
		results = append(results, res)
	}
	return results
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Escalated")
	t.Legend("done", "Chosen threshold")
	difficulties := input.Get("difficulties").Ints()
	thresholds := input.Get("thresholds").Ints()
	n := len(difficulties)
	var columns []string
	for r := 1; r <= n; r++ {
		columns = append(columns, strconv.Itoa(r))
	}
	requests := t.Table("requests", []string{"difficulty", "confidence", "cheap right", "costly right"}, columns)
	standInModels(difficulties, input.Get("overconfident").Bool(), input.Get("costly_accuracy").Int(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), requests)
	table := t.Table("sweep", []string{}, []string{"escalated", "cost", "correct"})
	chart := t.Plot("cost against accuracy", []string{"cascade", "straight line"}, "total cost (cents)",
		"share correct")
	results := sweep(requests, thresholds, input.Get("cheap_cost").Int(),
		input.Get("costly_cost").Int(), table, chart, t)
	// The straight line between the two ends is what escalating requests at random would give.
	first := results[0]
	last := results[len(results)-1]
	chart.Add("straight line", float64(first.cost), float64(first.correct)/float64(n))
	chart.Add("straight line", float64(last.cost), float64(last.correct)/float64(n))
	best := 0 // the cheapest threshold whose accuracy is within one answer of the best
	most := 0
	for _, res := range results {
		most = max(most, res.correct)
	}
	for results[best].correct < most-1 {
		best++
	}
	table.Mark(best, correctCol, "done")
	if best == len(results)-1 {
		t.Note("Escalating everything costs " + strconv.Itoa(last.cost) + " cents for " + strconv.Itoa(last.correct) +
			" of " + strconv.Itoa(n) + " correct. No lower threshold comes within one answer of that: this confidence does not " +
			"pick out the requests that need the costly model")
	} else {
		t.Note("Escalating everything costs " + strconv.Itoa(last.cost) + " cents for " + strconv.Itoa(last.correct) +
			" of " + strconv.Itoa(n) + " correct. Escalating only below " + strconv.Itoa(thresholds[best]) + " costs " +
			strconv.Itoa(results[best].cost) + " cents for " + strconv.Itoa(results[best].correct) + " correct")
	}
}
