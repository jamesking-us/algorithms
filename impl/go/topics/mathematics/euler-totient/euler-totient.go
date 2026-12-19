// Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one
// number from its prime factors, and for every number up to a limit by a sieve that applies the
// same formula to all of them at once.
package eulertotient

import (
	"strconv"
	"strings"

	"algoviz"
)

const colPrime, colPower, colPhi = 0, 1, 2 // the columns of the factor table
const width = 10                           // numbers per row of the sieve table, so that k sits in row k / 10, column k % 10

// countPrimeFactors is how many different primes divide n, so that the factor table has a row for
// each.
func countPrimeFactors(n int) int {
	count := 0
	for p := 2; p*p <= n; p++ {
		if n%p == 0 {
			count++
			for n%p == 0 {
				n /= p
			}
		}
	}
	if n > 1 {
		count++
	}
	return count
}

// totient returns φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p)
// for each prime p dividing n. n must be from 1 to 2^31 - 1.
func totient(n int, t *algoviz.Tracer) int {
	rows := countPrimeFactors(n)
	rowLabels := []string{"start"}
	for i := 0; i < rows; i++ {
		rowLabels = append(rowLabels, strconv.Itoa(i+1))
	}
	table := t.Table("factors of "+strconv.Itoa(n), rowLabels, []string{"p", "power", "φ"})
	phi := n // start from all n numbers, then strike out the multiples of each prime factor in turn
	table.Set(0, colPhi, phi)
	row := 0
	rest := n // what is left of n once the primes found so far are divided out
	// p * p is computed in 64 bits: for a prime rest near 2^31, p passes 46340 and p * p passes 2^31.
	for p := 2; p*p <= rest; p++ { // a composite rest has a prime factor no larger than its square root
		prime := p
		if rest%prime == 0 {
			power := 0
			for rest%prime == 0 {
				rest /= prime
				power++
			}
			phi = phi / prime * (prime - 1) // one number in every p is a multiple of p: keep the other p - 1
			row++
			table.Set(row, colPrime, prime)
			table.Set(row, colPower, power)
			table.Set(row, colPhi, phi)
		}
	}
	if rest > 1 { // what is left has no factor up to its square root: it is a prime
		phi = phi / rest * (rest - 1)
		row++
		table.Set(row, colPrime, rest)
		table.Set(row, colPower, 1)
		table.Set(row, colPhi, phi)
	}
	table.Mark(row, colPhi, "path")
	t.Note("φ(" + strconv.Itoa(n) + ") = " + strconv.Itoa(phi) + ": that many numbers from 1 to " + strconv.Itoa(n) + " share no factor with it")
	return phi
}

// sieveTable is the numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no
// φ, is left blank.
func sieveTable(n int) algoviz.JSON {
	var numbers []string
	for k := 0; k <= n; k++ {
		if k >= 1 {
			numbers = append(numbers, strconv.Itoa(k))
		} else {
			numbers = append(numbers, "null")
		}
	}
	for len(numbers)%width != 0 {
		numbers = append(numbers, "null")
	}
	var rows []string
	var rowLabels []string
	for k := 0; k < len(numbers); k += width {
		rows = append(rows, "["+strings.Join(numbers[k:k+width], ", ")+"]")
		rowLabels = append(rowLabels, "\""+strconv.Itoa(k)+"\"")
	}
	var colLabels []string
	for c := 0; c < width; c++ {
		colLabels = append(colLabels, "\"+"+strconv.Itoa(c)+"\"")
	}
	return algoviz.MustParseJSON("{\"values\": [" + strings.Join(rows, ", ") + "], \"row_labels\": [" +
		strings.Join(rowLabels, ", ") + "], \"col_labels\": [" + strings.Join(colLabels, ", ") + "]}")
}

// totientSieve turns phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its
// multiples by (1 - 1/p).
func totientSieve(phi *algoviz.Grid, n int, t *algoviz.Tracer) {
	for p := 2; p <= n; p++ {
		if phi.Get(phi.Row(p), phi.Col(p)) != p {
			continue // a smaller prime has already changed it, so p is not prime
		}
		t.Set("p", p)
		phi.MarkCell(p, "done") // untouched by every smaller prime: p is prime
		for multiple := p; multiple <= n; multiple += p {
			value := phi.Get(phi.Row(multiple), phi.Col(multiple))
			phi.SetCell(multiple, value/p*(p-1)) // exact: only smaller primes have divided it, so p still does
		}
	}
	t.Set("p", nil)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	number := input.Get("number").Int()
	totient(number, t)
	n := input.Get("n").Int()
	phi := t.Grid("phi", sieveTable(n))
	t.Note("Now every number up to " + strconv.Itoa(n) + " at once: phi[k] starts at k, found at row label + column label")
	totientSieve(phi, n, t)
	if number <= n {
		phi.MarkCell(number, "target")
		value := phi.Get(phi.Row(number), phi.Col(number))
		t.Note("The sieve agrees: phi[" + strconv.Itoa(number) + "] = " + strconv.Itoa(value))
	}
}
