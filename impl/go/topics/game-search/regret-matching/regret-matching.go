// Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//
// After each round a player asks, for every action: how much better would I have done had I played that instead?
// These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
// uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
// average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
package regretmatching

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
)

// learner is a player's cumulative regrets and the sum of the strategies it has played.
type learner struct {
	regrets     []int
	strategySum []float64
}

func newLearner(actions int) *learner {
	return &learner{regrets: make([]int, actions), strategySum: make([]float64, actions)}
}

func (l *learner) positive() int {
	total := 0
	for _, r := range l.regrets {
		if r > 0 {
			total += r
		}
	}
	return total
}

// strategy plays each action in proportion to its positive regret; uniform when no regret is positive.
func (l *learner) strategy() []float64 {
	total := l.positive()
	mix := make([]float64, len(l.regrets))
	for a := range l.regrets {
		if total == 0 {
			mix[a] = 1.0 / float64(len(l.regrets))
		} else {
			mix[a] = float64(max(l.regrets[a], 0)) / float64(total)
		}
	}
	return mix
}

// choose draws an action from the current strategy, in whole numbers: a ticket for each unit of
// positive regret.
func (l *learner) choose(prng *algoviz.Prng) int {
	total := l.positive()
	if total == 0 {
		return prng.NextInt(len(l.regrets))
	}
	ticket := prng.NextInt(total)
	for a := range l.regrets {
		if l.regrets[a] > 0 {
			if ticket < l.regrets[a] {
				return a
			}
			ticket -= l.regrets[a]
		}
	}
	return len(l.regrets) - 1
}

func (l *learner) average(rounds int) []float64 {
	mix := make([]float64, len(l.strategySum))
	for a := range mix {
		mix[a] = l.strategySum[a] / float64(rounds)
	}
	return mix
}

// fixedChoice draws an action with probability proportional to its weight.
func fixedChoice(prng *algoviz.Prng, weights []int) int {
	total := 0
	for _, w := range weights {
		total += w
	}
	ticket := prng.NextInt(total)
	for a := range weights {
		if ticket < weights[a] {
			return a
		}
		ticket -= weights[a]
	}
	return len(weights) - 1
}

// equilibrium returns the first player's fully mixed equilibrium strategy, if there is one: the x
// with x·A equal in every column (the second player is then indifferent) and summing to 1. Solved
// by Gaussian elimination; an empty list if the system is singular or the answer has a negative entry.
func equilibrium(payoff [][]int) []float64 {
	n := len(payoff)
	size := n + 1
	rows := make([][]float64, size)
	for r := range rows {
		rows[r] = make([]float64, size+1)
	}
	for j := 0; j < n; j++ {
		for i := 0; i < n; i++ {
			rows[j][i] = float64(payoff[i][j])
		}
		rows[j][n] = -1.0
		rows[j][n+1] = 0.0
	}
	for i := 0; i < n; i++ {
		rows[n][i] = 1.0
	}
	rows[n][n] = 0.0
	rows[n][n+1] = 1.0
	for col := 0; col < size; col++ {
		pivot := col
		for r := col + 1; r < size; r++ {
			if math.Abs(rows[r][col]) > math.Abs(rows[pivot][col]) {
				pivot = r
			}
		}
		if math.Abs(rows[pivot][col]) < 1e-12 {
			return nil
		}
		rows[col], rows[pivot] = rows[pivot], rows[col]
		for r := 0; r < size; r++ {
			if r == col {
				continue
			}
			factor := rows[r][col] / rows[col][col]
			for c := col; c <= size; c++ {
				rows[r][c] -= factor * rows[col][c]
			}
		}
	}
	x := make([]float64, n)
	for i := 0; i < n; i++ {
		x[i] = rows[i][size] / rows[i][i]
	}
	for _, p := range x {
		if p < -1e-9 {
			return nil
		}
	}
	return x
}

func percent(p float64) int {
	return int(p*100.0 + 0.5)
}

func mixText(names []string, mix []float64) string {
	var text strings.Builder
	for a := range names {
		if a > 0 {
			text.WriteString(", ")
		}
		text.WriteString(names[a] + " " + strconv.Itoa(percent(mix[a])) + "%")
	}
	return text.String()
}

// board is what is on screen: each learner's regrets, the strategies table and the first player's
// average strategy.
type board struct {
	t     *algoviz.Tracer
	names []string
	bars  []*algoviz.Array
	table *algoviz.Grid
	chart *algoviz.Plot
}

func newBoard(t *algoviz.Tracer, names []string, learners int) *board {
	b := &board{t: t, names: names}
	for p := 0; p < learners; p++ {
		b.bars = append(b.bars, t.LabelledArray("player "+strconv.Itoa(p+1)+" regrets", make([]int, len(names)), names))
	}
	b.table = t.Table("strategies", []string{"P1 now", "P1 average", "P2 now", "P2 average"}, names)
	var series []string
	for _, name := range names {
		series = append(series, name+" average")
	}
	series = append(series, names[0]+" now")
	b.chart = t.Plot("player 1 strategy", series, "round", "probability", algoviz.YRange(0, 1))
	return b
}

