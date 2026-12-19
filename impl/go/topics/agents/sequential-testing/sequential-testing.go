// Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
// test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
// between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
// down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
// rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
// task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
// rule from the shared Prng.
package sequentialtesting

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	onlyA = 1 // rows of the outcomes table, between "both pass" and "both fail"
	onlyB = 2

	better    = 1 // how a test ends
	noBetter  = -1
	undecided = 0

	peeking    = 0 // the rows of the table of experiments
	once       = 1
	sequential = 2

	fixedCap = 600 // the largest fixed-size test searched for
)

func bit(b bool) int {
	if b {
		return 1
	}
	return 0
}

// runTask is illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system
// passes it when its skill, moved up or down by as much as `luck`, is above the difficulty. It returns what
// the two systems did on the task: 1 for a pass, else 0.
func runTask(skillA, skillB, luck int, prng *algoviz.Prng) (int, int) {
	difficulty := prng.NextInt(100)
	luckA := prng.NextInt(2*luck+1) - luck
	luckB := prng.NextInt(2*luck+1) - luck
	return bit(skillA+luckA > difficulty), bit(skillB+luckB > difficulty)
}

// upperTail is the chance of k or more successes in n tries that each succeed with chance p: the sum of the
// binomial terms from n down to k, each made from the one above it.
func upperTail(n, k int, p float64) float64 {
	term := 1.0
	for i := 0; i < n; i++ {
		term *= p // p^n, the chance that every try succeeds
	}
	total := 0.0
	for j := n; j >= k; j-- {
		total += term
		term = term * float64(j) / float64(n-j+1) * (1.0 - p) / p
	}
	return total
}

// fixedSize is the smallest number of disagreements at which a test planned in advance has the same two
// error rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
// reaches with probability at most alpha, and it must then catch a real margin with probability at
// least 1 - beta. Returns 0 if none up to fixedCap does.
func fixedSize(p1, alpha, beta float64) int {
	for n := 1; n <= fixedCap; n++ {
		// Walk c down from n while the chance of c or more wins by luck stays within alpha.
		nullTerm := 1.0
		realTerm := 1.0
		for i := 0; i < n; i++ {
			nullTerm *= 0.5
			realTerm *= p1
		}
		nullTail := 0.0
		power := 0.0
		c := n
		for c >= 0 && nullTail+nullTerm <= alpha {
			nullTail += nullTerm
			power += realTerm
			nullTerm = nullTerm * float64(c) / float64(n-c+1)
			realTerm = realTerm * float64(c) / float64(n-c+1) * (1.0 - p1) / p1
			c--
		}
		if power >= 1.0-beta {
			return n
		}
	}
	return 0
}

// sprt is Wald's test between "B wins half the disagreements" and "B wins p1 of them".
type sprt struct {
	win    float64 // what a disagreement B wins adds to the ratio
	loss   float64 // what one A wins adds: a negative number
	accept float64 // at or above this: B is better
	reject float64 // at or below this: B is no better
	ratio  float64
}

func newSprt(p1, alpha, beta float64) *sprt {
	return &sprt{
		win:    fmath.Log(p1 / 0.5),
		loss:   fmath.Log((1.0 - p1) / 0.5),
		accept: fmath.Log((1.0 - beta) / alpha),
		reject: fmath.Log(beta / (1.0 - alpha)),
	}
}

// update takes in one task and says whether the test has ended.
func (s *sprt) update(a, b int) int {
	if b > a {
		s.ratio += s.win
	} else if a > b {
		s.ratio += s.loss
	}
	if s.ratio >= s.accept {
		return better
	}
	if s.ratio <= s.reject {
		return noBetter
	}
	return undecided
}

// thousandths is a probability to three decimal places, written the same way in every language.
func thousandths(value float64) string {
	shown := int(value*1000.0 + 0.5)
	digits := strconv.Itoa(shown % 1000)
	for len(digits) < 3 {
		digits = "0" + digits
	}
	return strconv.Itoa(shown/1000) + "." + digits
}

