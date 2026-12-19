// Successive halving: give every configuration a small training budget, keep the best scoring part,
// multiply the budget and repeat, so that most of the budget goes to the configurations that look best.
package successivehalving

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// learningCurve is the score a configuration would reach after some epochs of training, without
// measurement noise: it rises towards finalScore, quickly at first, at a rate set by speed.
func learningCurve(finalScore, speed float64, epochs int) float64 {
	return finalScore * (1.0 - fmath.Exp(-speed*float64(epochs)))
}

// rounded is a score as a whole number, for a bar; never below zero.
func rounded(score float64) int {
	if score > 0.0 {
		return int(score + 0.5)
	}
	return 0
}

// ranked gives the configurations in order of score, best first; equal scores keep their order. An
// insertion sort.
func ranked(alive []int, score []float64) []int {
	order := slices.Clone(alive)
	for i := 1; i < len(order); i++ {
		moving := order[i]
		j := i
		for j > 0 && score[order[j-1]] < score[moving] {
			order[j] = order[j-1]
			j--
		}
		order[j] = moving
	}
	return order
}

// successiveHalving runs the rungs until one configuration is left. It returns the configuration left at
// the end, the epochs spent in all, and the epochs each one was given.
//
// Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not
// had yet. At the full budget the best one left wins outright.
func successiveHalving(finals, speeds []float64, noise float64, keepPercent, minBudget, growth, maxBudget int,
	prng *algoviz.Prng, t *algoviz.Tracer) (int, int, []int) {
	count := len(finals)
	bars := t.Array("score", make([]int, count))
	chart := t.Plot("budget", []string{"successive halving", "train all fully"}, "rung", "epochs spent")
	score := make([]float64, count)
	trained := make([]int, count) // the epochs each configuration has had
	var alive []int
	for config := 0; config < count; config++ {
		alive = append(alive, config)
	}
	budget := min(minBudget, maxBudget)
	spent := 0
	rung := 0
	for {
		rung++
		if len(alive) == 1 {
			budget = maxBudget // the last one left is trained to the end
		}
		t.Set("rung", rung)
		t.Set("epochs each", budget)
		for _, config := range alive {
			spent += budget - trained[config]
			trained[config] = budget
			score[config] = learningCurve(finals[config], speeds[config], budget) + noise*prng.NextGaussian()
			bars.Set(config, rounded(score[config]))
		}
		t.Set("epochs spent", spent)
		chart.Add("successive halving", float64(rung), float64(spent))
		chart.Add("train all fully", float64(rung), float64(count*maxBudget))
		if len(alive) == 1 {
			break
		}
		keep := len(alive) * keepPercent / 100
		if keep < 1 || budget == maxBudget {
			keep = 1
		}
		t.Note("Rung " + strconv.Itoa(rung) + " is scored. Trained: " + strconv.Itoa(len(alive)) + ", kept: " +
			strconv.Itoa(keep) + ", eliminated: " + strconv.Itoa(len(alive)-keep))
		order := ranked(alive, score)
		kept := make([]bool, count)
		for position := 0; position < keep; position++ {
			kept[order[position]] = true
		}
		var left []int
		for _, config := range alive {
			if kept[config] {
				left = append(left, config)
			} else {
				bars.Mark(config, "rejected")
			}
		}
		alive = left
		if len(alive) == 1 && budget == maxBudget {
			break
		}
		budget = min(budget*growth, maxBudget)
	}
	bars.Mark(alive[0], "done")
	return alive[0], spent, trained
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Eliminated")
	t.Legend("done", "Winner")
	t.Legend("target", "Best at the full budget")
	configurations := input.Get("configurations").Items()
	count := len(configurations)
	finals := make([]float64, count)
	speeds := make([]float64, count)
	for config := 0; config < count; config++ {
		finals[config] = configurations[config].At(0).Float()
		speeds[config] = configurations[config].At(1).Float()
	}
	maxBudget := input.Get("max_budget").Int()
	winner, spent, trained := successiveHalving(finals, speeds, input.Get("noise").Float(),
		input.Get("keep_percent").Int(), input.Get("min_budget").Int(), input.Get("growth").Int(),
		maxBudget, algoviz.NewPrng(uint64(input.Get("seed").Int())), t)

	// What nobody running the search gets to see: every configuration trained to the end, without noise.
	truth := make([]float64, count)
	shown := make([]int, count)
	for config := 0; config < count; config++ {
		truth[config] = learningCurve(finals[config], speeds[config], maxBudget)
		shown[config] = rounded(truth[config])
	}
	best := 0
	for config := 1; config < count; config++ {
		if truth[config] > truth[best] {
			best = config
		}
	}
	reveal := t.Array("score at the full budget", shown)
	reveal.Mark(best, "target")
	reveal.Mark(winner, "done")
	full := count * maxBudget
	if winner == best {
		t.Note("Configuration " + strconv.Itoa(winner) + " won and is also the best at the full budget. " +
			"The search spent " + strconv.Itoa(spent) + " epochs; training all " + strconv.Itoa(count) +
			" fully takes " + strconv.Itoa(full))
	} else {
		t.Note("Configuration " + strconv.Itoa(winner) + " won with " + strconv.Itoa(rounded(truth[winner])) +
			" at the full budget, but configuration " + strconv.Itoa(best) + " would have reached " +
			strconv.Itoa(rounded(truth[best])) + ": it was eliminated after " + strconv.Itoa(trained[best]) + " of " +
			strconv.Itoa(maxBudget) + " epochs. " + "The search spent " + strconv.Itoa(spent) + " epochs; training all " +
			strconv.Itoa(count) + " fully takes " + strconv.Itoa(full))
	}
}
