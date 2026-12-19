// False discovery control: a new version is compared with the old one on many metrics at once, and each
// comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
// divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
// p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
// of false discoveries among what it declares. The pass and fail results are illustrative, made by a
// stated rule from the shared Prng, and which metrics really changed is known only because of that.
package falsediscoverycontrol

import (
	"slices"
	"strconv"

	"algoviz"
)

const metricNames = "ABCDEFGHIJKLMNOPQRST"

// The rows of the table.
const (
	realRow       = 0
	oldOnlyRow    = 1
	newOnlyRow    = 2
	pValueRow     = 3
	rankRow       = 4
	plainRow      = 5
	bonferroniRow = 6
	hochbergRow   = 7
)

// verdicts is how many metrics a method declared, how many of those did not really change, and how many
// real changes it missed.
type verdicts struct {
	found  int
	wrong  int
	missed int
}

// disagreements is illustrative data, not measurements: run both versions on `tasks` tasks for one metric.
// A task has a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much
// as `luck`, is above it; the new version's skill is higher by `lift`. It returns how many tasks only the
// old version passed and how many only the new one.
func disagreements(tasks, skill, lift, luck int, prng *algoviz.Prng) (int, int) {
	oldOnly := 0
	newOnly := 0
	for task := 0; task < tasks; task++ {
		difficulty := prng.NextInt(100)
		luckOld := prng.NextInt(2*luck+1) - luck
		luckNew := prng.NextInt(2*luck+1) - luck
		oldPasses := skill+luckOld > difficulty
		newPasses := skill+lift+luckNew > difficulty
		if oldPasses && !newPasses {
			oldOnly++
		} else if newPasses && !oldPasses {
			newOnly++
		}
	}
	return oldOnly, newOnly
}

// signTest is the exact two-sided sign test on the tasks where the versions disagree: if neither were
// better, each disagreement would go either way like a fair coin. The p-value is the chance that a fair
// coin splits them at least this unevenly.
func signTest(oldOnly, newOnly int) float64 {
	n := oldOnly + newOnly
	larger := max(oldOnly, newOnly)
	term := 1.0
	for i := 0; i < n; i++ {
		term *= 0.5 // the chance of all n going one way
	}
	tail := 0.0
	for j := n; j >= larger; j-- {
		tail += term
		term = term * float64(j) / float64(n-j+1) // from "j go one way" to "j - 1 go one way"
	}
	return min(2.0*tail, 1.0)
}

// byPValue is the metrics in order of p-value, smallest first; of two equal ones the earlier metric first.
func byPValue(p []float64) []int {
	var order []int
	for i := 0; i < len(p); i++ {
		place := len(order)
		for place > 0 && p[order[place-1]] > p[i] {
			place--
		}
		order = slices.Insert(order, place, i)
	}
	return order
}

// within: is p at most k times the Bonferroni threshold alpha / m? Written without the division.
func within(p float64, k, m int, alpha float64) bool {
	return p*float64(m) <= float64(k)*alpha
}

// hochbergCutoff is the Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the
// Bonferroni threshold. Every metric up to that rank is declared, including any that are above their own
// line. Returns 0 when no rank qualifies.
func hochbergCutoff(p []float64, order []int, alpha float64, plane *algoviz.Plane, points []int) int {
	m := len(p)
	for k := m; k > 0; k-- {
		i := order[k-1]
		plane.Probe(points[i])
		if within(p[i], k, m, alpha) {
			return k
		}
	}
	return 0
}

// declare shows one method's verdicts.
func declare(table *algoviz.Grid, row int, declared []bool, changed []int) verdicts {
	found := 0
	wrong := 0
	missed := 0
	for i := 0; i < len(declared); i++ {
		if declared[i] {
			found++
			table.SetText(row, i, "yes")
			if changed[i] == 1 {
				table.Mark(row, i, "done")
			} else {
				wrong++
				table.Mark(row, i, "target")
			}
		} else if changed[i] == 1 {
			missed++
			table.SetText(row, i, "miss")
			table.Mark(row, i, "frontier")
		}
	}
	return verdicts{found, wrong, missed}
}

