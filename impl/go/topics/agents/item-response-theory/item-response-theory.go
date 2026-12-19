// Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
// difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
// Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
// matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
// different tasks can be compared. The matrix is invented; the fit is real.
package itemresponsetheory

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const (
	notRun   = -1 // a cell of the matrix for a task the system was not given
	rate     = 0.2
	epochs   = 400
	limit    = 5.0 // abilities and difficulties are kept within -limit..limit
	surprise = 0.8 // a result is surprising when the model gave it less than 1 - surprise
)

var shownEpochs = []int{1, 2, 5, 10, 20, 50, 100, 200, 400} // epochs after which the table is brought up to date

// decimal is the number to two decimal places, written the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
	text := strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths%100/10) + strconv.Itoa(hundredths%10)
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

func clamp(value float64) float64 {
	if value > limit {
		return limit
	}
	if value < -limit {
		return -limit
	}
	return value
}

// logLikelihood is the log of the probability the model gives to the whole matrix: the sum, over every
// result, of the log of the probability it gave to what happened.
func logLikelihood(results [][]int, ability, difficulty []float64) float64 {
	total := 0.0
	for s := 0; s < len(ability); s++ {
		for k := 0; k < len(difficulty); k++ {
			if results[s][k] == notRun {
				continue
			}
			z := ability[s] - difficulty[k]
			margin := -z
			if results[s][k] == 1 {
				margin = z
			}
			total -= fmath.Log(1.0 + fmath.Exp(-margin))
		}
	}
	return total
}

// step is one step of gradient ascent. The slope of the log likelihood in an ability is the system's
// passes minus the passes the model expected of it; in a difficulty it is the same for the task
// with the sign turned round.
func step(results [][]int, ability, difficulty []float64) {
	slopeAbility := make([]float64, len(ability))
	slopeDifficulty := make([]float64, len(difficulty))
	for s := 0; s < len(ability); s++ {
		for k := 0; k < len(difficulty); k++ {
			if results[s][k] == notRun {
				continue
			}
			errorTerm := float64(results[s][k]) - fmath.Sigmoid(ability[s]-difficulty[k])
			slopeAbility[s] += errorTerm
			slopeDifficulty[k] -= errorTerm
		}
	}
	for s := 0; s < len(ability); s++ {
		ability[s] = clamp(ability[s] + rate*slopeAbility[s])
	}
	for k := 0; k < len(difficulty); k++ {
		difficulty[k] = clamp(difficulty[k] + rate*slopeDifficulty[k])
	}
}

// fit fits abilities and difficulties, both starting at zero.
func fit(results [][]int, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) ([]float64, []float64) {
	systems := len(results)
	tasks := len(results[0])
	ability := make([]float64, systems)
	difficulty := make([]float64, tasks)
	chart.Add("log likelihood", 0, logLikelihood(results, ability, difficulty))
	shown := 0
	for epoch := 1; epoch <= epochs; epoch++ {
		step(results, ability, difficulty)
		if epoch <= 10 || epoch%20 == 0 {
			chart.Add("log likelihood", float64(epoch), logLikelihood(results, ability, difficulty))
		}
		if shown < len(shownEpochs) && epoch == shownEpochs[shown] {
			shown++
			t.Set("epoch", epoch)
			for s := 0; s < systems; s++ {
				table.SetReal(s, tasks+1, rounded(ability[s]))
			}
			for k := 0; k < tasks; k++ {
				table.SetReal(systems, k, rounded(difficulty[k]))
			}
		}
	}
	return ability, difficulty
}

// rounded is the value to two decimal places, for a cell.
func rounded(value float64) float64 {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
	if value < 0.0 {
		return float64(-hundredths) / 100.0
	}
	return float64(hundredths) / 100.0
}

