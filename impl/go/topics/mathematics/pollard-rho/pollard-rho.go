// Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap
// between them shares a factor with n.
package pollardrho

import (
	"strconv"

	"algoviz"
)

const colX, colY, colGap, colGcd, colXMod, colYMod = 0, 1, 2, 3, 4, 5 // the columns of each attempt's table
const mostAttempts = 20

func gcd(a, b int) int {
	for b != 0 {
		r := a % b
		a = b
		b = r
	}
	return a
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// step is the next number in the sequence. n is below 2^31, so x·x is below 2^62.
func step(x, c, n int) int {
	return (x*x + c) % n
}

// countSteps is how many steps the attempt with this c takes, so that its table has a row for each.
func countSteps(n, c, start int) int {
	x, y := start, start
	d := 1
	steps := 0
	for d == 1 {
		x = step(x, c, n)
		y = step(step(y, c, n), c, n)
		d = gcd(abs(x-y), n)
		steps++
	}
	return steps
}

// attempt runs one attempt: it returns a factor of n found by Floyd's cycle detection, or n itself
// if the attempt fails.
func attempt(n, c, start int, t *algoviz.Tracer) int {
	rows := countSteps(n, c, start) + 1
	var rowLabels []string
	for i := 0; i < rows; i++ {
		rowLabels = append(rowLabels, strconv.Itoa(i))
	}
	table := t.Table("c = "+strconv.Itoa(c), rowLabels, []string{"x", "y", "|x − y|", "gcd", "x mod p", "y mod p"})
	x, y := start, start // the tortoise x moves one step at a time, the hare y two
	table.Set(0, colX, x)
	table.Set(0, colY, y)
	d := 1
	i := 0
	for d == 1 {
		x = step(x, c, n)
		y = step(step(y, c, n), c, n)
		i++
		table.Set(i, colX, x)
		table.Set(i, colY, y)
		gap := abs(x - y)
		table.Set(i, colGap, gap)
		// Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
		// have met modulo p, p divides their gap, and the greatest common divisor gives it away.
		d = gcd(gap, n)
		table.Set(i, colGcd, d)
	}
	if d == n {
		table.Mark(i, colGcd, "rejected")
		t.Note("x and y met modulo n itself, so the gcd is " + strconv.Itoa(n) + ": no factor this time. Try again with c = " + strconv.Itoa(c+1))
		return d
	}
	table.Mark(i, colGcd, "path")
	t.Note(strconv.Itoa(d) + " divides " + strconv.Itoa(n) + ". Modulo " + strconv.Itoa(d) + ", the two sequences had already met while x and y were still different")
	for row := 0; row < rows; row++ {
		table.Set(row, colXMod, table.Value(row, colX)%d)
		table.Set(row, colYMod, table.Value(row, colY)%d)
	}
	table.Mark(i, colXMod, "path")
	table.Mark(i, colYMod, "path")
	return d
}

// pollardRho returns a factor of n other than 1 and n, or n if every attempt fails. n must be odd,
// composite and below 2^31.
func pollardRho(n, start int, t *algoviz.Tracer) int {
	for c := 1; c <= mostAttempts; c++ {
		t.Set("c", c)
		d := attempt(n, c, start, t)
		if d != n {
			t.Note(strconv.Itoa(n) + " = " + strconv.Itoa(d) + " × " + strconv.Itoa(n/d))
			return d
		}
	}
	return n
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	pollardRho(input.Get("n").Int(), input.Get("start").Int(), t)
}