func summary(v verdicts) string {
	return strconv.Itoa(v.found) + " declared, " + strconv.Itoa(v.wrong) + " false, " + strconv.Itoa(v.missed) + " missed"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Really changed")
	t.Legend("done", "Declared, and real")
	t.Legend("target", "Declared, but nothing changed: a false discovery")
	t.Legend("frontier", "A real change that was missed")
	t.Legend("visited", "Uncorrected line")
	t.Legend("tree", "Bonferroni line")
	t.Legend("pivot", "Benjamini-Hochberg line")
	changed := input.Get("real").Ints()
	given := input.Get("given").Ints()
	m := len(changed)
	alpha := float64(input.Get("alpha").Int()) / 100.0
	var names []string
	for i := 0; i < m; i++ {
		names = append(names, metricNames[i:i+1])
	}
	table := t.Table("metrics", []string{"really changed", "only old passes", "only new passes",
		"p-value (%)", "rank", "uncorrected", "Bonferroni", "Benjamini-Hochberg"}, names)
	plane := t.Plane("sorted p-values", input.Get("plane"))
	top := plane.YMax()

	// One p-value per metric.
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	p := make([]float64, m)
	for i := 0; i < m; i++ {
		if changed[i] == 1 {
			table.SetText(realRow, i, "yes")
			table.Mark(realRow, i, "path")
		}
		if len(given) > 0 {
			p[i] = float64(given[i]) / 10000.0
		} else {
			lift := 0
			if changed[i] == 1 {
				lift = input.Get("lift").Int()
			}
			oldOnly, newOnly := disagreements(input.Get("tasks").Int(), input.Get("skill").Int(), lift,
				input.Get("luck").Int(), prng)
			table.Set(oldOnlyRow, i, oldOnly)
			table.Set(newOnlyRow, i, newOnly)
			p[i] = signTest(oldOnly, newOnly)
		}
		percent := 100.0 * p[i]
		if percent < 0.01 {
			table.SetText(pValueRow, i, "<.01")
		} else if percent < 10.0 {
			table.SetReal(pValueRow, i, float64(int(percent*100.0+0.5))/100.0) // two decimal places
		} else {
			table.Set(pValueRow, i, int(percent+0.5))
		}
	}

	// Sort them, and draw each against its rank with the three lines it may be held to.
	order := byPValue(p)
	plane.Path("uncorrected line", [][2]float64{{0.0, 100.0 * alpha}, {float64(m) + 1.0, 100.0 * alpha}},
		false, "visited")
	plane.Path("Bonferroni line",
		[][2]float64{{0.0, 100.0 * alpha / float64(m)}, {float64(m) + 1.0, 100.0 * alpha / float64(m)}}, false, "tree")
	plane.Path("Benjamini-Hochberg line", [][2]float64{{0.0, 0.0}, {float64(m), 100.0 * alpha}}, false, "pivot")
	points := make([]int, m)
	above := 0
	for k := 1; k <= m; k++ {
		i := order[k-1]
		table.Set(rankRow, i, k)
		height := 100.0 * p[i]
		if height > top {
			height = top
			above++
		}
		points[i] = plane.AddPoint(float64(k), height, names[i], "dot")
		if changed[i] == 1 {
			plane.Mark(points[i], "path")
		}
	}
	if above > 0 {
		t.Note("The " + strconv.Itoa(above) + " largest p-values are above the top of the chart and sit on its upper edge")
	}

	plain := make([]bool, m)
	for i := 0; i < m; i++ {
		plain[i] = within(p[i], m, m, alpha)
	}
	t.Set("uncorrected", summary(declare(table, plainRow, plain, changed)))

	bonferroni := make([]bool, m)
	for i := 0; i < m; i++ {
		bonferroni[i] = within(p[i], 1, m, alpha)
	}
	t.Set("Bonferroni", summary(declare(table, bonferroniRow, bonferroni, changed)))

	cutoff := hochbergCutoff(p, order, alpha, plane, points)
	t.Set("Benjamini-Hochberg cutoff rank", cutoff)
	hochberg := make([]bool, m)
	rescued := 0
	for k := 1; k <= cutoff; k++ {
		i := order[k-1]
		hochberg[i] = true
		if !within(p[i], k, m, alpha) {
			rescued++
		}
	}
	t.Set("Benjamini-Hochberg", summary(declare(table, hochbergRow, hochberg, changed)))
	if cutoff == 0 {
		t.Note("Walking down from the largest p-value, none is under the sloping line at its own rank: " +
			"Benjamini-Hochberg declares nothing")
	} else if rescued > 0 {
		their := "their"
		if rescued == 1 {
			their = "its"
		}
		t.Note("The p-value at rank " + strconv.Itoa(cutoff) + " is the largest one under the sloping line, so everything up to rank " +
			strconv.Itoa(cutoff) + " is declared, including " + strconv.Itoa(rescued) + " above the line at " + their + " own rank")
	} else {
		t.Note("The p-value at rank " + strconv.Itoa(cutoff) + " is the largest one under the sloping line, so the " +
			strconv.Itoa(cutoff) + " smallest are declared")
	}
}
