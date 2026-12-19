// Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//
// Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
// the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
// rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
// state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
// moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
// probability of the observations can only go up from one round to the next.
package baumwelch

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// model keeps start[s], transition[r][s] and emission[s][o] in one table: one row per state.
type model struct {
	table *algoviz.Grid
	n, m  int
}

func (md model) start(s int) float64         { return md.table.RealValue(s, 0) }
func (md model) transition(r, s int) float64 { return md.table.RealValue(r, 1+s) }
func (md model) emission(s, o int) float64   { return md.table.RealValue(s, 1+md.n+o) }

// forward fills alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations).
func forward(md model, alpha *algoviz.Grid, observations []int) float64 {
	for s := 0; s < md.n; s++ {
		alpha.SetReal(s, 0, md.start(s)*md.emission(s, observations[0]))
	}
	for t := 1; t < len(observations); t++ {
		for s := 0; s < md.n; s++ {
			total := 0.0
			for r := 0; r < md.n; r++ {
				total += alpha.RealValue(r, t-1) * md.transition(r, s)
			}
			alpha.SetReal(s, t, total*md.emission(s, observations[t]))
		}
	}
	likelihood := 0.0
	for s := 0; s < md.n; s++ {
		likelihood += alpha.RealValue(s, len(observations)-1)
	}
	return likelihood
}

// backward fills beta[s][t] = P(o_t+1 .. o_T-1 | state s at t).
func backward(md model, beta *algoviz.Grid, observations []int) {
	last := len(observations) - 1
	for s := 0; s < md.n; s++ {
		beta.SetReal(s, last, 1.0)
	}
	for t := last - 1; t >= 0; t-- {
		for s := 0; s < md.n; s++ {
			total := 0.0
			for r := 0; r < md.n; r++ {
				total += md.transition(s, r) * md.emission(r, observations[t+1]) * beta.RealValue(r, t+1)
			}
			beta.SetReal(s, t, total)
		}
	}
}

// expectedCounts fills the counts table, laid out like the model: expected starts, moves and emissions of each state.
func expectedCounts(md model, alpha, beta, counts *algoviz.Grid, observations []int, likelihood float64) {
	n := md.n
	for s := 0; s < n; s++ {
		counts.SetReal(s, 0, alpha.RealValue(s, 0)*beta.RealValue(s, 0)/likelihood)
	}
	for r := 0; r < n; r++ {
		for s := 0; s < n; s++ {
			total := 0.0 // expected number of moves r -> s: the sum over t of xi_t(r, s)
			for t := 0; t < len(observations)-1; t++ {
				total += alpha.RealValue(r, t) * md.transition(r, s) * md.emission(s, observations[t+1]) *
					beta.RealValue(s, t+1)
			}
			counts.SetReal(r, 1+s, total/likelihood)
		}
	}
	for s := 0; s < n; s++ {
		for o := 0; o < md.m; o++ {
			total := 0.0 // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
			for t := range observations {
				if observations[t] == o {
					total += alpha.RealValue(s, t) * beta.RealValue(s, t)
				}
			}
			counts.SetReal(s, 1+n+o, total/likelihood)
		}
	}
}

// reEstimate turns each part of each row of the model into the matching counts divided by their total.
func reEstimate(md model, counts *algoviz.Grid) {
	n := md.n
	starts := 0.0
	for s := 0; s < n; s++ {
		starts += counts.RealValue(s, 0)
	}
	for s := 0; s < n; s++ {
		md.table.SetReal(s, 0, counts.RealValue(s, 0)/starts)
	}
	parts := [][2]int{{1, 1 + n}, {1 + n, 1 + n + md.m}}
	for _, part := range parts {
		for s := 0; s < n; s++ {
			total := 0.0
			for c := part[0]; c < part[1]; c++ {
				total += counts.RealValue(s, c)
			}
			if total == 0.0 {
				continue // the state is never visited: keep its old probabilities
			}
			for c := part[0]; c < part[1]; c++ {
				md.table.SetReal(s, c, counts.RealValue(s, c)/total)
			}
		}
	}
}

// train runs the rounds; shows the first shown in full and only the log-likelihood of the others.
func train(md model, alpha, beta, counts *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer,
	observations []int, rounds, shown int) float64 {
	var logLikelihood float64
	for round := 1; round <= rounds; round++ {
		if round > shown {
			t.Pause()
		}
		likelihood := forward(md, alpha, observations)
		logLikelihood = fmath.Log(likelihood)
		t.Resume()
		chart.Add("log-likelihood", float64(round-1), logLikelihood)
		t.Set("log-likelihood", logLikelihood)
		if round > shown {
			t.Pause()
		}
		backward(md, beta, observations)
		expectedCounts(md, alpha, beta, counts, observations, likelihood)
		reEstimate(md, counts)
		t.Resume()
		t.Set("round", round)
		if round == shown && rounds > shown {
			t.Note("Skipping ahead: from here on only the log-likelihood is shown")
		}
	}
	for r := 0; r < md.n; r++ { // the model as it ends up, after the rounds that were not shown
		for c := 0; c < md.table.Cols(); c++ {
			md.table.SetReal(r, c, md.table.RealValue(r, c))
		}
	}
	logLikelihood = fmath.Log(forward(md, alpha, observations))
	chart.Add("log-likelihood", float64(rounds), logLikelihood)
	t.Set("log-likelihood", logLikelihood)
	return logLikelihood
}

func quoted(names []string) string {
	var out []string
	for _, name := range names {
		out = append(out, "\""+name+"\"")
	}
	return "[" + strings.Join(out, ", ") + "]"
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	states := input.Get("states").Strs()
	symbols := input.Get("symbols").Strs()
	observations := input.Get("observations").Ints()
	n := len(states)
	var rows []string
	columns := []string{"start"}
	for s := 0; s < n; s++ {
		rows = append(rows, states[s])
		columns = append(columns, "to "+states[s][:1])
	}
	for _, symbol := range symbols {
		columns = append(columns, "shows "+symbol)
	}
	var values []string
	for s := 0; s < n; s++ {
		row := []string{number(input.Get("start").At(s).Float())}
		for _, p := range input.Get("transition").At(s).Floats() {
			row = append(row, number(p))
		}
		for _, p := range input.Get("emission").At(s).Floats() {
			row = append(row, number(p))
		}
		values = append(values, "["+strings.Join(row, ", ")+"]")
	}
	var seen []string
	var steps []string
	for _, o := range observations {
		seen = append(seen, symbols[o])
		steps = append(steps, symbols[o][:1])
	}
	t.Set("observations", strings.Join(seen, " "))
	table := t.Grid("model", algoviz.MustParseJSON("{\"values\": ["+strings.Join(values, ", ")+"], \"row_labels\": "+
		quoted(rows)+", \"col_labels\": "+quoted(columns)+"}"))
	alpha := t.Table("forward", rows, steps)
	beta := t.Table("backward", rows, steps)
	counts := t.Table("expected counts", rows, columns)
	chart := t.Plot("training", []string{"log-likelihood"}, "round", "log P(observations)")
	train(model{table, n, len(symbols)}, alpha, beta, counts, chart, t, observations, input.Get("rounds").Int(),
		input.Get("shown").Int())
}
