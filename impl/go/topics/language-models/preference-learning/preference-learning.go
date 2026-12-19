// Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
// model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
// answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
// reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
// pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//
// The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
// (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
// generator. The fitting and the DPO updates are the real computations, on five answers.
package preferencelearning

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const (
	qualityCol   = 0 // then one policy column per beta
	lengthCol    = 1
	rewardCol    = 2
	referenceCol = 3
)

// pair is a preference: the answer the labeller chose and the other one.
type pair struct {
	winner, loser int
}

// decimal is the number to two decimal places without trailing zeros, written the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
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

// softmax is probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow.
func softmax(logits []float64) []float64 {
	top := logits[0]
	for _, value := range logits {
		if value > top {
			top = value
		}
	}
	weights := make([]float64, len(logits))
	for k := 0; k < len(logits); k++ {
		weights[k] = fmath.Exp(logits[k] - top)
	}
	total := 0.0
	for _, weight := range weights {
		total += weight
	}
	for k := 0; k < len(weights); k++ {
		weights[k] = weights[k] / total
	}
	return weights
}

// orderBy is the answers from the highest score to the lowest; equal scores keep their order.
func orderBy(scores []float64) []int {
	var order []int
	for i := 0; i < len(scores); i++ {
		k := len(order)
		for k > 0 && scores[order[k-1]] < scores[i] {
			k--
		}
		order = slices.Insert(order, k, i)
	}
	return order
}

// label is the scripted labeller: pick two different answers and return (preferred, other).
func label(prng *algoviz.Prng, quality []float64, length []int, noise, lengthBias float64) pair {
	n := len(quality)
	i := prng.NextInt(n)
	j := prng.NextInt(n - 1)
	if j >= i {
		j++
	}
	gap := (quality[i] + lengthBias*float64(length[i])) - (quality[j] + lengthBias*float64(length[j]))
	gap += noise * prng.NextGaussian()
	if gap > 0.0 {
		return pair{i, j}
	}
	return pair{j, i}
}

// fitRewards is gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model.
func fitRewards(pairs []pair, n, epochs int, rate float64, chart *algoviz.Plot, names []string, every int) []float64 {
	reward := make([]float64, n)
	for epoch := 1; epoch <= epochs; epoch++ {
		gradient := make([]float64, n)
		for _, p := range pairs {
			push := 1.0 - fmath.Sigmoid(reward[p.winner]-reward[p.loser]) // how surprised the model still is
			gradient[p.winner] += push
			gradient[p.loser] -= push
		}
		for k := 0; k < n; k++ {
			reward[k] += rate * gradient[k] / float64(len(pairs))
		}
		if epoch%every == 0 || epoch == 1 {
			for k := 0; k < n; k++ {
				chart.Add(names[k], float64(epoch), reward[k])
			}
		}
	}
	return reward
}

// trainDpo is DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the
// margin is beta times how much more the policy favours w over l than the reference does; the loss is
// -log sigmoid(margin). The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs
// many more epochs.
func trainDpo(pairs []pair, reference []float64, beta float64, epochs int, rate float64, table *algoviz.Grid, column int) []float64 {
	n := len(reference)
	logits := slices.Clone(reference)
	shown := 1 // the next epoch after which the table is brought up to date
	for epoch := 1; epoch <= epochs; epoch++ {
		gradient := make([]float64, n)
		for _, p := range pairs {
			w := p.winner
			l := p.loser
			margin := beta * ((logits[w] - logits[l]) - (reference[w] - reference[l]))
			push := beta * (1.0 - fmath.Sigmoid(margin))
			gradient[w] += push
			gradient[l] -= push
		}
		for k := 0; k < n; k++ {
			logits[k] += rate * gradient[k] / float64(len(pairs))
		}
		if epoch == shown || epoch == epochs {
			policy := softmax(logits)
			for k := 0; k < n; k++ {
				table.SetReal(k, column, policy[k])
			}
			shown *= 2
		}
	}
	return softmax(logits)
}

// percent is a probability as a whole number of percent, rounded to the nearest.
func percent(p float64) int {
	return int(p*100.0 + 0.5)
}

func ranking(order []int, names []string) string {
	var parts []string
	for _, k := range order {
		parts = append(parts, names[k])
	}
	return strings.Join(parts, " > ")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Ranked as truly")
	t.Legend("rejected", "Ranked out of place")
	answers := input.Get("answers").Items()
	n := len(answers)
	var names, rows []string
	quality := make([]float64, n)
	length := make([]int, n)
	for k := 0; k < n; k++ {
		a := answers[k]
		names = append(names, a.Get("name").Str())
		rows = append(rows, a.Get("name").Str()+": "+a.Get("text").Str())
		quality[k] = a.Get("quality").Float()
		length[k] = a.Get("length").Int()
	}
	betas := input.Get("betas").Floats()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	wins := t.Table("wins", names, names)
	columns := []string{"quality", "length", "reward", "reference"}
	for _, b := range betas {
		columns = append(columns, "policy beta="+decimal(b))
	}
	table := t.Table("answers", rows, columns)
	reference := input.Get("reference").Floats()
	start := softmax(reference)
	for k := 0; k < n; k++ {
		table.SetReal(k, qualityCol, quality[k])
		table.Set(k, lengthCol, length[k])
		table.SetReal(k, referenceCol, start[k])
	}
	counts := make([][]int, n)
	for k := range counts {
		counts[k] = make([]int, n)
	}
	var pairs []pair
	comparisons := input.Get("comparisons").Int()
	for c := 0; c < comparisons; c++ {
		p := label(prng, quality, length, input.Get("noise").Float(), input.Get("length_bias").Float())
		pairs = append(pairs, p)
		counts[p.winner][p.loser]++
		wins.Set(p.winner, p.loser, counts[p.winner][p.loser])
	}
	chart := t.Plot("reward model", names, "epoch", "reward")
	every := input.Get("show_every").Int()
	reward := fitRewards(pairs, n, input.Get("epochs").Int(), input.Get("rate").Float(), chart, names, every)
	learned := orderBy(reward)
	truth := orderBy(quality)
	for place := 0; place < n; place++ {
		k := learned[place]
		table.SetReal(k, rewardCol, reward[k])
		if k == truth[place] {
			table.Mark(k, rewardCol, "done")
		} else {
			table.Mark(k, rewardCol, "rejected")
		}
	}
	verdict := "a different order"
	if slices.Equal(learned, truth) {
		verdict = "the same order"
	}
	t.Note("Rewards rank the answers " + ranking(learned, names) + "; their hidden quality ranks them " +
		ranking(truth, names) + ": " + verdict)
	for b := 0; b < len(betas); b++ {
		beta := betas[b]
		policy := trainDpo(pairs, reference, beta, input.Get("dpo_epochs").Int(), input.Get("dpo_rate").Float(),
			table, referenceCol+1+b)
		// The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
		shifted := make([]float64, n)
		for k := 0; k < n; k++ {
			shifted[k] = reference[k] + reward[k]/beta
		}
		target := softmax(shifted)
		top := orderBy(policy)[0]
		t.Note("DPO with beta = " + decimal(beta) + ": the policy gives " + names[top] + " " + strconv.Itoa(percent(policy[top])) +
			"% (the reference gave " + strconv.Itoa(percent(start[top])) + "%). Reweighting the reference by exp(reward / beta) " +
			"predicts " + strconv.Itoa(percent(target[top])) + "%")
	}
}