// misfit is how badly task k fits: the squared surprises of its results, divided by what the model expects
// them to add up to. About 1 is what the model predicts; well above it means the task's results go
// against the order the other tasks agree on.
func misfit(results [][]int, ability, difficulty []float64, k int) float64 {
	total := 0.0
	expected := 0.0
	for s := 0; s < len(ability); s++ {
		if results[s][k] == notRun {
			continue
		}
		p := fmath.Sigmoid(ability[s] - difficulty[k])
		total += (float64(results[s][k]) - p) * (float64(results[s][k]) - p)
		expected += p * (1.0 - p)
	}
	if expected > 0.0 {
		return total / expected
	}
	return 0.0
}

// descending is positions in order of value, largest first; of two equal ones the earlier position first.
func descending(values []float64) []int {
	var order []int
	for i := 0; i < len(values); i++ {
		place := len(order)
		for place > 0 && values[order[place-1]] < values[i] {
			place--
		}
		order = slices.Insert(order, place, i)
	}
	return order
}

// readMatrix reads the rows: '1' is a pass, '0' a fail and '.' a task the system was not given.
func readMatrix(rows []string) [][]int {
	results := make([][]int, len(rows))
	for s, row := range rows {
		results[s] = make([]int, len(row))
		for k := 0; k < len(row); k++ {
			switch row[k] {
			case '1':
				results[s][k] = 1
			case '0':
				results[s][k] = 0
			default:
				results[s][k] = notRun
			}
		}
	}
	return results
}

// cells is the matrix as the rows of a table, as JSON, in the given order, with a spare column for the
// abilities and a spare row for the difficulties.
func cells(results [][]int, systemOrder, taskOrder []int) []string {
	var rows []string
	for _, s := range systemOrder {
		var row []string
		for _, k := range taskOrder {
			if results[s][k] == notRun {
				row = append(row, "null")
			} else {
				row = append(row, strconv.Itoa(results[s][k]))
			}
		}
		row = append(row, "null", "null")
		rows = append(rows, "["+strings.Join(row, ", ")+"]")
	}
	rows = append(rows, emptyRow(len(taskOrder)+2))
	return rows
}

func emptyRow(cols int) string {
	var row []string
	for c := 0; c < cols; c++ {
		row = append(row, "null")
	}
	return "[" + strings.Join(row, ", ") + "]"
}

// spec is the table described by rows of cells and the two sets of labels.
func spec(rows, rowLabels, colLabels []string) algoviz.JSON {
	var quotedRows []string
	for _, label := range rowLabels {
		quotedRows = append(quotedRows, "\""+label+"\"")
	}
	var quotedCols []string
	for _, label := range colLabels {
		quotedCols = append(quotedCols, "\""+label+"\"")
	}
	return algoviz.MustParseJSON("{\"values\": [" + strings.Join(rows, ", ") + "], \"row_labels\": [" +
		strings.Join(quotedRows, ", ") + "], \"col_labels\": [" + strings.Join(quotedCols, ", ") + "]}")
}

