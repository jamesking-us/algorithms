// PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
// batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
// ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
// starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
// the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller
// of ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left
// the band in the direction its advantage favours, that pull stops pushing.
//
// The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
// the ratios and the updates are the real computation.
package ppoclipping

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const (
	meanCol      = 0 // the batch table's columns
	takenCol     = 1
	advantageCol = 2
	oldCol       = 3
	newCol       = 4
	ratioCol     = 5
)

// softmax returns probabilities proportional to exp(preference). The largest is subtracted first
// so exp cannot overflow.
func softmax(preferences []float64) []float64 {
	top := preferences[0]
	for _, value := range preferences {
		if value > top {
			top = value
		}
	}
	weights := make([]float64, len(preferences))
	total := 0.0
	for k := range preferences {
		weights[k] = fmath.Exp(preferences[k] - top)
	}
	for _, weight := range weights {
		total += weight
	}
	for k := range weights {
		weights[k] /= total
	}
	return weights
}

// sample returns the arm whose slice of [0, 1) contains u, the slices being as wide as the
// probabilities.
func sample(probabilities []float64, u float64) int {
	edge := 0.0
	for arm := 0; arm < len(probabilities)-1; arm++ {
		edge += probabilities[arm]
		if u < edge {
			return arm
		}
	}
	return len(probabilities) - 1
}

// decimal writes the number to two decimal places without trailing zeros, the same way in every
// language.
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

// expectedReturn is the average reward the policy would earn: known here because the bandit is
// scripted.
func expectedReturn(policy, means []float64) float64 {
	total := 0.0
	for arm := range policy {
		total += policy[arm] * means[arm]
	}
	return total
}

// batch is one batch of pulls: the arms and their advantages.
type batch struct {
	arms       []int
	advantages []float64
}

// learner is one training run. Without an epsilon it uses the plain, unclipped surrogate objective.
type learner struct {
	means      []float64
	noise      float64
	epsilon    float64
	clipped    bool
	rate       float64
	prng       *algoviz.Prng
	preference []float64
}

func newLearner(means []float64, noise, epsilon float64, clipped bool, rate float64, prng *algoviz.Prng) *learner {
	return &learner{means: means, noise: noise, epsilon: epsilon, clipped: clipped, rate: rate, prng: prng,
		preference: make([]float64, len(means))}
}

// collect pulls size arms from the current policy.
func (l *learner) collect(size int) batch {
	policy := softmax(l.preference)
	var arms []int
	var rewards []float64
	for i := 0; i < size; i++ {
		arm := sample(policy, l.prng.NextDouble())
		arms = append(arms, arm)
		rewards = append(rewards, l.means[arm]+l.noise*l.prng.NextGaussian())
	}
	average := 0.0
	for _, reward := range rewards {
		average += reward
	}
	average /= float64(size)
	var advantages []float64
	for _, reward := range rewards {
		advantages = append(advantages, reward-average)
	}
	return batch{arms, advantages}
}

// epoch is one step of gradient ascent on the surrogate objective over the whole batch.
func (l *learner) epoch(b batch, old []float64) {
	policy := softmax(l.preference)
	gradient := make([]float64, len(policy))
	for i := range b.arms {
		arm := b.arms[i]
		advantage := b.advantages[i]
		ratio := policy[arm] / old[arm]
		if l.clipped {
			if advantage > 0.0 && ratio > 1.0+l.epsilon {
				continue // clipped: this pull has pushed its arm up enough
			}
			if advantage < 0.0 && ratio < 1.0-l.epsilon {
				continue // clipped: this pull has pushed its arm down enough
			}
		}
		// d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
		for k := range policy {
			pulled := 0.0
			if k == arm {
				pulled = 1.0
			}
			gradient[k] += advantage * ratio * (pulled - policy[k])
		}
	}
	for k := range policy {
		l.preference[k] += l.rate * gradient[k] / float64(len(b.arms))
	}
}

// mostLikely returns the arm the policy pulls most often; the first of them if several tie.
func mostLikely(policy []float64) int {
	top := 0
	for arm := range policy {
		if policy[arm] > policy[top] {
			top = arm
		}
	}
	return top
}

// epsilonOf returns a run's epsilon, and false if it has none.
func epsilonOf(run algoviz.JSON) (float64, bool) {
	if run.Get("epsilon").IsNull() {
		return 0, false
	}
	return run.Get("epsilon").Float(), true
}

