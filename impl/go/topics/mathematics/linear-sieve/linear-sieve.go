// Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//
// Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
// visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
// divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
// Each number's smallest prime factor is recorded on the way.
package linearsieve

import (
	"strconv"
	"strings"

	"algoviz"
)

// linearSieve returns the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
// receives the smallest prime factor of every number, and primes fills from the left.
func linearSieve(numbers, factors *algoviz.Grid, primes *algoviz.Array, t *algoviz.Tracer, n int) []int {
	smallest := make([]int, n+1) // 0: not crossed out yet
	found := 0
	crossings := 0
	for i := 2; i <= n; i++ {
		if smallest[i] == 0 { // nothing crossed i out: it is prime
			smallest[i] = i
			numbers.MarkCell(i-1, "done")
			factors.SetCell(i-1, i)
			primes.Set(found, i)
			found++
		}
		numbers.MarkCell(i-1, "active")
		stoppedAt := -1
		for k := 0; k < found; k++ {
			p := primes.Get(k)
			if p*i > n {
				break // every later product is larger still
			}
			smallest[p*i] = p // p is no larger than the smallest prime factor of i, so it is that of p·i
			crossings++
			numbers.MarkCell(p*i-1, "rejected")
			factors.SetCell(p*i-1, p)
			if i%p == 0 {
				stoppedAt = k
				primes.Mark(k, "pivot")
				break // a larger prime q would give q·i, whose smallest factor is p, not q
			}
		}
		if stoppedAt >= 0 {
			primes.Mark(stoppedAt, "idle")
		}
		if smallest[i] == i {
			numbers.MarkCell(i-1, "done")
		} else {
			numbers.MarkCell(i-1, "rejected")
		}
	}
	t.Note(strconv.Itoa(found) + " primes, and " + strconv.Itoa(crossings) + " crossings for the " + strconv.Itoa(n-1-found) +
		" composites: each crossed out once")
	var result []int
	for k := 0; k < found; k++ {
		result = append(result, primes.Peek(k))
	}
	return result
}

// eratosthenesCrossings runs the sieve of Eratosthenes for comparison, counting in times how often each number is crossed out.
func eratosthenesCrossings(times *algoviz.Grid, t *algoviz.Tracer, n int) int {
	crossed := make([]int, n+1)
	total := 0
	for p := 2; p <= n; p++ {
		if crossed[p] > 0 {
			continue
		}
		t.Set("p", p)
		for multiple := p * p; multiple <= n; multiple += p { // every prime crosses out all its multiples
			crossed[multiple]++
			total++
			times.SetCell(multiple-1, crossed[multiple])
			if crossed[multiple] > 1 {
				times.MarkCell(multiple-1, "frontier") // crossed out again
			}
		}
	}
	t.Note("Eratosthenes crosses out " + strconv.Itoa(total) + " times: numbers with several prime factors are hit once by each")
	return total
}

// primeCount is how many primes there are up to n, so that the primes array has a slot for each.
func primeCount(n int) int {
	composite := make([]bool, n+1)
	count := 0
	for i := 2; i <= n; i++ {
		if !composite[i] {
			count++
			for multiple := i * i; multiple <= n; multiple += i {
				composite[multiple] = true
			}
		}
	}
	return count
}

// layout is 1..n in rows of the given width, with 1 left blank, as JSON.
func layout(n, columns int) string {
	var rows []string
	for start := 1; start <= n; start += columns {
		var row []string
		for value := start; value < start+columns; value++ {
			if value > 1 && value <= n {
				row = append(row, strconv.Itoa(value))
			} else {
				row = append(row, "null")
			}
		}
		rows = append(rows, "["+strings.Join(row, ", ")+"]")
	}
	return "[" + strings.Join(rows, ", ") + "]"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Divides i")
	n := input.Get("n").Int()
	columns := input.Get("columns").Int()
	numbers := t.Grid("numbers", algoviz.MustParseJSON("{\"values\": "+layout(n, columns)+"}"))
	var rowLabels []string
	for r := 0; r < (n+columns-1)/columns; r++ {
		rowLabels = append(rowLabels, strconv.Itoa(r*columns))
	}
	var colLabels []string
	for c := 0; c < columns; c++ {
		colLabels = append(colLabels, strconv.Itoa(c+1)) // the number in a cell is its row label plus its column label
	}
	factors := t.Table("smallest factor", rowLabels, colLabels)
	primes := t.Array("primes", make([]int, primeCount(n)))
	primes.Extent(0, primes.Len())
	linearSieve(numbers, factors, primes, t, n)
	if input.Has("compare") && input.Get("compare").Bool() {
		t.Legend("frontier", "Crossed again")
		times := t.Table("Eratosthenes crossings", rowLabels, colLabels)
		eratosthenesCrossings(times, t, n)
	}
}
