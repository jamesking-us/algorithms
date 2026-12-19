// Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
// degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
// at x = 0, while k - 1 shares fit every possible secret equally well.
package shamirsecretsharing

import (
	"fmt"
	"slices"
	"strconv"

	"algoviz"
)

// Columns of the interpolation table.
const (
	xCol           = 0
	yCol           = 1
	numeratorCol   = 2
	denominatorCol = 3
	inverseCol     = 4
	termCol        = 5
)

// inverse is the number b with a * b = 1 (mod p), by the extended Euclidean algorithm. a is not a multiple of p.
func inverse(a, p int) int {
	rOld := a
	r := p
	sOld := 1 // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
	s := 0
	for r != 0 {
		q := rOld / r // both are positive here, so this is floor division
		rNext := rOld - q*r
		rOld = r
		r = rNext
		sNext := sOld - q*s
		sOld = s
		s = sNext
	}
	return (sOld%p + p) % p
}

// checkValue is a short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits.
func checkValue(secret int) int {
	var h uint32 = 0x811C9DC5 // 2166136261
	for _, ch := range []byte(strconv.Itoa(secret)) {
		h ^= uint32(ch)
		h *= 16777619
	}
	return int(h & 0xFFFF)
}

func hex4(value int) string {
	return fmt.Sprintf("%04x", value)
}

// evaluate is the polynomial's value at x, by Horner's rule, modulo p.
func evaluate(coefficients []int, x, p int) int {
	value := 0
	for j := len(coefficients) - 1; j >= 0; j-- {
		value = (value*x + coefficients[j]) % p
	}
	return value
}

// interpolate is the value at `at` of the one polynomial of degree below len(xs) through the points, by Lagrange's
// formula: the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
// With a table, each point's working is shown in its row.
func interpolate(xs, ys []int, at, p int, work *algoviz.Grid) int {
	total := 0
	for j := 0; j < len(xs); j++ {
		numerator := 1
		denominator := 1
		for m := 0; m < len(xs); m++ {
			if m != j {
				numerator = numerator * ((at - xs[m] + p) % p) % p
				denominator = denominator * ((xs[j] - xs[m] + p) % p) % p
			}
		}
		inv := inverse(denominator, p)
		term := ys[j] * numerator % p * inv % p
		if work != nil {
			work.Set(j, numeratorCol, numerator)
			work.Set(j, denominatorCol, denominator)
			work.Set(j, inverseCol, inv)
			work.Set(j, termCol, term)
		}
		total = (total + term) % p
	}
	return total
}

// deal chooses the polynomial and hands out shares 1 to n. It returns the shares table.
func deal(secret, k, n, p int, prng *algoviz.Prng, t *algoviz.Tracer) *algoviz.Grid {
	coefficients := []int{secret}
	for j := 1; j < k; j++ {
		coefficients = append(coefficients, prng.NextInt(p))
	}
	values := make([]int, k)
	var names []string
	for j := 0; j < k; j++ {
		values[j] = coefficients[j]
		names = append(names, "a"+strconv.Itoa(j))
	}
	t.LabelledArray("coefficients", values, names)
	var columns []string
	for x := 1; x <= n; x++ {
		columns = append(columns, "x="+strconv.Itoa(x))
	}
	shares := t.Table("shares", []string{"dealt", "received"}, columns)
	for x := 1; x <= n; x++ {
		shares.Set(0, x-1, evaluate(coefficients, x, p))
	}
	return shares
}

// shamir deals the shares, then tries to rebuild the secret from the ones listed in `use`. It returns what was
// rebuilt, or -1 if too few shares were used.
func shamir(input algoviz.JSON, t *algoviz.Tracer) int {
	p := input.Get("prime").Int()
	k := input.Get("k").Int()
	n := input.Get("n").Int()
	secret := input.Get("secret").Int()
	t.Set("modulus", p)
	t.Note("The secret, " + strconv.Itoa(secret) + ", is a0, the constant term of a polynomial of degree " + strconv.Itoa(k-1) +
		" whose other coefficients are random. Share x is the polynomial's value at x, for x = 1 to " + strconv.Itoa(n))
	shares := deal(secret, k, n, p, algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
	check := checkValue(secret)
	t.Set("check value", hex4(check))
	use := input.Get("use").Ints()
	var xs, ys []int
	for _, x := range use {
		y := shares.Value(0, x-1)
		for _, bad := range input.Get("corrupt").Items() {
			if bad.At(0).Int() == x {
				y = bad.At(1).Int()
			}
		}
		shares.Set(1, x-1, y)
		if y != shares.Value(0, x-1) {
			shares.Mark(1, x-1, "target")
		}
		xs = append(xs, x)
		ys = append(ys, y)
	}
	if len(use) < k {
		return guess(xs, ys, n, p, t)
	}
	var rows []string
	for j := 0; j < k; j++ {
		rows = append(rows, "share x="+strconv.Itoa(xs[j]))
	}
	work := t.Table("interpolation", rows, []string{"x", "y", "numerator", "denominator", "inverse", "term"})
	t.Note("Any " + strconv.Itoa(k) + " shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0")
	for j := 0; j < k; j++ {
		work.Set(j, xCol, xs[j])
		work.Set(j, yCol, ys[j])
	}
	rebuilt := interpolate(xs[:k], ys[:k], 0, p, work)
	t.Set("rebuilt secret", rebuilt)
	if checkValue(rebuilt) == check {
		t.Note("The rebuilt secret is " + strconv.Itoa(rebuilt) + ", and its fingerprint matches the check value " + hex4(check))
	} else {
		t.Note("The rebuilt secret is " + strconv.Itoa(rebuilt) + ", but its fingerprint is " + hex4(checkValue(rebuilt)) +
			", not the published " + hex4(check) + ": some share is wrong. Interpolation alone cannot tell which")
	}
	return rebuilt
}

// guess tries every candidate secret with one share too few: each gives a different polynomial through the shares,
// so each implies a different value for a share nobody has shown. All are equally possible.
func guess(xs, ys []int, n, p int, t *algoviz.Tracer) int {
	unseen := 1 // the first share not shown
	for unseen < n && slices.Contains(xs, unseen) {
		unseen++
	}
	t.Note("Only " + strconv.Itoa(len(xs)) + " shares. Try each possible secret s: the polynomial through (0, s) and the shares " +
		"exists for every s. Below, the value it gives share " + strconv.Itoa(unseen))
	var labels []string
	for s := 0; s < p; s++ {
		labels = append(labels, strconv.Itoa(s))
	}
	implied := t.LabelledArray("share "+strconv.Itoa(unseen)+" for each guess", make([]int, p), labels)
	for s := 0; s < p; s++ {
		withX := append([]int{0}, xs...)
		withY := append([]int{s}, ys...)
		value := interpolate(withX, withY, unseen, p, nil)
		implied.Set(s, value)
	}
	t.Note("Every guess fits, and each gives share " + strconv.Itoa(unseen) + " a different value: the " + strconv.Itoa(len(xs)) +
		" shares say nothing at all about the secret")
	return -1
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Corrupted")
	shamir(input, t)
}
