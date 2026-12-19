// Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
// degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
// of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
// interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.
package reedsolomoncode

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	sentRow     = 0 // rows of the symbols table
	receivedRow = 1
	decodedRow  = 2
)

const (
	xCol           = 0 // interpolation columns
	yCol           = 1
	numeratorCol   = 2
	denominatorCol = 3
	inverseCol     = 4
	termCol        = 5
)

// reedSolomonCode is one block of n symbols modulo p, of which the first k are the data.
type reedSolomonCode struct {
	p, k, n int
	t       *algoviz.Tracer
	symbols *algoviz.Grid
	work    *algoviz.Grid
	xs      []int // the k points the polynomial is being drawn through
	ys      []int
	status  string // how the last decoding ended: "ok", "too few" or "inconsistent"
}

func newReedSolomonCode(p, k, n int, t *algoviz.Tracer) *reedSolomonCode {
	var columns []string
	for x := 0; x < n; x++ {
		columns = append(columns, "x="+strconv.Itoa(x))
	}
	rows := []string{}
	for j := 0; j < k; j++ {
		rows = append(rows, "point "+strconv.Itoa(j+1))
	}
	code := &reedSolomonCode{p: p, k: k, n: n, t: t, status: "ok"}
	code.symbols = t.Table("symbols", []string{"sent", "received", "decoded"}, columns)
	code.work = t.Table("interpolation", rows, []string{"x", "y", "numerator", "denominator", "inverse", "term"})
	return code
}

// inverse is the number b with a * b = 1 (mod p), by the extended Euclidean algorithm. a is not a multiple of p.
func inverse(a, p int) int {
	rOld := a
	r := p
	sOld := 1 // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
	s := 0
	for r != 0 {
		q := rOld / r
		rNext := rOld - q*r
		rOld = r
		r = rNext
		sNext := sOld - q*s
		sOld = s
		s = sNext
	}
	return (sOld%p + p) % p
}

// usePoints takes the symbols of row at the k positions points as the points that fix the polynomial.
func (c *reedSolomonCode) usePoints(row int, points []int) {
	c.xs = points
	c.ys = nil
	for j := 0; j < len(points); j++ {
		x := points[j]
		y := c.symbols.Get(row, x)
		c.ys = append(c.ys, y)
		c.work.Set(j, xCol, x)
		c.work.Set(j, yCol, y)
	}
}

// evaluate is the value at x of the one polynomial of degree below k through the k points, by Lagrange's formula: the
// sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.
func (c *reedSolomonCode) evaluate(x int) int {
	p := c.p
	total := 0
	for j := 0; j < c.k; j++ {
		numerator := 1
		denominator := 1
		for m := 0; m < c.k; m++ {
			if m != j {
				numerator = numerator * ((x - c.xs[m] + p) % p) % p
				denominator = denominator * ((c.xs[j] - c.xs[m] + p) % p) % p
			}
		}
		inv := inverse(denominator, p)
		term := c.ys[j] * numerator % p * inv % p
		c.work.Set(j, numeratorCol, numerator)
		c.work.Set(j, denominatorCol, denominator)
		c.work.Set(j, inverseCol, inv)
		c.work.Set(j, termCol, term)
		total = (total + term) % p
	}
	return total
}

// encode returns the n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1.
func (c *reedSolomonCode) encode(data []int) []int {
	var first []int
	for x := 0; x < c.k; x++ {
		c.symbols.Set(sentRow, x, data[x])
		first = append(first, x)
	}
	c.usePoints(sentRow, first)
	for x := c.k; x < c.n; x++ {
		value := c.evaluate(x)
		c.symbols.Set(sentRow, x, value)
	}
	sent := make([]int, c.n)
	for x := 0; x < c.n; x++ {
		sent[x] = c.symbols.Value(sentRow, x)
	}
	return sent
}

