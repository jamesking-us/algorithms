// Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
// rational approximations of x.
//
// Each term is the whole part of what is left, and the next step expands one over the fractional part.
// For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
// one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
// come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
package continuedfractions

import (
	"strconv"

	"algoviz"
)

// The columns of the table.
const (
	topCol    = 0
	bottomCol = 1
	aCol      = 2
	pCol      = 3
	qCol      = 4
	valueCol  = 5
	errorCol  = 6
)

// squareRoot is the square root by Newton's iteration.
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
func squareRoot(value float64) float64 {
	if value <= 0.0 {
		return 0.0
	}
	root := (value + 1.0) / 2.0 // never below the true root
	for step := 0; step < 60; step++ {
		root = (root + value/root) / 2.0
	}
	return root
}

// wholeRoot is the largest whole number whose square is at most n.
func wholeRoot(n int) int {
	s := 0
	for (s+1)*(s+1) <= n {
		s++
	}
	return s
}

// addConvergent records term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q.
func addConvergent(table *algoviz.Grid, chart *algoviz.Plot, k, a int, convergents *[][2]int, x float64) {
	before := (*convergents)[len(*convergents)-1]
	two := (*convergents)[len(*convergents)-2]
	p := a*before[0] + two[0]
	q := a*before[1] + two[1]
	*convergents = append(*convergents, [2]int{p, q})
	table.Set(k, aCol, a)
	table.Set(k, pCol, p)
	table.Set(k, qCol, q)
	value := float64(p) / float64(q)
	table.SetReal(k, valueCol, value)
	chart.Add("p/q", float64(k), value)
	table.SetReal(k, errorCol, value-x) // the sign alternates: below x, above, below, ...
	if value == x {
		table.Mark(k, valueCol, "path")
	}
}

func start() [][2]int {
	// p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
	return [][2]int{{0, 1}, {1, 0}}
}

// expandFraction returns the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients.
func expandFraction(numerator, denominator int, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) []int {
	x := float64(numerator) / float64(denominator)
	convergents := start()
	var terms []int
	top := numerator
	bottom := denominator
	k := 0
	for bottom != 0 {
		table.Set(k, topCol, top)
		table.Set(k, bottomCol, bottom)
		a := top / bottom // the whole part of top/bottom
		terms = append(terms, a)
		addConvergent(table, chart, k, a, &convergents, x)
		rest := top - a*bottom // one over the fractional part: bottom/(top mod bottom)
		top = bottom
		bottom = rest
		k++
	}
	t.Note("The remainder is 0 after " + strconv.Itoa(k) +
		" terms: a fraction has a finite expansion, and its last convergent is the fraction in lowest terms")
	return terms
}

// expandQuadratic returns the first count terms of (p0 + √d)/q0.
// d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
// reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
func expandQuadratic(p0, d, q0, count int, table *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) []int {
	x := (float64(p0) + squareRoot(float64(d))) / float64(q0)
	s := wholeRoot(d)
	convergents := start()
	var terms []int
	p := p0
	q := q0
	for k := 0; k < count; k++ {
		table.Set(k, topCol, p)
		table.Set(k, bottomCol, q)
		a := (p + s) / q // the whole part of (p + √d)/q, since √d lies between s and s + 1
		terms = append(terms, a)
		addConvergent(table, chart, k, a, &convergents, x)
		// (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
		p = a*q - p
		q = (d - p*p) / q
	}
	t.Note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem")
	return terms
}

// countTerms is how many terms a fraction has, so that the table has a row for each.
func countTerms(numerator, denominator int) int {
	count := 0
	for denominator != 0 {
		rest := numerator % denominator
		numerator = denominator
		denominator = rest
		count++
	}
	return count
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Exactly x")
	chart := t.Plot("convergents", []string{"p/q", "x"}, "k", "value")
	fraction := input.Has("numerator")
	var x float64
	var rows int
	var top, bottom string
	if fraction {
		x = float64(input.Get("numerator").Int()) / float64(input.Get("denominator").Int())
		rows = countTerms(input.Get("numerator").Int(), input.Get("denominator").Int())
		top = "dividend"
		bottom = "divisor"
	} else {
		x = (float64(input.Get("P").Int()) + squareRoot(float64(input.Get("D").Int()))) / float64(input.Get("Q").Int())
		rows = input.Get("terms").Int()
		top = "P"
		bottom = "Q"
	}
	t.Set("x", x)
	chart.Add("x", 0, x)
	chart.Add("x", float64(rows-1), x)
	var labels []string
	for k := 0; k < rows; k++ {
		labels = append(labels, strconv.Itoa(k))
	}
	table := t.Table("expansion", labels, []string{top, bottom, "a", "p", "q", "p/q", "p/q - x"})
	if fraction {
		expandFraction(input.Get("numerator").Int(), input.Get("denominator").Int(), table, chart, t)
	} else {
		expandQuadratic(input.Get("P").Int(), input.Get("D").Int(), input.Get("Q").Int(), rows, table, chart, t)
	}
}
