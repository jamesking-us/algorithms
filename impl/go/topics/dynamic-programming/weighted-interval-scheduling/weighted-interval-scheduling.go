// Weighted interval scheduling: the most valuable set of jobs of which no two overlap.
package weightedintervalscheduling

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

const fromCol, toCol, valueCol, beforeCol, bestCol = 0, 1, 2, 3, 4 // the columns of the table

// name names jobs A, B, C, ... in input order.
func name(k int) string {
	return string(rune('A' + k))
}

// draw draws the job in table row row as a bar from its start to its finish, row 1 at the top.
func draw(timeline *algoviz.Plane, order []int, row, n, start, finish int, state any) {
	y := float64(n + 1 - row)
	timeline.Path(name(order[row-1]), [][2]float64{{float64(start), y}, {float64(finish), y}}, false, state)
}

// schedule returns the indices of a set of jobs of greatest total value of which no two overlap.
// There is at least one job, and every job finishes after it starts. One may start at the
// moment another finishes.
func schedule(starts, finishes, values []int, t *algoviz.Tracer) []int {
	n := len(starts)
	var order []int
	for k := 0; k < n; k++ {
		order = append(order, k)
	}
	// Earliest finish first; ties stay in input order, because SortStableFunc is a stable sort.
	slices.SortStableFunc(order, func(x, y int) int { return cmp.Compare(finishes[x], finishes[y]) })
	names := []string{"none"}
	for _, k := range order {
		names = append(names, name(k))
	}
	jobs := t.Table("jobs", names, []string{"from", "to", "value", "p", "best"})
	last := 0
	for _, finish := range finishes {
		last = max(last, finish)
	}
	timeline := t.Plane("timeline", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(last)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(n+1)+", \"x_label\": \"time\"}"))
	for row := 1; row <= n; row++ {
		k := order[row-1]
		jobs.Set(row, fromCol, starts[k])
		jobs.Set(row, toCol, finishes[k])
		jobs.Set(row, valueCol, values[k])
		timeline.AddPoint(float64(starts[k]), float64(n+1-row), name(k), "dot")
		draw(timeline, order, row, n, starts[k], finishes[k], nil)
	}
	jobs.Set(0, bestCol, 0) // no jobs at all are worth nothing

	for j := 1; j <= n; j++ {
		start := jobs.Get(j, fromCol)
		draw(timeline, order, j, n, start, jobs.Value(j, toCol), "active")
		timeline.Path("start", [][2]float64{{float64(start), 0.0}, {float64(start), float64(n + 1)}}, false, "pivot")
		// p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
		p := 0
		lo, hi := 1, j-1
		for lo <= hi {
			mid := (lo + hi) / 2
			if jobs.Get(mid, toCol) <= start {
				p = mid
				lo = mid + 1
			} else {
				hi = mid - 1
			}
		}
		jobs.Set(j, beforeCol, p)
		value := jobs.Get(j, valueCol)
		withJ := jobs.Get(p, bestCol)      // job j, then the best of rows 1..p
		withoutJ := jobs.Get(j-1, bestCol) // the best of rows 1..j-1
		jobs.Set(j, bestCol, max(value+withJ, withoutJ))
		draw(timeline, order, j, n, start, jobs.Value(j, toCol), nil)
	}
	timeline.Path("start", nil, false, nil)
	t.Set("best", jobs.Value(n, bestCol))

	// Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
	var chosen []int
	j := n
	for j > 0 {
		p := jobs.Value(j, beforeCol)
		if jobs.Value(j, valueCol)+jobs.Value(p, bestCol) >= jobs.Value(j-1, bestCol) {
			chosen = append(chosen, order[j-1])
			jobs.Mark(j, bestCol, "path")
			draw(timeline, order, j, n, jobs.Value(j, fromCol), jobs.Value(j, toCol), "path")
			for k := j - 1; k > p; k-- { // rows p+1..j-1 all overlap job j
				jobs.Mark(k, bestCol, "rejected")
				draw(timeline, order, k, n, jobs.Value(k, fromCol), jobs.Value(k, toCol), "rejected")
			}
			j = p
		} else {
			jobs.Mark(j, bestCol, "rejected")
			draw(timeline, order, j, n, jobs.Value(j, fromCol), jobs.Value(j, toCol), "rejected")
			j--
		}
	}
	slices.Reverse(chosen)
	return chosen
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	schedule(input.Get("starts").Ints(), input.Get("finishes").Ints(), input.Get("values").Ints(), t)
}
