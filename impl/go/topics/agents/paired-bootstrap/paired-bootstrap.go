// Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
// To see how far that difference could be an accident of which tasks were in the set, draw a new set of
// the same size from the tasks, with replacement, many times, and recompute the difference each time. The
// spread of those differences gives a confidence interval, and the share of resamples in which the first
// system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
// system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
// a stated rule from the shared Prng.
package pairedbootstrap

import (
	"strconv"

	"algoviz"
)

const (
	bins     = 17 // bars of the histogram
	tasksCol = 0  // the columns of the outcomes table
	drawnCol = 1
	detailed = 4 // resamples shown one at a time
)

func bit(b bool) int {
	if b {
		return 1
	}
	return 0
}

// makeOutcomes is illustrative data, not measurements: every task has a difficulty from 0 to 99, and a
// system passes it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both
// systems meet the same difficulty, which is what makes their outcomes go together. It returns what each
// system did on each task: 1 where it passed, else 0.
func makeOutcomes(tasks, skillA, skillB, luck int, prng *algoviz.Prng) ([]int, []int) {
	a := make([]int, tasks)
	b := make([]int, tasks)
	for task := 0; task < tasks; task++ {
		difficulty := prng.NextInt(100)
		luckA := prng.NextInt(2*luck+1) - luck
		luckB := prng.NextInt(2*luck+1) - luck
		a[task] = bit(skillA+luckA > difficulty)
		b[task] = bit(skillB+luckB > difficulty)
	}
	return a, b
}

// countOutcomes is the four numbers the table shows. Paired, the tasks sorted by what the two systems did:
// both passed, only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B
// passed, B failed.
func countOutcomes(a, b []int, paired bool) []int {
	counts := make([]int, 4)
	for i := 0; i < len(a); i++ {
		if paired {
			counts[2*(1-a[i])+(1-b[i])]++
		} else {
			counts[1-a[i]]++
			counts[3-b[i]]++
		}
	}
	return counts
}

// resample draws as many tasks as there are, with replacement, and counts the outcomes among the draws, in
// the order of countOutcomes. Paired, both systems are scored on the same draws; unpaired, each gets draws
// of its own.
func resample(a, b []int, paired bool, prng *algoviz.Prng) []int {
	n := len(a)
	drawn := make([]int, 4)
	for draw := 0; draw < n; draw++ {
		i := prng.NextInt(n)
		if paired {
			drawn[2*(1-a[i])+(1-b[i])]++
		} else {
			j := prng.NextInt(n)
			drawn[1-a[i]]++
			drawn[3-b[j]]++
		}
	}
	return drawn
}

// difference is A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A"
// minus "only B".
func difference(counts []int, paired bool) int {
	if paired {
		return counts[1] - counts[2]
	}
	return counts[0] - counts[2]
}

// binOf is the bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
// Differences beyond the ends go in the end bars.
func binOf(value, low, width int) int {
	if value < low {
		return 0
	}
	return min((value-low)/width, bins-1)
}

// bootstrap resamples `resamples` times and summarises the differences: the bounds of the middle 95% of
// the differences, in how many resamples A was ahead, and in how many the two were level.
func bootstrap(a, b []int, paired bool, resamples, low, width int, prng *algoviz.Prng,
	bars *algoviz.Array, outcomes *algoviz.Grid, t *algoviz.Tracer) (int, int, int, int) {
	n := len(a)
	tally := make([]int, 2*n+1) // tally[d + n] counts the resamples with difference d
	heights := make([]int, bins)
	batch := max(resamples/10, 1)
	for r := 0; r < resamples; r++ {
		drawn := resample(a, b, paired, prng)
		d := difference(drawn, paired)
		tally[d+n]++
		heights[binOf(d, low, width)]++
		if r < detailed { // the first few, in full
			for row := 0; row < 4; row++ {
				outcomes.Set(row, drawnCol, drawn[row])
			}
			t.Set("difference in this resample", d)
		}
		if r < detailed || (r+1)%batch == 0 || r+1 == resamples {
			t.Set("resamples", r+1)
			for k := 0; k < bins; k++ {
				if heights[k] != bars.Peek(k) {
					bars.Set(k, heights[k])
				}
			}
		}
	}
	// The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
	skip := resamples * 25 / 1000
	lower := -n
	below := tally[0]
	for below <= skip {
		lower++
		below += tally[lower+n]
	}
	upper := n
	above := tally[2*n]
	for above <= skip {
		upper--
		above += tally[upper+n]
	}
	ahead := 0
	for d := 1; d <= n; d++ {
		ahead += tally[d+n]
	}
	return lower, upper, ahead, tally[n]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Counts towards the difference")
	t.Legend("pivot", "No difference")
	n := input.Get("tasks").Int()
	paired := input.Get("paired").Bool()
	resamples := input.Get("resamples").Int()
	low := input.Get("low").Int()
	width := input.Get("bin").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	a, b := makeOutcomes(n, input.Get("skill_a").Int(), input.Get("skill_b").Int(), input.Get("luck").Int(), prng)
	rows := []string{"A passes", "A fails", "B passes", "B fails"}
	if paired {
		rows = []string{"both pass", "only A", "only B", "both fail"}
	}
	outcomes := t.Table("outcomes", rows, []string{"tasks", "drawn"})
	counts := countOutcomes(a, b, paired)
	for row := 0; row < 4; row++ {
		outcomes.Set(row, tasksCol, counts[row])
	}
	if paired {
		outcomes.Mark(1, tasksCol, "active")
	} else {
		outcomes.Mark(0, tasksCol, "active")
	}
	outcomes.Mark(2, tasksCol, "active")
	observed := difference(counts, paired)
	t.Set("observed difference", observed)
	bars := t.Array("differences", make([]int, bins))
	bars.Mark(binOf(0, low, width), "pivot")
	tasksWide := " tasks"
	if width == 1 {
		tasksWide = " task"
	}
	t.Note("Each bar counts the resamples whose difference falls in a range " + strconv.Itoa(width) + tasksWide +
		" wide. Bar 0 starts at " + strconv.Itoa(low) + ", and the marked bar holds a difference of zero")
	lower, upper, ahead, level := bootstrap(a, b, paired, resamples, low, width, prng, bars, outcomes, t)
	bars.Range("95%", binOf(lower, low, width), binOf(upper, low, width))
	t.Set("interval", strconv.Itoa(lower)+" to "+strconv.Itoa(upper))
	t.Set("A ahead", ahead)
	passesA := counts[0]
	passesB := counts[2]
	if paired {
		passesA = counts[0] + counts[1]
		passesB = counts[0] + counts[2]
	}
	verdict := "the interval excludes 0, so the difference is unlikely to be an accident of the task set"
	if lower <= 0 && 0 <= upper {
		verdict = "the interval includes 0, so this eval cannot tell the two apart"
	}
	kind := " unpaired"
	if paired {
		kind = " paired"
	}
	t.Note("A passes " + strconv.Itoa(passesA) + " of " + strconv.Itoa(n) + " tasks and B " + strconv.Itoa(passesB) +
		": " + strconv.Itoa(observed) + " apart. In " + strconv.Itoa(ahead) + " of " + strconv.Itoa(resamples) + kind +
		" resamples A is ahead (" + strconv.Itoa(level) + " level), and 95% of the differences lie from " +
		strconv.Itoa(lower) + " to " + strconv.Itoa(upper) + " tasks: " + verdict)
}
