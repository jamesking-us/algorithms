// Branch predictors: guess whether each conditional branch will be taken before it is known, and count
// the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
// the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
// its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).
package branchpredictor

import (
	"strconv"
	"strings"

	"algoviz"
)

const slots = 4 // entries in a table: a branch at address pc uses entry pc mod 4

const (
	oneBit  = 1 // rows of the predictors table; row 0 always says taken
	twoBit  = 2
	history = 3
)

var names = []string{"always taken", "one-bit", "two-bit", "history"}

const missesCol = slots // the column of wrong guesses

// step is one executed branch: its address and whether it was taken.
type step struct {
	pc    int
	taken bool
}

type predictors struct {
	table   *algoviz.Grid
	history int // the last two outcomes as a number: older outcome in the high bit, taken = 1
	misses  [4]int
}

func newPredictors(table *algoviz.Grid) *predictors {
	p := &predictors{table: table}
	for slot := 0; slot < slots; slot++ {
		table.Set(oneBit, slot, 0) // "not taken last time"
		table.Set(twoBit, slot, 1) // weakly not taken
		table.Set(history, slot, 1)
	}
	for row := 0; row < 4; row++ {
		table.Set(row, missesCol, 0)
	}
	return p
}

// branchTrace returns the branches a small program executes. Each round every branch runs once, in
// order. A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever; a branch
// with a percentage is taken at random that often.
func branchTrace(branches []algoviz.JSON, rounds int, prng *algoviz.Prng) []step {
	var trace []step
	for r := 0; r < rounds; r++ {
		for _, branch := range branches {
			var taken bool
			if branch.Has("pattern") {
				pattern := branch.Get("pattern").Str()
				taken = pattern[r%len(pattern)] == 'T'
			} else {
				taken = prng.NextInt(100) < branch.Get("percent").Int()
			}
			trace = append(trace, step{branch.Get("pc").Int(), taken})
		}
	}
	return trace
}

// counted returns a two-bit saturating counter after one more outcome: up for taken, down for not,
// staying within 0 to 3.
func counted(counter int, taken bool) int {
	if taken {
		return min(counter+1, 3)
	}
	return max(counter-1, 0)
}

func bit(taken bool) int {
	if taken {
		return 1
	}
	return 0
}

// branch lets every predictor guess the branch at pc, then learn the outcome. It returns the four
// guesses.
func (p *predictors) branch(pc int, taken bool) [4]bool {
	slot := pc % slots
	last := p.table.Get(oneBit, slot)
	counter := p.table.Get(twoBit, slot)
	byHistory := p.table.Get(history, p.history)
	guesses := [4]bool{true, last == 1, counter >= 2, byHistory >= 2}
	for row := 0; row < 4; row++ {
		if guesses[row] != taken {
			p.misses[row]++
			p.table.Set(row, missesCol, p.misses[row])
		}
	}
	if (last == 1) != taken {
		p.table.Set(oneBit, slot, bit(taken))
	}
	if counted(counter, taken) != counter {
		p.table.Set(twoBit, slot, counted(counter, taken))
	}
	if counted(byHistory, taken) != byHistory {
		p.table.Set(history, p.history, counted(byHistory, taken))
	}
	p.history = (p.history*2 + bit(taken)) % slots
	return guesses
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	trace := branchTrace(input.Get("branches").Items(), input.Get("rounds").Int(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
	var letters strings.Builder
	for _, s := range trace {
		if s.taken {
			letters.WriteByte('T')
		} else {
			letters.WriteByte('N')
		}
	}
	outcomes := t.Text("outcomes", letters.String())
	table := t.Table("predictors", names, []string{"0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"})
	chart := t.Plot("accuracy", names, "branches seen", "percent right")
	p := newPredictors(table)
	shown := -1
	for i := range trace {
		pc := trace[i].pc
		taken := trace[i].taken
		outcomes.Pointer("now", i)
		if pc != shown {
			shown = pc
			t.Set("branch", "address "+strconv.Itoa(pc)+", entry "+strconv.Itoa(pc%slots))
		}
		p.branch(pc, taken)
		for row := 0; row < 4; row++ {
			chart.Add(names[row], float64(i+1), 100.0*float64(i+1-p.misses[row])/float64(i+1))
		}
	}
	outcomes.Pointer("now", -1)
	var wrong []string
	for row := 0; row < 4; row++ {
		wrong = append(wrong, names[row]+" "+strconv.Itoa(p.misses[row]))
	}
	t.Note("Wrong guesses out of " + strconv.Itoa(len(trace)) + ": " + strings.Join(wrong, ", "))
}
