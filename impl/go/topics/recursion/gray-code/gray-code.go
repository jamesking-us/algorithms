// Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.
package graycode

import (
	"strconv"

	"algoviz"
)

// reflectAndPrefix fills the first 2^bits rows of the last bits columns with the Gray code of that
// many bits.
//
// The code for bits is the code for bits - 1 with a 0 in front, followed by the same code in
// reverse order with a 1 in front.
func reflectAndPrefix(codes *algoviz.Grid, t *algoviz.Tracer, bits int) {
	t.Enter("gray", "bits", bits)
	if bits > 0 {
		reflectAndPrefix(codes, t, bits-1)
		n := codes.Cols() - 2 // the last two columns hold numbers, not bits
		half := 1 << (bits - 1)
		low := n - bits + 1 // the columns already filled, low..n-1
		for r := half; r < 2*half; r++ {
			// Reflect: row r is a copy of the row the same distance above the middle line.
			mirror := 2*half - 1 - r
			for c := low; c < n; c++ {
				bit := codes.Get(mirror, c)
				codes.Set(r, c, bit)
			}
		}
		for r := 0; r < 2*half; r++ {
			if r < half {
				codes.Set(r, n-bits, 0) // prefix: 0 on the old half, 1 on the mirror
			} else {
				codes.Set(r, n-bits, 1)
			}
		}
	}
	t.Exit()
}

// checkWithFormula reads each row as a number, compares it with i XOR (i >> 1), and marks the one
// bit that changed.
func checkWithFormula(codes *algoviz.Grid) {
	n := codes.Cols() - 2
	previous := 0 // the code in the row above
	for i := 0; i < codes.Rows(); i++ {
		value := 0
		for c := 0; c < n; c++ {
			bit := codes.Get(i, c)
			value = 2*value + bit
		}
		codes.Set(i, n, value)
		codes.Set(i, n+1, i^(i>>1))
		if i > 0 {
			changed := value ^ previous // a single bit: the one that differs from the row above
			column := n - 1
			for changed > 1 {
				changed >>= 1
				column--
			}
			codes.Mark(i, column, "path")
		}
		previous = value
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	n := input.Get("bits").Int()
	var rows []string
	for i := 0; i < 1<<n; i++ {
		rows = append(rows, strconv.Itoa(i))
	}
	var cols []string
	for c := 0; c < n; c++ {
		cols = append(cols, "b"+strconv.Itoa(n-1-c))
	}
	cols = append(cols, "code") // the code read as a number
	cols = append(cols, "xor")  // and i XOR (i >> 1)
	codes := t.Table("codes", rows, cols)
	t.Legend("path", "The bit that changed")
	reflectAndPrefix(codes, t, n)
	checkWithFormula(codes)
}
