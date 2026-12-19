// Dynamic time warping: how alike two series are when either may run faster or slower in places.
package dynamictimewarping

import (
	"slices"
	"strconv"

	"algoviz"
)

// match is sample i of a matched with sample j of b.
type match struct{ i, j int }

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// warp matches every sample of a with one or more samples of b, and the other way round, keeping
// both in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
// It returns the matched pairs from first to last. Both series have at least one sample.
func warp(a, b []int, t *algoviz.Tracer) []match {
	n, m := len(a), len(b)
	// Draw a above b: x is the time, y the value, and a is lifted clear of b.
	high := max(slices.Max(a), slices.Max(b))
	lift := high + 2
	series := t.Plane("series", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(max(max(n, m), 2)-1)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(lift+high+1)+", \"x_label\": \"time\"}"))
	var line [][2]float64
	for r := 0; r < n; r++ {
		var label any
		if r == 0 {
			label = "a"
		}
		series.AddPoint(float64(r), float64(a[r]+lift), label, "dot")
		line = append(line, [2]float64{float64(r), float64(a[r] + lift)})
	}
	series.Path("a", line, false, nil)
	line = nil
	for c := 0; c < m; c++ {
		var label any
		if c == 0 {
			label = "b"
		}
		series.AddPoint(float64(c), float64(b[c]), label, "dot")
		line = append(line, [2]float64{float64(c), float64(b[c])})
	}
	series.Path("b", line, false, nil)

	// cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
	var rowLabels []string
	for _, v := range a {
		rowLabels = append(rowLabels, strconv.Itoa(v))
	}
	var colLabels []string
	for _, v := range b {
		colLabels = append(colLabels, strconv.Itoa(v))
	}
	cost := t.Table("cost", rowLabels, colLabels)
	for r := 0; r < n; r++ {
		for c := 0; c < m; c++ {
			apart := abs(a[r] - b[c])
			if r == 0 && c == 0 {
				cost.Set(r, c, apart)
			} else if r == 0 {
				left := cost.Get(r, c-1) // b runs on while a waits at its first sample
				cost.Set(r, c, apart+left)
			} else if c == 0 {
				above := cost.Get(r-1, c)
				cost.Set(r, c, apart+above)
			} else {
				diagonal := cost.Get(r-1, c-1) // both move on
				above := cost.Get(r-1, c)      // a moves on, b waits
				left := cost.Get(r, c-1)       // b moves on, a waits
				cost.Set(r, c, apart+min(diagonal, min(above, left)))
			}
		}
	}
	t.Set("distance", cost.Value(n-1, m-1))

	// Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
	var pairs []match
	i, j := n-1, m-1
	for {
		cost.Mark(i, j, "path")
		series.Path("a"+strconv.Itoa(i)+"-b"+strconv.Itoa(j),
			[][2]float64{{float64(i), float64(a[i] + lift)}, {float64(j), float64(b[j])}}, false, "path")
		pairs = append(pairs, match{i, j})
		if i == 0 && j == 0 {
			break
		}
		if i == 0 {
			j--
		} else if j == 0 {
			i--
		} else {
			diagonal := cost.Value(i-1, j-1)
			above := cost.Value(i-1, j)
			left := cost.Value(i, j-1)
			if diagonal <= above && diagonal <= left {
				i--
				j--
			} else if above <= left {
				i--
			} else {
				j--
			}
		}
	}
	slices.Reverse(pairs)
	return pairs
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	warp(input.Get("a").Ints(), input.Get("b").Ints(), t)
}
