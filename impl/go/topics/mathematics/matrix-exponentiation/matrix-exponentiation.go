// Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by
// repeated squaring.
package matrixexponentiation

import (
	"slices"
	"strconv"
	"strings"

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

// multiply writes a × b into product, which may be a or b itself: every entry is worked out before
// any is written. With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
func multiply(a, b, product *algoviz.Grid, modulus int) {
	var entries [2][2]int
	for i := 0; i < 2; i++ {
		for j := 0; j < 2; j++ {
			total := 0
			for k := 0; k < 2; k++ { // row i of a times column j of b
				left := a.Get(i, k)
				right := b.Get(k, j)
				total += left * right
			}
			if modulus > 0 {
				entries[i][j] = total % modulus
			} else {
				entries[i][j] = total
			}
		}
	}
	for i := 0; i < 2; i++ {
		for j := 0; j < 2; j++ {
			product.Set(i, j, entries[i][j])
		}
	}
}

// fibonacci returns the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n
// must be at most 45. [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]:
// each multiplication by the matrix moves the pair (F(k + 1), F(k)) one step along.
func fibonacci(n, modulus int, t *algoviz.Tracer) int {
	labels := []string{"0", "1"}
	result := t.Table("result", labels, labels)
	for i := 0; i < 2; i++ {
		for j := 0; j < 2; j++ {
			if i == j { // the identity: the matrix to the power 0
				result.Set(i, j, 1)
			} else {
				result.Set(i, j, 0)
			}
		}
	}
	power := t.Table("power", labels, labels)
	for i := 0; i < 2; i++ {
		for j := 0; j < 2; j++ {
			if i == 1 && j == 1 { // the matrix to the power 1, then 2, 4, 8, ...
				power.Set(i, j, 0)
			} else {
				power.Set(i, j, 1)
			}
		}
	}
	digits := binaryDigits(n)
	count := len(digits)
	var values []string
	var places []string // the bit under k is worth 2^k
	for i := 0; i < count; i++ {
		values = append(values, strconv.Itoa(digits[i]))
		places = append(places, "\""+strconv.Itoa(count-1-i)+"\"")
	}
	bits := t.Grid("bits of n", algoviz.MustParseJSON("{\"values\": [["+strings.Join(values, ", ")+
		"]], \"row_labels\": [\"n\"], \"col_labels\": ["+strings.Join(places, ", ")+"]}"))
	for i := count - 1; i >= 0; i-- { // from the least significant bit
		if bits.Get(0, i) == 1 {
			multiply(result, power, result, modulus) // this power of two is part of n
			bits.Mark(0, i, "path")
		}
		if i > 0 { // after the last bit, another square would never be used
			multiply(power, power, power, modulus)
			t.Set("power of the matrix", 1<<(count-i))
		}
	}
	answer := result.Get(0, 1)
	result.Mark(0, 1, "path")
	t.Set("F(n)", answer)
	if modulus > 0 {
		t.Note("F(" + strconv.Itoa(n) + ") leaves " + strconv.Itoa(answer) + " when divided by " + strconv.Itoa(modulus))
	} else {
		t.Note("F(" + strconv.Itoa(n) + ") = " + strconv.Itoa(answer))
	}
	return answer
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	modulus := 0
	if input.Has("modulus") {
		modulus = input.Get("modulus").Int()
	}
	fibonacci(input.Get("n").Int(), modulus, t)
}