// transmit copies the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced.
func (c *reedSolomonCode) transmit(erased []int, corrupted [][]int) {
	for x := 0; x < c.n; x++ {
		if slices.Contains(erased, x) {
			c.symbols.SetText(receivedRow, x, "?")
			c.symbols.Mark(receivedRow, x, "frontier")
		} else {
			c.symbols.Set(receivedRow, x, c.symbols.Value(sentRow, x))
		}
	}
	for _, pair := range corrupted {
		c.symbols.Set(receivedRow, pair[0], pair[1])
		c.symbols.Mark(receivedRow, pair[0], "target")
	}
}

// decode rebuilds the data from the symbols that arrived. The data is empty when too few symbols arrived, and not to
// be trusted when the symbols are inconsistent; status tells which.
func (c *reedSolomonCode) decode(erased []int) []int {
	k := c.k
	var survivors []int
	for x := 0; x < c.n; x++ {
		if !slices.Contains(erased, x) {
			survivors = append(survivors, x)
		}
	}
	if len(survivors) < k {
		c.t.Note("Only " + strconv.Itoa(len(survivors)) + " symbols arrived, and " + strconv.Itoa(k) + " are needed. Through " +
			strconv.Itoa(len(survivors)) + " points there are many polynomials of degree below " + strconv.Itoa(k) +
			": the data cannot be recovered")
		c.status = "too few"
		return []int{}
	}
	used := slices.Clone(survivors[:k])
	spare := slices.Clone(survivors[k:])
	c.usePoints(receivedRow, used)
	for x := 0; x < k; x++ {
		at := slices.Index(used, x)
		if at >= 0 {
			c.symbols.Set(decodedRow, x, c.ys[at])
		} else {
			value := c.evaluate(x)
			c.symbols.Set(decodedRow, x, value)
			c.symbols.Mark(decodedRow, x, "done")
		}
	}
	// Every further symbol that arrived must lie on the same polynomial.
	consistent := true
	for _, x := range spare {
		value := c.evaluate(x)
		c.symbols.Set(decodedRow, x, value)
		if value == c.symbols.Get(receivedRow, x) {
			c.symbols.Mark(decodedRow, x, "visited")
		} else {
			c.symbols.Mark(decodedRow, x, "path")
			consistent = false
		}
	}
	data := make([]int, k)
	for x := 0; x < k; x++ {
		data[x] = c.symbols.Value(decodedRow, x)
	}
	if !consistent {
		c.t.Note("The symbols that arrived do not lie on one polynomial of degree below " + strconv.Itoa(k) +
			": at least one is wrong. Finding which one takes more machinery than interpolation")
		c.status = "inconsistent"
		return data
	}
	c.status = "ok"
	return data
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Erased")
	t.Legend("target", "Corrupted in transit")
	t.Legend("done", "Recovered")
	t.Legend("visited", "Spare symbol agrees")
	t.Legend("path", "Spare symbol disagrees")
	data := input.Get("data").Ints()
	erased := input.Get("erased").Ints()
	var corrupted [][]int
	for _, pair := range input.Get("corrupted").Items() {
		corrupted = append(corrupted, pair.Ints())
	}
	prime := input.Get("prime").Int()
	n := input.Get("n").Int()
	code := newReedSolomonCode(prime, len(data), n, t)
	t.Set("modulus", prime)
	t.Note("The " + strconv.Itoa(len(data)) + " data symbols are the polynomial's values at x = 0 to " + strconv.Itoa(len(data)-1) +
		". Interpolate to get its values at x = " + strconv.Itoa(len(data)) + " to " + strconv.Itoa(n-1))
	code.encode(data)
	code.transmit(erased, corrupted)
	if len(erased) <= n-len(data) {
		t.Note("Draw the polynomial through the first " + strconv.Itoa(len(data)) + " symbols that arrived, and read off the rest")
	}
	decoded := code.decode(erased)
	if code.status == "ok" {
		switch {
		case !slices.Equal(decoded, data):
			t.Note("Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice")
		case len(erased) == n-len(data):
			t.Note("The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed")
		default:
			t.Note("The data is recovered, and every spare symbol agrees with the polynomial")
		}
	}
}
