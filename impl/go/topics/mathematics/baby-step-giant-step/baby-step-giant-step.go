// Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//
// Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
// a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
// steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
package babystepgiantstep

import (
	"strconv"

	"algoviz"
)

const (
	baby  = 0 // the rows of the steps table
	giant = 1
)

// powerMod is base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31.
func powerMod(base, exponent, modulus int) int {
	result := 1 % modulus
	base %= modulus
	for exponent > 0 {
		if exponent%2 == 1 {
			result = result * base % modulus
		}
		base = base * base % modulus
		exponent /= 2
	}
	return result
}

// find returns the exponent stored with key in the table, or −1 if key is not there.
func find(table *algoviz.Buckets, key int) int {
	bucket := key % table.Count()
	table.Probe(bucket)
	for i := 0; i < table.Size(bucket); i++ {
		if table.Key(bucket, i) == key {
			return table.Value(bucket, i)
		}
	}
	return -1
}

// discreteLog returns the smallest x ≥ 0 with a^x ≡ b (mod p), or false if there is none.
// p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
// the m = ⌈√p⌉ steps.
func discreteLog(a, b, p int, table *algoviz.Buckets, steps *algoviz.Grid, t *algoviz.Tracer) (int, bool) {
	m := steps.Cols()
	t.Set("m", m)
	// Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
	value := 1
	for j := 0; j < m; j++ {
		steps.Set(baby, j, value)
		if find(table, value) >= 0 {
			steps.Mark(baby, j, "rejected") // a repeat: the smaller exponent is already stored
		} else {
			table.PutValue(value%table.Count(), value, j)
		}
		value = value * a % p
	}
	// Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
	factor := powerMod(powerMod(a, p-2, p), m, p) // a^(−m): by Fermat, a^(p−2) is the inverse of a
	t.Set("a^(-m)", factor)
	gamma := b % p
	for i := 0; i < m; i++ {
		steps.Set(giant, i, gamma)
		j := find(table, gamma)
		if j >= 0 {
			steps.Mark(baby, j, "path")
			steps.Mark(giant, i, "path")
			x := i*m + j
			t.Set("x", x)
			as, bs, ms, is, js := strconv.Itoa(a), strconv.Itoa(b), strconv.Itoa(m), strconv.Itoa(i), strconv.Itoa(j)
			t.Note(as + "^" + js + " ≡ " + bs + " · " + as + "^(-" + ms + "·" + is + ") (mod " + strconv.Itoa(p) + "), so " +
				as + "^(" + is + "·" + ms + " + " + js + ") ≡ " + bs + ": x = " + strconv.Itoa(x))
			return x, true
		}
		steps.Mark(giant, i, "visited")
		gamma = gamma * factor % p
	}
	t.Note("No giant step meets a baby step: no power of " + strconv.Itoa(a) + " is " + strconv.Itoa(b) + " modulo " + strconv.Itoa(p))
	return 0, false
}

// stepsFor is m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p.
func stepsFor(p int) int {
	m := 1
	for m*m < p {
		m++
	}
	return m
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Repeat")
	a := input.Get("a").Int()
	b := input.Get("b").Int()
	p := input.Get("p").Int()
	t.Set("a", a)
	t.Set("b", b)
	t.Set("p", p)
	m := stepsFor(p)
	table := t.Buckets("baby steps", input.Get("buckets").Int())
	var columns []string
	for k := 0; k < m; k++ {
		columns = append(columns, strconv.Itoa(k))
	}
	steps := t.Table("steps", []string{"a^j", "b·a^(-m·i)"}, columns)
	discreteLog(a, b, p, table, steps, t)
}
