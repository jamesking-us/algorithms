// Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m)
// two at a time.
package chineseremaindertheorem

import (
	"strconv"

	"algoviz"
)

const colA, colM, colCheck = 0, 1, 2 // the columns of the congruence table
// the columns of the table of combined congruences
const colX, colModulus, colGcd, colInverse, colK = 0, 1, 2, 3, 4

// congruence is x ≡ a (mod m), or a solution x with its modulus m.
type congruence struct {
	a, m int
}

// extendedGcd is extended Euclid (its own topic): the greatest common divisor g of a and b, with
// a·x + b·y = g.
func extendedGcd(a, b int) (g, x, y int) {
	oldR, r := a, b
	oldX, xv := 1, 0
	oldY, yv := 0, 1
	for r != 0 {
		q := oldR / r
		nextR := oldR - q*r
		oldR = r
		r = nextR
		nextX := oldX - q*xv
		oldX = xv
		xv = nextX
		nextY := oldY - q*yv
		oldY = yv
		yv = nextY
	}
	return oldR, oldX, oldY
}

// floorMod is the remainder of a divided by m, from 0 to m - 1 even when a is negative.
func floorMod(a, m int) int {
	return (a%m + m) % m
}

// chineseRemainder returns x and M: every number ≡ x (mod M) satisfies all the congruences
// x ≡ a (mod m), and false if none does. Each congruence has 0 <= a < m. The least common multiple
// of the moduli must be below 2^31.
func chineseRemainder(congruences []congruence, t *algoviz.Tracer) (congruence, bool) {
	count := len(congruences)
	var rowLabels []string
	for i := 0; i < count; i++ {
		rowLabels = append(rowLabels, strconv.Itoa(i+1))
	}
	table := t.Table("congruences", rowLabels, []string{"a", "m", "x mod m"})
	for i := 0; i < count; i++ {
		table.Set(i, colA, congruences[i].a)
		table.Set(i, colM, congruences[i].m)
	}
	stepLabels := []string{"1"}
	for i := 1; i < count; i++ {
		stepLabels = append(stepLabels, "1 to "+strconv.Itoa(i+1))
	}
	steps := t.Table("combined", stepLabels, []string{"x", "M", "g", "inverse", "k"})
	x := table.Get(0, colA) // the first congruence on its own: x ≡ a (mod m)
	modulus := table.Get(0, colM)
	steps.Set(0, colX, x)
	steps.Set(0, colModulus, modulus)
	for i := 1; i < count; i++ {
		a := table.Get(i, colA)
		m := table.Get(i, colM)
		// Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
		g, u, _ := extendedGcd(modulus, m) // modulus·u + m·v = g
		steps.Set(i, colGcd, g)
		difference := a - x
		if difference%g != 0 {
			// modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
			steps.Mark(i, colGcd, "rejected")
			t.Note(strconv.Itoa(g) + " divides both moduli but not " + strconv.Itoa(a) + " − " + strconv.Itoa(x) + " = " +
				strconv.Itoa(difference) + ": no number satisfies them all")
			return congruence{}, false
		}
		step := m / g                // k only matters modulo m / g
		inverse := floorMod(u, step) // (modulus / g)·u ≡ 1 (mod m / g)
		steps.Set(i, colInverse, inverse)
		k := floorMod(difference/g, step) * inverse % step
		steps.Set(i, colK, k)
		x = x + modulus*k
		modulus = modulus / g * m // the least common multiple of the moduli so far
		steps.Set(i, colX, x)
		steps.Set(i, colModulus, modulus)
		t.Note("x = " + strconv.Itoa(x) + " works for congruences 1 to " + strconv.Itoa(i+1) +
			", and so does every number that differs from it by a multiple of " + strconv.Itoa(modulus))
	}
	steps.Mark(count-1, colX, "path")
	steps.Mark(count-1, colModulus, "path")
	for i := 0; i < count; i++ { // check: divide x by each modulus
		m := table.Get(i, colM)
		table.Set(i, colCheck, x%m)
		table.Mark(i, colCheck, "done")
	}
	return congruence{x, modulus}, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var congruences []congruence
	for _, pair := range input.Get("congruences").Items() {
		congruences = append(congruences, congruence{pair.At(0).Int(), pair.At(1).Int()})
	}
	chineseRemainder(congruences, t)
}
