// Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of
// the primes up to √high.
package segmentedsieve

import (
	"strconv"
	"strings"

	"algoviz"
)

// integerSquareRoot is the largest r with r·r <= n, by Newton's method in whole numbers. No
// floating point, so no rounding error.
func integerSquareRoot(n int) int {
	if n < 2 {
		return n
	}
	x := n
	y := (x + 1) / 2
	for y < x { // each step comes down towards √n and stops at the first estimate that does not decrease
		x = y
		y = (x + n/x) / 2
	}
	return x
}

// numberTable is the numbers first..last in reading order, `width` to a row; 0 and 1, which are not
// prime, are left blank.
func numberTable(first, last, width int) algoviz.JSON {
	var numbers []string
	for k := first; k <= last; k++ {
		if k >= 2 {
			numbers = append(numbers, strconv.Itoa(k))
		} else {
			numbers = append(numbers, "null")
		}
	}
	for len(numbers)%width != 0 {
		numbers = append(numbers, "null")
	}
	var rows []string
	for k := 0; k < len(numbers); k += width {
		rows = append(rows, "["+strings.Join(numbers[k:k+width], ", ")+"]")
	}
	return algoviz.MustParseJSON("{\"values\": [" + strings.Join(rows, ", ") + "]}")
}

// basePrimes returns the primes up to limit, by the ordinary sieve of Eratosthenes.
func basePrimes(limit int, t *algoviz.Tracer) []int {
	shown := max(limit, 1) // the table has at least one cell, for 1
	base := t.Grid("base", numberTable(1, shown, min(shown, 10)))
	crossedOut := make([]bool, limit+1)
	var primes []int
	for p := 2; p <= limit; p++ {
		if crossedOut[p] {
			continue
		}
		primes = append(primes, p)
		base.MarkCell(p-1, "done")
		for multiple := p * p; multiple <= limit; multiple += p {
			crossedOut[multiple] = true
			base.MarkCell(multiple-1, "rejected")
		}
	}
	return primes
}

// segmentedSieve returns the primes from low to high, sieving `block` numbers at a time.
// 0 <= low <= high < 2^31.
func segmentedSieve(low, high, block int, t *algoviz.Tracer) []int {
	limit := integerSquareRoot(high) // a composite up to high has a prime factor no larger than this
	t.Set("√high", limit)
	primes := basePrimes(limit, t)
	segments := t.Grid("segments", numberTable(low, high, block))
	var found []int
	// Positions are 64-bit: near 2^31, lo + block and the multiples of p would overflow a 32-bit int.
	for lo := low; lo <= high; lo += block {
		hi := min(lo+block-1, high)
		t.Enter("segment", "lo", lo, "hi", hi)
		crossedOut := make([]bool, hi-lo+1) // memory for one block only
		for _, p := range primes {
			if p*p > hi {
				break // this prime, and every later one, has no composite multiple to cross out here
			}
			first := max(p*p, (lo+p-1)/p*p) // the first multiple of p in the block, but never p itself
			t.Set("p", p)
			t.Set("first multiple", first)
			for multiple := first; multiple <= hi; multiple += p {
				crossedOut[multiple-lo] = true
				segments.MarkCell(multiple-low, "rejected")
			}
		}
		for k := lo; k <= hi; k++ {
			if k >= 2 && !crossedOut[k-lo] {
				found = append(found, k)
				segments.MarkCell(k-low, "done")
			}
		}
		t.Set("p", nil)
		t.Set("first multiple", nil)
		t.Exit()
	}
	t.Note(strconv.Itoa(len(found)) + " primes from " + strconv.Itoa(low) + " to " + strconv.Itoa(high) + ", using " +
		strconv.Itoa(len(primes)) + " base primes and " + strconv.Itoa(block) + " flags at a time")
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	segmentedSieve(input.Get("low").Int(), input.Get("high").Int(), input.Get("block").Int(), t)
}
