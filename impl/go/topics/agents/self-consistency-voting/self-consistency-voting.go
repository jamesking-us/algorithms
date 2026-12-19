// Parallelization, two ways. Voting: ask the same question several times and keep the most common
// answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
// split a job into independent parts, give each to its own worker, and join the results. The model is a
// stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.
package selfconsistencyvoting

import (
	"strconv"

	"algoviz"
)

// noisyAnswer is the stand-in for one model call: the right answer truth p times in 100, otherwise one of
// the other answers, chosen in proportion to weights (one weight per wrong answer, in order).
func noisyAnswer(prng *algoviz.Prng, truth, p int, weights []int) int {
	if prng.NextInt(100) < p {
		return truth
	}
	total := 0
	for _, weight := range weights {
		total += weight
	}
	pick := prng.NextInt(total)
	k := 0
	for pick >= weights[k] {
		pick -= weights[k]
		k++
	}
	if k < truth { // the k-th answer that is not the right one
		return k
	}
	return k + 1
}

// plurality is the answer given most often. Among equals, the one that was given first.
func plurality(answers []int, options int) int {
	count := make([]int, options)
	for _, answer := range answers {
		count[answer]++
	}
	best := 0
	for _, c := range count {
		best = max(best, c)
	}
	for _, answer := range answers {
		if count[answer] == best {
			return answer
		}
	}
	return -1 // no answers at all
}

// vote asks the question n times, tallies the answers as they arrive, and returns the winner.
func vote(tally *algoviz.Array, samples *algoviz.List[int], prng *algoviz.Prng, n, truth, p int, weights []int) int {
	tally.Mark(truth, "target")
	answers := make([]int, n)
	for i := 0; i < n; i++ {
		answer := noisyAnswer(prng, truth, p, weights)
		answers[i] = answer
		samples.Append(answer)
		tally.Set(answer, tally.Peek(answer)+1)
	}
	winner := plurality(answers, tally.Len())
	if winner == truth {
		tally.Mark(winner, "done")
	} else {
		tally.Mark(winner, "rejected")
	}
	return winner
}

// measure is how many of trials separate votes of n answers each come out right.
func measure(prng *algoviz.Prng, n, trials, options, truth, p int, weights []int) int {
	right := 0
	answers := make([]int, n)
	for trial := 0; trial < trials; trial++ {
		for i := 0; i < n; i++ {
			answers[i] = noisyAnswer(prng, truth, p, weights)
		}
		if plurality(answers, options) == truth {
			right++
		}
	}
	return right
}

// accuracyChart measures the vote's accuracy for every p in ps and every number of votes in sizes, and
// charts it in percent. Return the counts of right outcomes, by p and then by size.
func accuracyChart(chart *algoviz.Plot, prng *algoviz.Prng, sizes []int, trials, options, truth int, ps []int,
	weights []int) [][]int {
	counts := make([][]int, len(ps))
	for a := 0; a < len(ps); a++ {
		counts[a] = make([]int, len(sizes))
		for b := 0; b < len(sizes); b++ {
			right := measure(prng, sizes[b], trials, options, truth, ps[a], weights)
			chart.Add("p = "+strconv.Itoa(ps[a])+"%", float64(sizes[b]), 100.0*float64(right)/float64(trials))
			counts[a][b] = right
		}
	}
	return counts
}

// section is sectioning: cut the job into as many runs of neighbouring items as there are result slots, let
// one worker total each run, and join the totals. A worker's time is the size of its part. Return the
// joined total and the time taken when the workers run side by side.
func section(job, results *algoviz.Array, t *algoviz.Tracer) (int, int) {
	n := job.Len()
	workers := results.Len()
	longest := 0
	for w := 0; w < workers; w++ {
		lo := w * n / workers
		hi := (w+1)*n/workers - 1
		job.Range("part", lo, hi)
		subtotal := 0
		for i := lo; i <= hi; i++ {
			subtotal += job.Get(i)
		}
		results.Set(w, subtotal)
		longest = max(longest, subtotal)
	}
	job.Range("part", 0, -1)
	total := 0
	for w := 0; w < workers; w++ { // the join
		total += results.Get(w)
	}
	t.Set("joined result", total)
	t.Set("time in parallel", longest)
	return total, longest
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Has("items") {
		workers := input.Get("workers").Int()
		job := t.Array("job", input.Get("items").Ints())
		results := t.Array("results", make([]int, workers))
		total, longest := section(job, results, t)
		t.Note("One worker doing every part in turn would take " + strconv.Itoa(total) + " units of time; " +
			strconv.Itoa(workers) + " side by side take as long as the largest part, " + strconv.Itoa(longest))
		return
	}
	t.Legend("target", "Right answer")
	t.Legend("done", "Winner, right")
	t.Legend("rejected", "Winner, wrong")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	options := input.Get("options").Int()
	truth := input.Get("truth").Int()
	wanted := input.Get("samples").Int()
	trials := input.Get("trials").Int()
	ps := input.Get("p").Ints()
	weights := input.Get("weights").Ints()
	tally := t.Array("tally", make([]int, options))
	samples := t.List("answers")
	winner := vote(tally, samples, prng, wanted, truth, ps[0], weights)
	verdict := "wrong"
	if winner == truth {
		verdict = "right"
	}
	t.Note("Answer " + strconv.Itoa(truth) + " is the right one, and " + strconv.Itoa(tally.Peek(truth)) + " of the " +
		strconv.Itoa(wanted) + " answers gave it: the vote picks answer " + strconv.Itoa(winner) + ", which is " + verdict)
	var series []string
	for _, p := range ps {
		series = append(series, "p = "+strconv.Itoa(p)+"%")
	}
	chart := t.Plot("accuracy", series, "answers per vote", "votes that are right, %")
	t.Note("Now measure: for each size of vote, " + strconv.Itoa(trials) +
		" separate votes, for each chance p of a single right answer")
	accuracyChart(chart, prng, input.Get("sizes").Ints(), trials, options, truth, ps, weights)
}