func inOrder(count int) []int {
	var order []int
	for i := 0; i < count; i++ {
		order = append(order, i)
	}
	return order
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Pass")
	t.Legend("target", "Surprising result")
	t.Legend("frontier", "Stopped at the limit")
	t.Legend("pivot", "Fits badly")
	names := input.Get("systems").Strs()
	results := readMatrix(input.Get("matrix").Strs())
	systems := len(results)
	tasks := len(results[0])
	var taskNames []string
	for k := 0; k < tasks; k++ {
		taskNames = append(taskNames, "t"+strconv.Itoa(k+1))
	}
	rowLabels := append(slices.Clone(names), "difficulty")
	colLabels := append(slices.Clone(taskNames), "passed", "ability")
	table := t.Grid("results", spec(cells(results, inOrder(systems), inOrder(tasks)), rowLabels, colLabels))
	passed := make([]int, systems)
	given := make([]int, systems)
	for s := 0; s < systems; s++ {
		for k := 0; k < tasks; k++ {
			if results[s][k] != notRun {
				given[s]++
				passed[s] += results[s][k]
			}
		}
		table.SetText(s, tasks, strconv.Itoa(passed[s])+"/"+strconv.Itoa(given[s]))
	}
	chart := t.Plot("log likelihood", []string{"log likelihood"}, "epoch", "log likelihood")
	ability, difficulty := fit(results, table, chart, t)

	// The same matrix, strongest system at the top and easiest task on the left.
	systemOrder := descending(ability)
	ease := make([]float64, tasks)
	for k := 0; k < tasks; k++ {
		ease[k] = -difficulty[k]
	}
	taskOrder := descending(ease)
	values := cells(results, systemOrder, taskOrder)
	values = append(values, emptyRow(tasks+2))
	var sortedRows []string
	for _, s := range systemOrder {
		sortedRows = append(sortedRows, names[s])
	}
	sortedRows = append(sortedRows, "difficulty", "misfit")
	var sortedCols []string
	for _, k := range taskOrder {
		sortedCols = append(sortedCols, taskNames[k])
	}
	sortedCols = append(sortedCols, "passed", "ability")
	ordered := t.Grid("sorted", spec(values, sortedRows, sortedCols))
	var stopped []string
	for r := 0; r < systems; r++ {
		s := systemOrder[r]
		ordered.SetText(r, tasks, strconv.Itoa(passed[s])+"/"+strconv.Itoa(given[s]))
		ordered.SetReal(r, tasks+1, rounded(ability[s]))
		if ability[s] >= limit || ability[s] <= -limit {
			ordered.Mark(r, tasks+1, "frontier")
			stopped = append(stopped, names[s])
		}
		for c := 0; c < tasks; c++ {
			k := taskOrder[c]
			if results[s][k] == notRun {
				continue
			}
			p := fmath.Sigmoid(ability[s] - difficulty[k])
			if (results[s][k] == 1 && p < 1.0-surprise) || (results[s][k] == 0 && p > surprise) {
				ordered.Mark(r, c, "target")
			} else if results[s][k] == 1 {
				ordered.Mark(r, c, "done")
			}
		}
	}
	worst := -1 // the column of the task that fits worst
	worstFit := 0.0
	for c := 0; c < tasks; c++ {
		k := taskOrder[c]
		ordered.SetReal(systems, c, rounded(difficulty[k]))
		if difficulty[k] >= limit || difficulty[k] <= -limit {
			ordered.Mark(systems, c, "frontier")
			stopped = append(stopped, taskNames[k])
		}
		fitK := misfit(results, ability, difficulty, k)
		ordered.SetReal(systems+1, c, rounded(fitK))
		if fitK > worstFit {
			worst = c
			worstFit = fitK
		}
	}
	t.Set("log likelihood", rounded(logLikelihood(results, ability, difficulty)))
	if len(stopped) > 0 {
		t.Note("No finite value fits " + strings.Join(stopped, ", ") +
			": every result there is the same, so the likelihood keeps rising as the estimate runs off, and " +
			"the fit stops it at the limit of " + decimal(limit))
	}
	if worstFit > 2.0 {
		ordered.Mark(systems+1, worst, "pivot")
		t.Note(taskNames[taskOrder[worst]] + " fits badly (misfit " + decimal(worstFit) +
			"): its passes and fails run against the order the other tasks agree on, which is what a wrong " +
			"answer key or a broken grader looks like")
	}
	// Two systems with the same raw score that the model ranks furthest apart.
	first := -1
	second := -1
	gap := 0.5
	for a := 0; a < systems; a++ {
		for b := 0; b < systems; b++ {
			if passed[a] == passed[b] && given[a] == given[b] && ability[a]-ability[b] > gap {
				first = a
				second = b
				gap = ability[a] - ability[b]
			}
		}
	}
	if first >= 0 {
		t.Note(names[first] + " and " + names[second] + " both passed " + strconv.Itoa(passed[first]) + " of " +
			strconv.Itoa(given[first]) + " tasks, but " + names[first] + " was given harder ones: ability " +
			decimal(ability[first]) + " against " + decimal(ability[second]))
	}
}
