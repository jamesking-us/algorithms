// Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.
package matrixchainmultiplication

import (
	"strconv"

	"algoviz"
)

// solve takes matrix k (counting from 0) to have dims[k] rows and dims[k + 1] columns. It returns
// the fewest scalar multiplications for the chain, and an order that achieves it, written with
// brackets.
func solve(dims []int, t *algoviz.Tracer) (int, string) {
	n := len(dims) - 1
	var names, rowLabels []string
	for k := 0; k < n; k++ {
		names = append(names, string(rune('A'+k))) // the matrices are called A, B, C, ...
		rowLabels = append(rowLabels, names[k]+" "+strconv.Itoa(dims[k])+"x"+strconv.Itoa(dims[k+1]))
	}
	dp := t.Table("dp", rowLabels, names) // dp[i][j]: the cheapest way to multiply matrices i..j
	split := make([][]int, n)             // where that cheapest way makes its last multiplication
	for i := range split {
		split[i] = make([]int, n)
	}
	for i := 0; i < n; i++ {
		dp.Set(i, i, 0) // a single matrix needs no multiplication
	}

	for length := 2; length <= n; length++ {
		t.Set("chain length", length)
		for i := 0; i+length <= n; i++ {
			j := i + length - 1
			best := -1
			for k := i; k < j; k++ {
				left := dp.Get(i, k)
				right := dp.Get(k+1, j)
				cost := left + right + dims[i]*dims[k+1]*dims[j+1]
				if best == -1 || cost < best {
					best = cost
					split[i][j] = k
				}
			}
			dp.Set(i, j, best)
		}
	}
	cheapest := dp.Value(0, n-1)
	t.Set("cost", cheapest)
	order := parenthesize(dp, split, names, 0, n-1)
	t.Set("order", order)
	return cheapest, order
}

// parenthesize marks the subchains that the best order multiplies, and writes that order with brackets.
func parenthesize(dp *algoviz.Grid, split [][]int, names []string, i, j int) string {
	if i == j {
		return names[i]
	}
	dp.Mark(i, j, "path")
	k := split[i][j]
	left := parenthesize(dp, split, names, i, k)
	right := parenthesize(dp, split, names, k+1, j)
	return "(" + left + " " + right + ")"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("dims").Ints(), t)
}
