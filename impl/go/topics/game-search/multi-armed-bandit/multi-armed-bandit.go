// Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.
package multiarmedbandit

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// The columns of the table.
const (
	rateCol     = 0
	pullsCol    = 1
	winsCol     = 2
	estimateCol = 3
	boundCol    = 4
)

// bandit is a set of arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise.
type bandit struct {
	rates    []float64
	strategy string
	epsilon  float64
	prng     *algoviz.Prng
	t        *algoviz.Tracer
	table    *algoviz.Grid
	total    int // pulls so far, over all arms
	pulls    []int
	wins     []int
	estimate []float64
	bound    []float64
}

func newBandit(rates []float64, strategy string, epsilon float64, prng *algoviz.Prng, t *algoviz.Tracer) *bandit {
	b := &bandit{rates: rates, strategy: strategy, epsilon: epsilon, prng: prng, t: t}
	b.pulls = make([]int, len(rates))
	b.wins = make([]int, len(rates))
	b.estimate = make([]float64, len(rates))
	b.bound = make([]float64, len(rates))
	columns := []string{"true rate", "pulls", "wins", "estimate"}
	if strategy == "ucb1" {
		columns = append(columns, "bound")
	}
	var names []string
	for arm := range rates {
		names = append(names, armName(arm))
	}
	b.table = t.Table("arms", names, columns)
	for arm := range rates {
		b.table.SetReal(arm, rateCol, rates[arm])
	}
	return b
}

func armName(arm int) string {
	return string(rune('A' + arm))
}

// squareRoot is the square root by Newton's iteration, written out so that every language computes
// the same digits. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for i := 0; i < 40; i++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// bestEstimate returns the arm with the highest estimate, the first of them if several are equal.
func (b *bandit) bestEstimate() int {
	best := 0
	for arm := 1; arm < len(b.rates); arm++ {
		if b.estimate[arm] > b.estimate[best] {
			best = arm
		}
	}
	return best
}

// chooseEpsilonGreedy usually picks the arm that has paid best so far; with chance epsilon, any arm
// at random.
func (b *bandit) chooseEpsilonGreedy() int {
	if b.prng.NextDouble() < b.epsilon {
		b.t.Note("A random arm this time, to explore")
		return b.prng.NextInt(len(b.rates))
	}
	return b.bestEstimate()
}

// chooseUcb1 tries every arm once; then the arm whose estimate plus uncertainty bonus is highest.
//
// The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
// shrinks as the arm is tried, so no arm is given up on for good.
func (b *bandit) chooseUcb1() int {
	for arm := range b.rates {
		if b.pulls[arm] == 0 {
			return arm
		}
	}
	best := 0
	for arm := range b.rates {
		bonus := squareRoot(2.0 * fmath.Log(float64(b.total)) / float64(b.pulls[arm]))
		b.bound[arm] = b.estimate[arm] + bonus
		b.table.SetReal(arm, boundCol, b.bound[arm])
		if b.bound[arm] > b.bound[best] {
			best = arm
		}
	}
	return best
}

// pull chooses an arm, pulls it and learns from what it paid. Returns the arm.
func (b *bandit) pull() int {
	var arm int
	if b.strategy == "ucb1" {
		arm = b.chooseUcb1()
	} else {
		arm = b.chooseEpsilonGreedy()
	}
	b.table.Mark(arm, estimateCol, "active")
	won := b.prng.NextDouble() < b.rates[arm]
	b.total++
	b.pulls[arm]++
	b.table.Set(arm, pullsCol, b.pulls[arm])
	if won {
		b.wins[arm]++
		b.table.Set(arm, winsCol, b.wins[arm])
	}
	b.estimate[arm] = float64(b.wins[arm]) / float64(b.pulls[arm])
	b.table.SetReal(arm, estimateCol, b.estimate[arm])
	b.table.Mark(arm, estimateCol, "idle")
	return arm
}

// show brings the table up to date, given what it showed last.
func (b *bandit) show(shownPulls, shownWins []int, shownBound []float64) {
	for arm := range b.rates {
		if b.pulls[arm] != shownPulls[arm] {
			b.table.Set(arm, pullsCol, b.pulls[arm])
			b.table.SetReal(arm, estimateCol, b.estimate[arm])
		}
		if b.wins[arm] != shownWins[arm] {
			b.table.Set(arm, winsCol, b.wins[arm])
		}
		if b.strategy == "ucb1" && b.bound[arm] != shownBound[arm] {
			b.table.SetReal(arm, boundCol, b.bound[arm])
		}
	}
}

// regretText writes the regret to one decimal place.
func regretText(regret float64) string {
	tenths := int(regret*10.0 + 0.5)
	return strconv.Itoa(tenths/10) + "." + strconv.Itoa(tenths%10)
}

// play pulls `pulls` times. The first `shown` pulls are shown one by one, then the table is brought
// up to date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
//
// Regret is what was lost against always pulling the best arm: the best rate minus the rate of
// the arm pulled, added up. Returns how often each arm was pulled.
func play(rates []float64, strategy string, epsilon float64, pulls, shown int, seed uint64, t *algoviz.Tracer) []int {
	b := newBandit(rates, strategy, epsilon, algoviz.NewPrng(seed), t)
	chart := t.Plot("regret", []string{"regret"}, "pulls", "regret")
	best := 0
	for arm := 1; arm < len(rates); arm++ {
		if rates[arm] > rates[best] {
			best = arm
		}
	}
	regret := 0.0
	nextReport := 25
	shownPulls := slices.Clone(b.pulls)
	shownWins := slices.Clone(b.wins)
	shownBound := slices.Clone(b.bound)
	if shown == 0 {
		t.Pause()
	}
	for n := 1; n <= pulls; n++ {
		arm := b.pull()
		regret += rates[best] - rates[arm]
		if n <= shown {
			t.Set("pulls", n)
		}
		t.Resume() // if it was paused: what follows is recorded
		if n%10 == 0 {
			chart.Add("regret", float64(n), regret)
		}
		if n > shown && (n >= nextReport || n == pulls) {
			t.Set("pulls", n)
			b.show(shownPulls, shownWins, shownBound)
			shownPulls = slices.Clone(b.pulls)
			shownWins = slices.Clone(b.wins)
			shownBound = slices.Clone(b.bound)
			for nextReport <= n {
				nextReport = 2 * nextReport
			}
		}
		if n == shown {
			t.Note("From here on the table is brought up to date after 25, 50, 100 pulls and so on")
			shownPulls = slices.Clone(b.pulls)
			shownWins = slices.Clone(b.wins)
			shownBound = slices.Clone(b.bound)
		}
		if n >= shown {
			t.Pause() // the next pull runs, but is not recorded step by step
		}
	}
	t.Resume()
	t.Note("After " + strconv.Itoa(pulls) + " pulls the best arm, " + armName(best) + ", had " +
		strconv.Itoa(b.pulls[best]) + " of them. Expected winnings lost to the other arms: " + regretText(regret))
	return b.pulls
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	rates := input.Get("arms").Floats()
	play(rates, input.Get("strategy").Str(), input.Get("epsilon").Float(), input.Get("pulls").Int(),
		input.Get("shown_pulls").Int(), uint64(input.Get("seed").Int()), t)
}
