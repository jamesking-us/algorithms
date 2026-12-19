// Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of
// multiplying one at a time.
package fastexponentiation

import (
	"slices"
	"strconv"

	"algoviz"
)

// binaryDigits returns the bits of n as they are written in binary: the most significant first.
func binaryDigits(n int) []int {
	digits := []int{n % 2}
	n /= 2
	for n > 0 {
		digits = append(digits, n%2)
		n /= 2
	}
	slices.Reverse(digits)
	return digits
}

// powerMod returns base to the power exponent, modulo modulus. The modulus must be below 2^31.
func powerMod(base, exponent, modulus int, t *algoviz.Tracer) int {
	bits := t.Array("bits", binaryDigits(exponent))
	// Two numbers below 2^31 have a product below 2^62, which 64 bits hold.
	result := 1 % modulus
	square := base % modulus // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
	multiplications := 0
	t.Set("result", result)
	t.Set("square", square)
	for i := bits.Len() - 1; i >= 0; i-- { // from the least significant bit
		bits.Range("bits left", 0, i)
		if bits.Get(i) == 1 {
			result = result * square % modulus // this power of two is part of the exponent
			multiplications++
			bits.Mark(i, "path")
			t.Set("result", result)
		}
		if i > 0 { // after the last bit, another square would never be used
			square = square * square % modulus
			multiplications++
			t.Set("square", square)
		}
	}
	bits.Range("bits left", 0, -1)
	t.Set("multiplications", multiplications)
	t.Note("Multiplying by the base one step at a time would take " + strconv.Itoa(max(exponent-1, 0)) + " multiplications")
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	powerMod(input.Get("base").Int(), input.Get("exponent").Int(), input.Get("modulus").Int(), t)
}
