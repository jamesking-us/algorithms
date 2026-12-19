// pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
// attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
// all of them passed. As k grows the first can only climb and the second can only fall.
package passatk

import (
	"strconv"

	"algoviz"
)

// noisyAttempts is a stand-in for running an agent: attempt j at task i passes with probability rates[i]
// percent. Fill the grid, one row per task, and return the outcomes.
func noisyAttempts(rates []int, attempts int, prng *algoviz.Prng, grid *algoviz.Grid) [][]bool {
	outcomes := make([][]bool, len(rates))
	for task := 0; task < len(rates); task++ {
		outcomes[task] = make([]bool, attempts)
		for attempt := 0; attempt < attempts; attempt++ {
			passed := prng.NextInt(100) < rates[task]
			if passed {
				grid.Set(task, attempt, 1)
				grid.Mark(task, attempt, "done")
			} else {
				grid.Set(task, attempt, 0)
				grid.Mark(task, attempt, "rejected")
			}
			outcomes[task][attempt] = passed
		}
	}
	return outcomes
}

// passCurves counts, for k = 1 .. the number of attempts, the tasks with at least one pass among their
// first k attempts, and the tasks whose first k attempts all passed. Return the two lists of counts.
func passCurves(grid *algoviz.Grid, t *algoviz.Tracer) ([]int, []int) {
	tasks := grid.Rows()
	attempts := grid.Cols()
	var columns []string
	for k := 1; k <= attempts; k++ {
		columns = append(columns, "k="+strconv.Itoa(k))
	}
	byK := t.Table("tasks counted", []string{"pass@k", "pass^k"}, columns)
	chart := t.Plot("share of tasks", []string{"pass@k", "pass^k"}, "k", "share of tasks")
	anyPassed := make([]bool, tasks) // so far, over attempts 1..k
	allPassed := make([]bool, tasks)
	for i := range allPassed {
		allPassed[i] = true
	}
	atLeastOne := make([]int, attempts)
	everyTime := make([]int, attempts)
	for k := 1; k <= attempts; k++ {
		t.Set("k", k)
		some := 0
		every := 0
		for task := 0; task < tasks; task++ {
			passed := grid.Get(task, k-1) == 1
			anyPassed[task] = anyPassed[task] || passed
			allPassed[task] = allPassed[task] && passed
			if anyPassed[task] {
				some++
			}
			if allPassed[task] {
				every++
			}
		}
		byK.Set(0, k-1, some)
		byK.Set(1, k-1, every)
		chart.Add("pass@k", float64(k), float64(some)/float64(tasks))
		chart.Add("pass^k", float64(k), float64(every)/float64(tasks))
		atLeastOne[k-1] = some
		everyTime[k-1] = every
	}
	return atLeastOne, everyTime
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Pass")
	t.Legend("rejected", "Fail")
	rates := input.Get("rates").Ints()
	attempts := input.Get("attempts").Int()
	tasks := len(rates)
	var rows, columns []string
	for i := 1; i <= tasks; i++ {
		rows = append(rows, "task "+strconv.Itoa(i))
	}
	for j := 1; j <= attempts; j++ {
		columns = append(columns, strconv.Itoa(j))
	}
	grid := t.Table("attempts", rows, columns)
	noisyAttempts(rates, attempts, algoviz.NewPrng(uint64(input.Get("seed").Int())), grid)
	atLeastOne, everyTime := passCurves(grid, t)
	t.Note("With one attempt " + strconv.Itoa(atLeastOne[0]) + " of " + strconv.Itoa(tasks) + " tasks pass. With " +
		strconv.Itoa(attempts) + " attempts, " + strconv.Itoa(atLeastOne[attempts-1]) + " pass at least once (pass@" +
		strconv.Itoa(attempts) + ") and " + strconv.Itoa(everyTime[attempts-1]) + " pass every time (pass^" +
		strconv.Itoa(attempts) + ")")
}
