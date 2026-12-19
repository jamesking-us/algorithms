// The Miller-Rabin primality test: look for a base whose powers prove that n is composite.
package millerrabin

import (
	"strconv"

	"algoviz"
)

var bases = []int{2, 3, 5, 7} // no composite below 3,215,031,751 fools all four

// powerMod is base to the power exponent, modulo modulus, by repeated squaring. The modulus is from
// 2 to 2^31 - 1.
func powerMod(base, exponent, modulus int) int {
	result := 1
	square := base % modulus
	for exponent > 0 {
		if exponent%2 == 1 {
			result = result * square % modulus
		}
		square = square * square % modulus
		exponent /= 2
	}
	return result
}

// isPrime says whether n is prime. n must be below 2^31, so that a product of two remainders fits
// in 64 bits.
func isPrime(n int, t *algoviz.Tracer) bool {
	ns := strconv.Itoa(n)
	if n < 2 {
		t.Note(ns + " is below 2, and the primes start at 2")
		return false
	}
	if n%2 == 0 {
		if n == 2 {
			t.Note("2 is the only even prime")
		} else {
			t.Note(ns + " is even: 2 divides it")
		}
		return n == 2
	}

	// Write n - 1 as d times a power of two, with d odd.
	d := n - 1
	s := 0
	t.Set("d", d)
	t.Set("s", s)
	for d%2 == 0 {
		d /= 2
		s++
		t.Set("d", d)
		t.Set("s", s)
	}
	ds := strconv.Itoa(d)
	t.Note(ns + " − 1 = " + ds + " × " + strconv.Itoa(1<<s) + ", and " + ds + " is odd")

	var used []int
	var baseLabels []string
	var exponents []string
	for _, a := range bases {
		if a < n {
			used = append(used, a)
			baseLabels = append(baseLabels, strconv.Itoa(a))
		}
	}
	for r := 0; r < s; r++ {
		exponents = append(exponents, strconv.Itoa(d<<r)) // d, 2d, 4d, ... up to (n - 1) / 2
	}
	powers := t.Table("powers", baseLabels, exponents) // powers[a][e] = a^e mod n
	witnesses := t.List("witnesses")
	for row := 0; row < len(used); row++ {
		x := powerMod(used[row], d, n)
		powers.Set(row, 0, x)
		column := 0
		passed := x == 1 || x == n-1
		for !passed && column < s-1 {
			x = x * x % n // the next power in the row is the square of this one
			column++
			powers.Set(row, column, x)
			passed = x == n-1
		}
		if passed {
			powers.Mark(row, column, "done") // a prime would do this too: the base says nothing against n
		} else {
			powers.Mark(row, column, "rejected") // no prime leaves such a row: n is composite
			witnesses.Append(used[row])
		}
	}

	prime := witnesses.Len() == 0
	if prime {
		t.Set("prime", "yes")
	} else {
		t.Set("prime", "no")
	}
	if prime {
		t.Note("No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: " + ns +
			" is prime")
	} else {
		t.Note("One witness is proof enough: " + ns + " is composite")
	}
	return prime
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	isPrime(input.Get("n").Int(), t)
}
