// Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
// prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
// or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
// wrong; the third is always right and costs a table.
//
// The chunks, their token counts and their scores are made up: no retriever or model runs here.
package contextpacking

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// The columns of the chunks table.
const (
	tokensCol    = 0
	scoreCol     = 1
	per100Col    = 2
	byScoreCol   = 3
	byDensityCol = 4
	optimalCol   = 5
)

const (
	usedCol  = 0 // the columns of the results table
	totalCol = 1
)

// chunk is a retrieved chunk: what it costs and what it is worth.
type chunk struct {
	tokens, score int
}

// better tells whether chunk a is strictly better than chunk b. Densities are compared by cross-multiplying,
// with no division.
func better(a, b chunk, byDensity bool) bool {
	if byDensity {
		return a.score*b.tokens > b.score*a.tokens
	}
	return a.score > b.score
}

// ranked lists the chunks from best to worst: by score, or by score per token. Equal ones stay in input order.
func ranked(chunks []chunk, byDensity bool) []int {
	var order []int
	for i := range chunks {
		at := len(order)
		for at > 0 && better(chunks[i], chunks[order[at-1]], byDensity) {
			at--
		}
		order = slices.Insert(order, at, i)
	}
	return order
}

// greedy goes down the ranking and takes every chunk that still fits.
func greedy(chunks []chunk, budget int, byDensity bool, column int, table *algoviz.Grid, t *algoviz.Tracer) []int {
	var chosen []int
	left := budget
	for _, i := range ranked(chunks, byDensity) {
		t.Set("budget left", left)
		if table.Get(i, tokensCol) <= left {
			left -= chunks[i].tokens
			chosen = append(chosen, i)
			table.SetText(i, column, "in")
			table.Mark(i, column, "done")
		} else {
			table.SetText(i, column, "out")
			table.Mark(i, column, "rejected")
		}
	}
	t.Set("budget left", left)
	return chosen
}

// unitOf is the largest number of tokens that divides every cost and the budget: the table needs one column per unit.
func unitOf(chunks []chunk, budget int) int {
	unit := budget
	for _, c := range chunks {
		a := unit
		b := c.tokens
		for b != 0 {
			rest := a % b
			a = b
			b = rest
		}
		unit = a
	}
	return unit
}

// optimal finds the best set exactly. best[c] is the highest score reachable with c units of budget and the
// chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score.
func optimal(chunks []chunk, budget, unit int, best *algoviz.Array, table *algoviz.Grid) []int {
	capacity := budget / unit
	took := make([][]bool, len(chunks))
	for i := range chunks {
		took[i] = make([]bool, capacity+1)
		cost := chunks[i].tokens / unit
		table.Mark(i, tokensCol, "active")
		for c := capacity; c >= cost; c-- { // downwards, so that a chunk is not used twice
			withChunk := best.Peek(c-cost) + chunks[i].score
			if withChunk > best.Peek(c) {
				best.Set(c, withChunk)
				took[i][c] = true
			}
		}
		table.Mark(i, tokensCol, "idle")
	}

	// Walk back from the full budget to read off which chunks the best score used.
	var chosen []int
	c := capacity
	for i := len(chunks) - 1; i >= 0; i-- {
		if took[i][c] {
			chosen = append(chosen, i)
			c -= chunks[i].tokens / unit
			table.SetText(i, optimalCol, "in")
			table.Mark(i, optimalCol, "done")
		} else {
			table.SetText(i, optimalCol, "out")
			table.Mark(i, optimalCol, "rejected")
		}
	}
	slices.Reverse(chosen)
	return chosen
}

// report writes a policy's tokens used and total score into the results table. Returns the score.
func report(results *algoviz.Grid, row int, chunks []chunk, chosen []int) int {
	used := 0
	score := 0
	for _, i := range chosen {
		used += chunks[i].tokens
		score += chunks[i].score
	}
	results.Set(row, usedCol, used)
	results.Set(row, totalCol, score)
	return score
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "In the prompt")
	t.Legend("rejected", "Left out")
	t.Legend("target", "The best score possible")
	t.Legend("frontier", "Below the best")
	var names []string
	var chunks []chunk
	for _, item := range input.Get("chunks").Items() {
		names = append(names, item.At(0).Str())
		chunks = append(chunks, chunk{item.At(1).Int(), item.At(2).Int()})
	}
	budget := input.Get("budget").Int()
	table := t.Table("chunks", names, []string{"tokens", "score", "per 100", "by score", "by density", "optimal"})
	for i := range chunks {
		table.Set(i, tokensCol, chunks[i].tokens)
		table.Set(i, scoreCol, chunks[i].score)
		table.Set(i, per100Col, chunks[i].score*100/chunks[i].tokens)
	}
	results := t.Table("results", []string{"greedy by score", "greedy by density", "optimal"},
		[]string{"tokens used", "score"})
	t.Set("budget", budget)

	byScore := report(results, 0, chunks, greedy(chunks, budget, false, byScoreCol, table, t))
	byDensity := report(results, 1, chunks, greedy(chunks, budget, true, byDensityCol, table, t))
	t.Set("budget left", nil)

	unit := unitOf(chunks, budget)
	best := t.Array("best score by budget", make([]int, budget/unit+1))
	t.Note("The exact answer: one bar per " + strconv.Itoa(unit) + " tokens of budget, raised chunk by chunk")
	bestScore := report(results, 2, chunks, optimal(chunks, budget, unit, best, table))

	if byScore == bestScore {
		results.Mark(0, totalCol, "target")
	} else {
		results.Mark(0, totalCol, "frontier")
	}
	if byDensity == bestScore {
		results.Mark(1, totalCol, "target")
	} else {
		results.Mark(1, totalCol, "frontier")
	}
	results.Mark(2, totalCol, "target")
	var missed []string
	if byScore < bestScore {
		missed = append(missed, "by score")
	}
	if byDensity < bestScore {
		missed = append(missed, "by density")
	}
	if len(missed) == 0 {
		t.Note("Both greedy rules find the best score, " + strconv.Itoa(bestScore))
	} else {
		t.Note("The best score is " + strconv.Itoa(bestScore) + ". Greedy " + strings.Join(missed, " and greedy ") + " missed it")
	}
}