// train is a whole training run, untraced. Returns the final policy.
func train(means []float64, noise, epsilon float64, clipped bool, rate float64, seed uint64, iterations,
	batchSize, epochs int) []float64 {
	l := newLearner(means, noise, epsilon, clipped, rate, algoviz.NewPrng(seed))
	for i := 0; i < iterations; i++ {
		old := softmax(l.preference)
		b := l.collect(batchSize)
		for e := 0; e < epochs; e++ {
			l.epoch(b, old)
		}
	}
	return softmax(l.preference)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Outside the clip band")
	armsInput := input.Get("arms").Items()
	var names []string
	means := make([]float64, len(armsInput))
	for arm := range armsInput {
		names = append(names, armsInput[arm].Get("name").Str())
		means[arm] = armsInput[arm].Get("mean").Float()
	}
	runs := input.Get("runs").Items()
	var runNames []string
	for _, r := range runs {
		runNames = append(runNames, r.Get("name").Str())
	}
	iterations := input.Get("iterations").Int()
	batchSize := input.Get("batch").Int()
	epochs := input.Get("epochs").Int()
	noise := input.Get("noise").Float()
	rate := input.Get("rate").Float()
	seed := uint64(input.Get("seed").Int())
	best := 0
	for arm := range means {
		if means[arm] > means[best] {
			best = arm
		}
	}
	returns := t.Plot("return", runNames, "iteration", "expected reward")
	returns.Reference("best arm", means[best])
	epsilon, clipped := epsilonOf(runs[0]) // the first run is shown in detail
	ratios := t.Plot("ratio", names, "iteration", "new / old probability", algoviz.LogY())
	if clipped {
		ratios.Reference("1 + epsilon", 1.0+epsilon)
		if epsilon < 1.0 { // a ratio cannot fall below 0, so a wider band has no lower edge
			ratios.Reference("1 - epsilon", 1.0-epsilon)
		}
	}
	table := t.Table("batch", names, []string{"mean", "pulls", "advantage", "old", "new", "ratio"})
	for arm := range means {
		table.SetReal(arm, meanCol, means[arm])
	}
	var learners []*learner
	for _, r := range runs {
		e, c := epsilonOf(r)
		learners = append(learners, newLearner(means, noise, e, c, rate, algoviz.NewPrng(seed)))
	}
	for r := range runs {
		returns.Add(runNames[r], 0, expectedReturn(softmax(learners[r].preference), means))
	}
	for iteration := 1; iteration <= iterations; iteration++ {
		t.Set("iteration", iteration)
		for r := range runs {
			l := learners[r]
			old := softmax(l.preference)
			b := l.collect(batchSize)
			for e := 0; e < epochs; e++ {
				l.epoch(b, old)
			}
			policy := softmax(l.preference)
			if r == 0 {
				for arm := range names {
					pulls := 0
					total := 0.0
					for i := range b.arms {
						if b.arms[i] == arm {
							pulls++
							total += b.advantages[i]
						}
					}
					ratio := policy[arm] / old[arm]
					table.Set(arm, takenCol, pulls)
					if pulls > 0 {
						table.SetReal(arm, advantageCol, total/float64(pulls))
					} else {
						table.SetText(arm, advantageCol, "-")
					}
					table.SetReal(arm, oldCol, old[arm])
					table.SetReal(arm, newCol, policy[arm])
					table.SetReal(arm, ratioCol, ratio)
					outside := clipped && (ratio > 1.0+epsilon || ratio < 1.0-epsilon)
					if outside {
						table.Mark(arm, ratioCol, "rejected")
					} else {
						table.Mark(arm, ratioCol, "idle")
					}
					ratios.Add(names[arm], float64(iteration), ratio)
				}
			}
			returns.Add(runNames[r], float64(iteration), expectedReturn(policy, means))
		}
	}
	for r := range runs {
		policy := softmax(learners[r].preference)
		top := mostLikely(policy)
		t.Note(runNames[r] + ": expected reward " + decimal(expectedReturn(policy, means)) + " of a possible " +
			decimal(means[best]) + "; the policy pulls " + names[top] + " " +
			strconv.Itoa(int(policy[top]*100.0+0.5)) + "% of the time")
	}
	trials := input.Get("trials").Int()
	var summary []string
	for r := range runs {
		locked := 0
		earned := 0.0
		e, c := epsilonOf(runs[r])
		for trial := 1; trial <= trials; trial++ {
			policy := train(means, noise, e, c, rate, uint64(trial), iterations, batchSize, epochs)
			top := mostLikely(policy)
			if top != best && policy[top] >= 0.9 {
				locked++
			}
			earned += expectedReturn(policy, means)
		}
		summary = append(summary, runNames[r]+" ends locked onto a worse arm in "+strconv.Itoa(locked)+" and earns "+
			decimal(earned/float64(trials))+" on average")
	}
	t.Note("Trained again with seeds 1 to " + strconv.Itoa(trials) + ": " + strings.Join(summary, "; "))
}
