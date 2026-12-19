// Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y
// equal to it.
package extendedeuclid

import (
	"strconv"

	"algoviz"
)

const q, r, x, y = 0, 1, 2, 3 // the columns of the table

// bezout is the greatest common divisor g of a and b, with coefficients that make it: a·x + b·y = g.
type bezout struct {
	g, x, y int
}

// extendedGcd returns g, x and y where g is the greatest common divisor of a and b, and
// a·x + b·y = g. Neither number may be negative, and both must be below 2^30.
func extendedGcd(a, b int, t *algoviz.Tracer) bezout {
	rows := countDivisions(a, b) + 2
	var rowLabels []string
	for k := 0; k < rows; k++ {
		rowLabels = append(rowLabels, strconv.Itoa(k))
	}
	table := t.Table("table", rowLabels, []string{"q", "r", "x", "y"})
	// Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
	oldR, oldX, oldY := a, 1, 0
	table.Set(0, r, oldR)
	table.Set(0, x, oldX)
	table.Set(0, y, oldY)
	rv, xv, yv := b, 0, 1
	table.Set(1, r, rv)
	table.Set(1, x, xv)
	table.Set(1, y, yv)

	i := 1 // the row that holds r, x and y
	for rv != 0 {
		qv := oldR / rv
		// The next row is the row before, minus q times this row. The equation stays true.
		nextR := oldR - qv*rv
		oldR = rv
		rv = nextR
		nextX := oldX - qv*xv
		oldX = xv
		xv = nextX
		nextY := oldY - qv*yv
		oldY = yv
		yv = nextY
		i++
		table.Set(i, q, qv)
		table.Set(i, r, rv)
		table.Set(i, x, xv)
		table.Set(i, y, yv)
	}

	// The last row whose remainder is not zero holds the answer.
	table.Mark(i-1, r, "path")
	table.Mark(i-1, x, "path")
	table.Mark(i-1, y, "path")
	t.Note(strconv.Itoa(a) + " × " + strconv.Itoa(oldX) + " + " + strconv.Itoa(b) + " × " + strconv.Itoa(oldY) + " = " + strconv.Itoa(oldR))
	return bezout{oldR, oldX, oldY}
}

// modularInverse returns the number below modulus that gives 1 when multiplied by a, modulo
// modulus, and false if there is none.
func modularInverse(a, modulus int, t *algoviz.Tracer) (int, bool) {
	found := extendedGcd(modulus, a, t)
	as, ms := strconv.Itoa(a), strconv.Itoa(modulus)
	if found.g != 1 {
		t.Note(as + " and " + ms + " share the factor " + strconv.Itoa(found.g) + ", so " + as + " has no inverse modulo " + ms)
		return 0, false
	}
	// modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
	inverse := ((found.y % modulus) + modulus) % modulus // y may be negative: bring it into the range 0 to modulus - 1
	t.Set("inverse", inverse)
	is := strconv.Itoa(inverse)
	t.Note(as + " × " + is + " leaves 1 when divided by " + ms + ": " + is + " is the inverse of " + as +
		" modulo " + ms)
	return inverse, true
}

// countDivisions is how many divisions Euclid's algorithm makes for a and b, so that the table has
// a row for each.
func countDivisions(a, b int) int {
	count := 0
	for b != 0 {
		remainder := a % b
		a = b
		b = remainder
		count++
	}
	return count
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	a := input.Get("a").Int()
	if input.Has("modulus") {
		modularInverse(a, input.Get("modulus").Int(), t)
	} else {
		extendedGcd(a, input.Get("b").Int(), t)
	}
}
