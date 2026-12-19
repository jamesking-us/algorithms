// Gaussian elimination: solve a system of linear equations by clearing one column at a time, in
// whole numbers.
package gaussianelimination

import (
	"strconv"

	"algoviz"
)

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// swapRows exchanges two equations. The system keeps the same solutions.
func swapRows(m *algoviz.Grid, a, b int) {
	for j := 0; j < m.Cols(); j++ {
		upper := m.Value(a, j)
		lower := m.Value(b, j)
		m.Set(a, j, lower)
		m.Set(b, j, upper)
	}
}

// fractionText is the fraction in lowest terms, such as -3/2, or as a whole number when the
// denominator is 1.
func fractionText(numerator, denominator int) string {
	a, b := abs(numerator), abs(denominator)
	for b != 0 {
		rest := a % b
		a = b
		b = rest
	}
	sign := 1
	if (numerator < 0) != (denominator < 0) {
		sign = -1
	}
	top, bottom := sign*(abs(numerator)/a), abs(denominator)/a
	if bottom == 1 {
		return strconv.Itoa(top)
	}
	return strconv.Itoa(top) + "/" + strconv.Itoa(bottom)
}

// solve solves n equations in n unknowns. Row i of m holds the coefficients of equation i, then its
// right-hand side. It returns the unknowns as fractions in lowest terms, or nil if the equations do
// not have exactly one solution. Every step stays in whole numbers (Bareiss's form of elimination),
// so nothing is rounded.
func solve(m *algoviz.Grid, names []string, t *algoviz.Tracer) []string {
	n := m.Rows()
	previous := 1 // the pivot of the step before; every entry a step computes is divisible by it
	for k := 0; k < n; k++ {
		// Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
		pivotRow := k
		largest := abs(m.Get(k, k))
		for i := k + 1; i < n; i++ {
			size := abs(m.Get(i, k))
			if size > largest {
				pivotRow = i
				largest = size
			}
		}
		if largest == 0 {
			for i := k; i < n; i++ {
				m.Mark(i, k, "rejected")
			}
			t.Note("No equation is left to fix " + names[k] + ": the system does not have exactly one solution")
			return nil
		}
		if pivotRow != k {
			t.Note("Swap rows " + strconv.Itoa(k+1) + " and " + strconv.Itoa(pivotRow+1) + " to bring " +
				strconv.Itoa(m.Value(pivotRow, k)) + " onto the diagonal")
			swapRows(m, k, pivotRow)
		}
		m.Mark(k, k, "pivot")
		pivot := m.Value(k, k)

		// Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
		for i := k + 1; i < n; i++ {
			factor := m.Get(i, k)
			for j := k + 1; j <= n; j++ {
				above := m.Get(k, j)
				here := m.Get(i, j)
				m.Set(i, j, (pivot*here-factor*above)/previous) // the division leaves no remainder
			}
			m.Set(i, k, 0)
		}
		previous = pivot
	}

	// Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
	common := m.Value(n-1, n-1)
	numerators := make([]int, n) // unknown i is numerators[i] / common
	solution := make([]string, n)
	for i := n - 1; i >= 0; i-- {
		total := common * m.Get(i, n)
		for j := i + 1; j < n; j++ {
			total -= m.Get(i, j) * numerators[j] // move the unknowns already found to the right-hand side
		}
		numerators[i] = total / m.Get(i, i) // again without remainder
		m.Mark(i, i, "done")
		solution[i] = fractionText(numerators[i], common)
		t.Set(names[i], solution[i])
	}
	return solution
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	system := input.Get("system")
	m := t.Grid("matrix", system)
	names := system.Get("col_labels").Strs()
	solve(m, names, t)
}
