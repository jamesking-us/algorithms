// The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
// at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//
// Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.
package aliasmethod

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
)

// decimal writes the number to two decimal places without trailing zeros, the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// bar is the rectangle of column i from height lo to height hi.
func bar(i int, lo, hi float64) [][2]float64 {
	x := float64(i)
	return [][2]float64{{x + 0.1, lo}, {x + 0.9, lo}, {x + 0.9, hi}, {x + 0.1, hi}}
}

func sum(values []int) int {
	total := 0
	for _, v := range values {
		total += v
	}
	return total
}

// table holds each column's own share (out of the total weight), its alias (or -1), and the plane points that
// stand for its own part and its alias part.
type table struct {
	own, alias, ownPoint, aliasPoint []int
}

func filled(n, value int) []int {
	out := make([]int, n)
	for i := range out {
		out[i] = value
	}
	return out
}

// barState is the colour of a bar: below a full column it is small, otherwise large.
func barState(scaled, total int) string {
	if scaled < total {
		return "frontier"
	}
	return "visited"
}

// build is Vose's construction.
func build(plane *algoviz.Plane, labels []string, weights []int, t *algoviz.Tracer) table {
	n := len(weights)
	total := sum(weights)
	scaled := make([]int, n) // the share of each outcome, times n: a full column is `total`
	for i := 0; i < n; i++ {
		scaled[i] = weights[i] * n
	}
	tab := table{make([]int, n), filled(n, -1), filled(n, -1), filled(n, -1)}
	small := t.SymbolStack("small")
	large := t.SymbolStack("large")
	for i := 0; i < n; i++ {
		plane.FilledPath(labels[i], bar(i, 0.0, float64(scaled[i])/float64(total)), barState(scaled[i], total))
	}
	for i := 0; i < n; i++ {
		if scaled[i] < total {
			small.Push(labels[i])
		} else {
			large.Push(labels[i])
		}
	}
	t.Note("Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small " +
		"list, the rest on the large list")
	for !small.Empty() && !large.Empty() {
		lo := slices.Index(labels, small.Pop())
		hi := slices.Index(labels, large.Pop())
		tab.own[lo] = scaled[lo]
		tab.alias[lo] = hi
		top := float64(scaled[lo]) / float64(total)
		plane.FilledPath(labels[lo], bar(lo, 0.0, top), "done")
		plane.FilledPath(labels[hi]+" in column "+labels[lo], bar(lo, top, 1.0), "path")
		tab.ownPoint[lo] = plane.AddPoint(float64(lo)+0.5, top/2, labels[lo], "dot")
		tab.aliasPoint[lo] = plane.AddPoint(float64(lo)+0.5, (top+1.0)/2, labels[hi], "diamond")
		scaled[hi] = scaled[hi] + scaled[lo] - total // what the large one gave away to fill the column
		plane.FilledPath(labels[hi], bar(hi, 0.0, float64(scaled[hi])/float64(total)), barState(scaled[hi], total))
		if scaled[hi] < total {
			small.Push(labels[hi])
		} else {
			large.Push(labels[hi])
		}
	}
	// Whatever is left is exactly full: the shares always add up to n columns.
	for _, stack := range []*algoviz.Stack[string]{large, small} {
		for !stack.Empty() {
			i := slices.Index(labels, stack.Pop())
			tab.own[i] = total
			plane.FilledPath(labels[i], bar(i, 0.0, 1.0), "done")
			tab.ownPoint[i] = plane.AddPoint(float64(i)+0.5, 0.5, labels[i], "dot")
		}
	}
	return tab
}

// sample is one draw: a column uniformly at random, then a coin that keeps the column's own outcome with
// probability own / total. It returns the outcome and the column.
func sample(tab table, total int, prng *algoviz.Prng) (int, int) {
	column := prng.NextInt(len(tab.own))
	coin := prng.NextInt(total)
	if coin < tab.own[column] {
		return column, column
	}
	return tab.alias[column], column
}

// linearSearch is the plain way to draw: a point along the weights laid end to end, found by walking the running
// sum. It returns the number of comparisons.
func linearSearch(weights []int, prng *algoviz.Prng) int {
	point := prng.NextInt(sum(weights))
	running := 0
	for i := 0; i < len(weights); i++ {
		running += weights[i]
		if point < running {
			return i + 1
		}
	}
	return len(weights)
}

// aliasMethod builds the table, draws samples outcomes from it and returns how often each came up.
func aliasMethod(labels []string, weights []int, samples, shown int, prng *algoviz.Prng, t *algoviz.Tracer) []int {
	n := len(weights)
	total := sum(weights)
	heaviest := 0
	for _, w := range weights {
		heaviest = max(heaviest, w)
	}
	tallest := float64(heaviest*n) / float64(total)
	plane := t.Plane("columns", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(n)+", \"y_min\": 0, \"y_max\": "+
		strconv.FormatFloat(1.15*math.Max(1.0, tallest), 'g', -1, 64)+", \"x_label\": \"column\", \"y_label\": \"probability times n\"}"))
	plane.Path("full", [][2]float64{{0.0, 1.0}, {float64(n), 1.0}}, false, nil)
	tab := build(plane, labels, weights, t)
	t.Note("Every column is full and holds at most two outcomes. To sample: pick a column (1 in " + strconv.Itoa(n) + "), then keep its " +
		"own outcome with probability equal to its own height, else take its alias")
	counts := make([]int, n)
	histogram := t.LabelledArray("samples", counts, labels)
	for k := 0; k < samples; k++ {
		if k == shown {
			t.Note("Skipping ahead: " + strconv.Itoa(samples-shown) + " more samples, each one column and one coin")
			t.Pause()
		}
		outcome, column := sample(tab, total, prng)
		counts[outcome]++
		if k < shown {
			if outcome == column {
				plane.Probe(tab.ownPoint[column])
			} else {
				plane.Probe(tab.aliasPoint[column])
			}
			histogram.Set(outcome, counts[outcome])
		}
	}
	t.Resume()
	for i := 0; i < n; i++ {
		histogram.Set(i, counts[i])
	}
	check := t.Table("check", []string{"target", "drawn"}, labels)
	for i := 0; i < n; i++ {
		check.Set(0, i, samples*weights[i]/total)
		check.Set(1, i, counts[i])
	}
	comparisons := 0
	for k := 0; k < samples; k++ {
		comparisons += linearSearch(weights, prng)
	}
	t.Set("linear search comparisons", comparisons)
	t.Note("The target row is samples x probability, rounded down. Drawing the same number by walking the running " +
		"sum took " + decimal(float64(comparisons)/float64(samples)) + " comparisons per sample on average; the alias " +
		"table takes one column and one coin, however many outcomes there are")
	return counts
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Below 1: small")
	t.Legend("visited", "1 or more: large")
	t.Legend("done", "Own share")
	t.Legend("path", "Alias share")
	aliasMethod(input.Get("labels").Strs(), input.Get("weights").Ints(), input.Get("samples").Int(), input.Get("shown").Int(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
}