// sequentialTest runs tasks until the ratio crosses a boundary or the limit is reached. It returns how the
// test ended, the tasks it used, and how many disagreements went to A and to B.
func sequentialTest(s *sprt, limit, skillA, skillB, luck int, prng *algoviz.Prng,
	outcomes *algoviz.Grid, chart *algoviz.Plot) (int, int, int, int) {
	counts := make([]int, 4)
	verdict := undecided
	tasks := 0
	for tasks < limit && verdict == undecided {
		a, b := runTask(skillA, skillB, luck, prng)
		tasks++
		row := 2*(1-a) + (1 - b)
		counts[row]++
		outcomes.Set(row, 0, counts[row])
		verdict = s.update(a, b)
		chart.Add("evidence", float64(tasks), s.ratio)
	}
	return verdict, tasks, counts[onlyA], counts[onlyB]
}

func percentOf(input algoviz.JSON, key string) float64 {
	return float64(input.Get(key).Int()) / 100.0
}

func showSequential(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "A disagreement: counts as evidence")
	alpha := percentOf(input, "alpha")
	beta := percentOf(input, "beta")
	p1 := percentOf(input, "margin")
	limit := input.Get("limit").Int()
	s := newSprt(p1, alpha, beta)
	outcomes := t.Table("outcomes", []string{"both pass", "only A", "only B", "both fail"}, []string{"tasks"})
	outcomes.Mark(onlyA, 0, "active")
	outcomes.Mark(onlyB, 0, "active")
	chart := t.Plot("log likelihood ratio", []string{"evidence", "B is better", "B is no better"}, "task",
		"log likelihood ratio")
	chart.Add("B is better", 0, s.accept)
	chart.Add("B is better", float64(limit), s.accept)
	chart.Add("B is no better", 0, s.reject)
	chart.Add("B is no better", float64(limit), s.reject)
	chart.Add("evidence", 0, 0.0)
	planned := fixedSize(p1, alpha, beta)
	if planned > 0 {
		t.Set("a fixed-size test needs (disagreements)", planned)
	} else {
		t.Set("a fixed-size test needs (disagreements)", "more than "+strconv.Itoa(fixedCap))
	}
	t.Note("Each task only B passes moves the evidence up, each task only A passes moves it down further, and " +
		"a task both pass or both fail leaves it where it is. The test stops at the first line it reaches")
	verdict, tasks, winsA, winsB := sequentialTest(s, limit, input.Get("skill_a").Int(), input.Get("skill_b").Int(),
		input.Get("luck").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())), outcomes, chart)
	t.Set("tasks used", tasks)
	t.Set("disagreements used", winsA+winsB)
	split := strconv.Itoa(winsB) + " of the " + strconv.Itoa(winsA+winsB) + " disagreements went to B"
	switch verdict {
	case better:
		t.Set("verdict", "B is better")
		t.Note("After " + strconv.Itoa(tasks) + " tasks " + split +
			" and the evidence crosses the upper line: stop and call B better")
	case noBetter:
		t.Set("verdict", "B is no better")
		t.Note("After " + strconv.Itoa(tasks) + " tasks " + split +
			" and the evidence crosses the lower line: stop and call B no better")
	default:
		t.Set("verdict", "undecided")
		t.Note("The limit of " + strconv.Itoa(limit) + " tasks is reached with the evidence still between the lines: " +
			split + ", too close to either claim to settle it")
	}
}

