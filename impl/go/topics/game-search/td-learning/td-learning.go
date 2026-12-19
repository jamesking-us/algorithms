// TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
// right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
// every step the estimate of the state it left moves towards the reward plus the estimate of the
// state it reached: the target is bootstrapped from the estimates themselves.
package tdlearning

import (
	"fmt"
	"math"
	"slices"
	"strconv"

	"algoviz"
)

// walk holds estimates of every state's value, one set per learning rate, all learning from the
// same walks. Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
type walk struct {
	chain   *algoviz.Graph
	rates   []float64
	prng    *algoviz.Prng
	t       *algoviz.Tracer
	n       int
	columns []string
	table   *algoviz.Grid
	chart   *algoviz.Plot
	value   [][]float64
}

// rateLabel writes a learning rate as at most two decimals, e.g. 0.1 or 0.05.
func rateLabel(rate float64) string {
	hundredths := int(rate*100.0 + 0.5)
	whole := hundredths / 100
	fraction := hundredths % 100
	if fraction%10 == 0 {
		return strconv.Itoa(whole) + "." + strconv.Itoa(fraction/10)
	}
	return strconv.Itoa(whole) + "." + fmt.Sprintf("%02d", fraction)
}

func newWalk(chain *algoviz.Graph, rates []float64, prng *algoviz.Prng, t *algoviz.Tracer) *walk {
	w := &walk{chain: chain, rates: rates, prng: prng, t: t, n: chain.Size() - 2}
	n := w.n
	var labels []string
	for s := 1; s <= n; s++ {
		labels = append(labels, chain.Label(s))
	}
	for _, rate := range rates {
		w.columns = append(w.columns, "α = "+rateLabel(rate))
	}
	header := append([]string{"true"}, w.columns...)
	w.table = t.Table("values", labels, header)
	w.chart = t.Plot("error", w.columns, "episode", "mean error")
	// Every estimate starts at 0.5; the ends are worth nothing once reached.
	w.value = make([][]float64, len(rates))
	for k := range rates {
		w.value[k] = make([]float64, n+2)
		for s := 1; s <= n; s++ {
			w.value[k][s] = 0.5
		}
	}
	for s := 1; s <= n; s++ {
		w.table.SetReal(s-1, 0, w.trueValue(s))
		for k := range rates {
			w.table.SetReal(s-1, k+1, w.value[k][s])
		}
		chain.SetValue(s, w.value[0][s])
	}
	chain.LabelEdge(n, n+1, "+1")
	return w
}

// trueValue is the chance of leaving by the right end from state s: s / (n + 1).
func (w *walk) trueValue(s int) float64 {
	return float64(s) / float64(w.n+1)
}

// error is the mean distance of the estimates for rate k from the true values.
func (w *walk) error(k int) float64 {
	total := 0.0
	for s := 1; s <= w.n; s++ {
		total += math.Abs(w.value[k][s] - w.trueValue(s))
	}
	return total / float64(w.n)
}

// episode walks from the middle to an end, updating after every step. Returns the steps taken.
func (w *walk) episode() int {
	n, chain, t := w.n, w.chain, w.t
	s := (n + 1) / 2
	chain.MarkNode(s, "active")
	steps := 0
	for 0 < s && s <= n {
		step := w.prng.NextInt(2)
		after := s + 1
		if step == 0 {
			after = s - 1
		}
		chain.MarkNode(s, "idle")
		chain.MarkNode(after, "active")
		reward := 0.0
		if after == n+1 {
			reward = 1.0
		}
		for k := range w.rates {
			v := w.value[k]
			target := reward + v[after] // bootstrapped: the reward plus the estimate of where the walk went
			delta := target - v[s]
			t.Set("TD error, "+w.columns[k], delta)
			v[s] += w.rates[k] * delta
			w.table.SetReal(s-1, k+1, v[s])
		}
		chain.SetValue(s, w.value[0][s])
		s = after
		steps++
	}
	chain.MarkNode(s, "idle")
	for k := range w.rates {
		t.Set("TD error, "+w.columns[k], nil)
	}
	return steps
}

// learn runs the episodes. The first `shown` are recorded step by step, the rest only every
// `every` episodes, by what they changed.
func (w *walk) learn(episodes, shown, every int) {
	t := w.t
	onScreen := w.copy()
	for episode := 1; episode <= episodes; episode++ {
		if episode <= shown {
			t.Set("episode", episode)
			w.episode()
			w.plotErrors(episode)
			if episode == 1 {
				w.firstLesson()
			}
			if episode == shown && shown < episodes {
				t.Note("From here on the trace skips ahead, showing the estimates every " + strconv.Itoa(every) + " episodes")
				onScreen = w.copy()
				t.Pause() // the episodes run on, but their steps are not recorded
			}
		} else {
			w.episode()
			if episode%every == 0 || episode == episodes {
				t.Resume()
				t.Set("episode", episode)
				w.showChanges(onScreen)
				w.plotErrors(episode)
				onScreen = w.copy()
				t.Pause()
			}
		}
	}
	t.Resume()
}

func (w *walk) copy() [][]float64 {
	result := make([][]float64, len(w.value))
	for k := range w.value {
		result[k] = slices.Clone(w.value[k])
	}
	return result
}

// firstLesson says, after the first episode, which estimates moved, if only one did.
func (w *walk) firstLesson() {
	var changed []int
	for s := 1; s <= w.n; s++ {
		if w.value[0][s] != 0.5 {
			changed = append(changed, s)
		}
	}
	if len(changed) == 1 {
		w.t.Note("Only " + w.chain.Label(changed[0]) + " changed: with every estimate at 0.5 and no reward on the way, " +
			"the TD error is 0 until the walk reaches an end")
	}
}

func (w *walk) plotErrors(episode int) {
	for k := range w.rates {
		w.chart.Add(w.columns[k], float64(episode), w.error(k))
	}
}

// showChanges brings the table and the chain up to date, given the estimates they showed last.
func (w *walk) showChanges(onScreen [][]float64) {
	for s := 1; s <= w.n; s++ {
		for k := range w.rates {
			if w.value[k][s] != onScreen[k][s] {
				w.table.SetReal(s-1, k+1, w.value[k][s])
			}
		}
		if w.value[0][s] != onScreen[0][s] {
			w.chain.SetValue(s, w.value[0][s])
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Walker")
	chain := t.Graph("chain", input.Get("chain"))
	rates := input.Get("rates").Floats()
	w := newWalk(chain, rates, algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	w.learn(input.Get("episodes").Int(), input.Get("shown").Int(), input.Get("every").Int())
}
