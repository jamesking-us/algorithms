// Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.
package sieveoferatosthenes

import "algoviz"

// primes returns the primes up to n. The table shows 1..n in reading order, with 1 left blank.
func primes(numbers *algoviz.Grid, t *algoviz.Tracer, n int) []int {
	crossedOut := make([]bool, n+1)
	var primes []int
	for p := 2; p <= n; p++ {
		if crossedOut[p] {
			continue // p is a multiple of a smaller prime
		}
		primes = append(primes, p)
		t.Set("p", p)
		numbers.MarkCell(p-1, "done")                         // nothing smaller divides p: it is prime
		for multiple := p * p; multiple <= n; multiple += p { // smaller multiples have a smaller prime factor
			crossedOut[multiple] = true
			numbers.MarkCell(multiple-1, "rejected")
		}
	}
	return primes
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	primes(t.Grid("numbers", input.Get("numbers")), t, input.Get("n").Int())
}