// oneExperiment is one experiment of `limit` tasks. With a chart, the p-value is drawn after every
// disagreement. It returns the experiment read three ways: the task at which a peeker stops (0 if never),
// whether one test at the end calls B better, whether the sequential test does, and the p-value at the end.
func oneExperiment(limit, skillA, skillB, luck int, p1, alpha, beta float64, prng *algoviz.Prng,
	chart *algoviz.Plot) (int, bool, bool, float64) {
	s := newSprt(p1, alpha, beta)
	seq := undecided
	winsA := 0
	winsB := 0
	stoppedAt := 0
	pValue := 1.0
	for task := 1; task <= limit; task++ {
		a, b := runTask(skillA, skillB, luck, prng)
		if seq == undecided {
			seq = s.update(a, b)
		}
		if a == b {
			continue
		}
		if b > a {
			winsB++
		} else {
			winsA++
		}
		// The ordinary test: how often would chance alone give B this many of the disagreements?
		pValue = upperTail(winsA+winsB, winsB, 0.5)
		if chart != nil {
			chart.Add("p-value", float64(task), pValue)
		}
		if stoppedAt == 0 && pValue < alpha {
			stoppedAt = task
		}
	}
	return stoppedAt, pValue < alpha, seq == better, pValue
}

func showPeeking(input algoviz.JSON, t *algoviz.Tracer) {
	alpha := percentOf(input, "alpha")
	beta := percentOf(input, "beta")
	p1 := percentOf(input, "margin")
	limit := input.Get("limit").Int()
	experiments := input.Get("experiments").Int()
	skillA := input.Get("skill_a").Int()
	skillB := input.Get("skill_b").Int()
	luck := input.Get("luck").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	first := t.Plot("p-value in experiment 1", []string{"p-value", "threshold"}, "task", "p-value")
	first.Add("threshold", 0, alpha)
	first.Add("threshold", float64(limit), alpha)
	declared := t.Table("experiments that call B better",
		[]string{"peek after every task", "one test at the end", "sequential test"}, []string{"count", "percent"})
	rate := t.Plot("called better (percent of experiments)", []string{"peeking", "one test", "sequential"},
		"experiments", "percent")
	counts := make([]int, 3)
	shown := []int{-1, -1, -1}
	batch := max(experiments/15, 1)
	for e := 1; e <= experiments; e++ {
		var chart *algoviz.Plot
		if e == 1 {
			chart = first
		}
		stoppedAt, atEnd, bySequential, pValue := oneExperiment(limit, skillA, skillB, luck, p1, alpha, beta, prng, chart)
		if e == 1 && stoppedAt > 0 {
			t.Note("Experiment 1: after task " + strconv.Itoa(stoppedAt) + " the p-value is below " + thousandths(alpha) +
				". Someone who checks after every task stops here and reports that B is better. Left to run, " +
				"the same experiment ends with p = " + thousandths(pValue))
		} else if e == 1 {
			t.Note("Experiment 1: the p-value never drops below " + thousandths(alpha) +
				", so checking after every task changes nothing this time. It ends with p = " + thousandths(pValue))
		}
		if stoppedAt > 0 {
			counts[peeking]++
		}
		if atEnd {
			counts[once]++
		}
		if bySequential {
			counts[sequential]++
		}
		if e == 1 || e%batch == 0 || e == experiments {
			t.Set("experiments", e)
			for row := 0; row < 3; row++ {
				if counts[row] != shown[row] {
					declared.Set(row, 0, counts[row])
					shown[row] = counts[row]
				}
			}
			rate.Add("peeking", float64(e), 100.0*float64(counts[peeking])/float64(e))
			rate.Add("one test", float64(e), 100.0*float64(counts[once])/float64(e))
			rate.Add("sequential", float64(e), 100.0*float64(counts[sequential])/float64(e))
		}
	}
	for row := 0; row < 3; row++ {
		declared.Set(row, 1, (200*counts[row]+experiments)/(2*experiments))
	}
	verdict := "The two systems really differ here, so these are not all false alarms"
	if skillA == skillB {
		verdict = "The two systems are the same, so every one of those is a false alarm"
	}
	t.Note("Of " + strconv.Itoa(experiments) + " experiments, checking after every task calls B better in " +
		strconv.Itoa(counts[peeking]) + ", one test at the end in " + strconv.Itoa(counts[once]) +
		" and the sequential test in " + strconv.Itoa(counts[sequential]) + ". " + verdict)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Get("mode").Str() == "peeking" {
		showPeeking(input, t)
	} else {
		showSequential(input, t)
	}
}
