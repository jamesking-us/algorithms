// Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.
//
// Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
// repeatedly multiply by x and add the next one. The running values are also the coefficients of the
// quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.
package hornersmethod

import (
	"strconv"

	"algoviz"
)

// horner returns p(c). coefficients holds the polynomial's coefficients, the highest power first.
// Row 0 of the division table receives each running value times c, carried to the next column;
// row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
// and the last is the remainder, p(c).
func horner(coefficients *algoviz.Array, c int, division *algoviz.Grid, t *algoviz.Tracer) int {
	running := 0
	multiplications := 0
	for i := 0; i < coefficients.Len(); i++ {
		coefficients.Pointer("next", i)
		carried := running * c
		if i > 0 {
			multiplications++
			division.Set(0, i, carried)
		}
		running = carried + coefficients.Get(i)
		division.Set(1, i, running)
		coefficients.Mark(i, "done")
		t.Set("value", running)
		t.Set("multiplications", multiplications)
	}
	coefficients.Pointer("next", -1)
	return running
}

// divisor is x − c as text: "x − 3", or "x + 2" when c is −2.
func divisor(c int) string {
	if c >= 0 {
		return "x − " + strconv.Itoa(c)
	}
	return "x + " + strconv.Itoa(-c)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	values := input.Get("coefficients").Ints()
	c := input.Get("x").Int()
	n := len(values)
	var powers []string
	for i := 0; i < n; i++ {
		power := n - 1 - i
		switch power {
		case 0:
			powers = append(powers, "1")
		case 1:
			powers = append(powers, "x")
		default:
			powers = append(powers, "x^"+strconv.Itoa(power))
		}
	}
	coefficients := t.Array("coefficients", values)
	division := t.Table("division", []string{"carried × " + strconv.Itoa(c), "running value"}, powers)
	t.Set("x", c)
	result := horner(coefficients, c, division, t)
	for i := 0; i < n-1; i++ {
		division.Mark(1, i, "path")
	}
	division.Mark(1, n-1, "target")
	if result == 0 {
		t.Note("p(" + strconv.Itoa(c) + ") = 0, so " + divisor(c) + " divides p exactly: the other running values are the quotient's coefficients")
	} else {
		t.Note("p(" + strconv.Itoa(c) + ") = " + strconv.Itoa(result) + ". It is also the remainder when p is divided by " + divisor(c) +
			"; the other running values are the quotient")
	}
}