func (b *board) show(players []*learner, fixed []float64, rounds int) {
	b.t.Set("round", rounds)
	for p := range b.bars {
		for a := range b.names {
			b.bars[p].Set(a, players[p].regrets[a])
		}
	}
	for p := 0; p < 2; p++ {
		now, average := fixed, fixed
		if p < len(players) {
			now = players[p].strategy()
			average = players[p].average(rounds)
		}
		for a := range b.names {
			b.table.Set(2*p, a, percent(now[a]))
			b.table.Set(2*p+1, a, percent(average[a]))
		}
	}
	b.plot(players, rounds)
}

// plot adds player 1's average strategy and its current chance of rock to the chart.
func (b *board) plot(players []*learner, rounds int) {
	average := players[0].average(rounds)
	for a := range b.names {
		b.chart.Add(b.names[a]+" average", float64(rounds), average[a])
	}
	b.chart.Add(b.names[0]+" now", float64(rounds), players[0].strategy()[0])
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	names := input.Get("actions").Strs()
	// payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
	var payoff [][]int
	for _, row := range input.Get("payoff").Items() {
		payoff = append(payoff, row.Ints())
	}
	n := len(names)
	opponent := input.Get("opponent")
	learns := opponent.IsNull() // otherwise player 2 plays a fixed mix
	learners := 1
	if learns {
		learners = 2
	}
	var weights []int
	var fixed []float64
	if !learns {
		weights = opponent.Ints()
		total := 0
		for _, w := range weights {
			total += w
		}
		fixed = make([]float64, len(weights))
		for a := range weights {
			fixed[a] = float64(weights[a]) / float64(total)
		}
	}
	var players []*learner
	for p := 0; p < learners; p++ {
		players = append(players, newLearner(n))
	}
	b := newBoard(t, names, learners)
	t.Legend("done", "Best reply")
	t.Legend("target", "Played this round")

	if learns {
		target := equilibrium(payoff)
		same := true
		for a := 1; a < len(target); a++ {
			if math.Abs(target[a]-target[0]) > 1e-9 {
				same = false
			}
		}
		if len(target) > 0 && same {
			b.chart.Reference("equilibrium, every action", target[0])
		} else {
			for a := range target {
				b.chart.Reference(names[a]+" at equilibrium", target[a])
			}
		}
		t.Note("Both players start with no regrets and play uniformly at random")
	} else {
		t.Note("Player 2 does not learn: it always plays " + mixText(names, fixed))
	}

	rounds := input.Get("rounds").Int()
	detail := input.Get("detail").Int()
	every := input.Get("every").Int()
	boardEvery := input.Get("board_every").Int()
	for r := 1; r <= rounds; r++ {
		var strategies [][]float64
		for _, player := range players {
			strategies = append(strategies, player.strategy())
		}
		first := players[0].choose(prng)
		var second int
		if learns {
			second = players[1].choose(prng)
		} else {
			second = fixedChoice(prng, weights)
		}
		// Regret of each action: what it would have won against what the other player did, minus what was won.
		for a := 0; a < n; a++ {
			players[0].regrets[a] += payoff[a][second] - payoff[first][second]
		}
		if learns {
			for bb := 0; bb < n; bb++ {
				players[1].regrets[bb] += payoff[first][second] - payoff[first][bb]
			}
		}
		for p := 0; p < learners; p++ {
			for a := 0; a < n; a++ {
				players[p].strategySum[a] += strategies[p][a]
			}
		}
		if r <= detail {
			t.Note("Round " + strconv.Itoa(r) + ": player 1 plays " + names[first] + ", player 2 plays " + names[second] +
				"; player 1 wins " + strconv.Itoa(payoff[first][second]))
			b.table.Mark(0, first, "target")
			b.table.Mark(2, second, "target")
			b.show(players, fixed, r)
			b.table.Mark(0, first, "idle")
			b.table.Mark(2, second, "idle")
		} else if r%boardEvery == 0 || r == rounds {
			b.show(players, fixed, r)
		} else if r%every == 0 {
			b.plot(players, r)
		}
		if r == detail {
			t.Note("From here on the chart gets a point every " + strconv.Itoa(every) +
				" rounds, and the regrets and table are shown every " + strconv.Itoa(boardEvery))
		}
	}

	average := players[0].average(rounds)
	if !learns {
		best := 0
		bestValue := 0.0
		for a := 0; a < n; a++ {
			value := 0.0
			for bb := 0; bb < n; bb++ {
				value += fixed[bb] * float64(payoff[a][bb])
			}
			if a == 0 || value > bestValue {
				best = a
				bestValue = value
			}
		}
		b.table.Mark(1, best, "done")
		t.Note("Against this fixed mix the best reply is " + names[best] + "; regret matching plays it " +
			strconv.Itoa(percent(average[best])) + "% of the time on average, and the regrets of the other actions keep falling")
	} else {
		shares := mixText(names, average)
		balance := equilibrium(payoff)
		gap := 0
		for a := range balance {
			off := percent(average[a]) - percent(balance[a])
			if off < 0 {
				off = -off
			}
			gap = max(gap, off)
		}
		if len(balance) > 0 && gap <= 5 {
			t.Note("After " + strconv.Itoa(rounds) + " rounds player 1's average strategy is " + shares + "; the equilibrium is " +
				mixText(names, balance) + ". The strategy of the moment still swings from one action to another")
		} else {
			t.Note("After " + strconv.Itoa(rounds) + " rounds player 1's average strategy is " + shares +
				"; the strategy of the moment still swings from one action to another")
		}
	}
}
