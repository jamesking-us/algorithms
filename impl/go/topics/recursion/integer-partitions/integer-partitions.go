// Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.
package integerpartitions

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// countPartitions fills p(m, k), the number of partitions of m into parts no larger than k, for k <= m <= n.
func countPartitions(p *algoviz.Grid, n int) int {
	p.Set(0, 0, 1) // zero has one partition: the empty sum
	for m := 1; m <= n; m++ {
		p.Set(m, 0, 0) // a positive number cannot be made from no parts
		for k := 1; k <= m; k++ {
			// Either no part is as large as k, or one part is k and the rest is a partition of m - k.
			without := p.Get(m, k-1)
			rest := m - k
			withK := p.Get(rest, min(k, rest))
			p.Set(m, k, without+withK)
		}
	}
	p.Mark(n, n, "path")
	return p.Value(n, n)
}

// generate lists every way to finish the partition in picked: parts summing to rest, none larger than largest.
func generate(p *algoviz.Grid, t *algoviz.Tracer, parts *algoviz.Stack[int], picked *[]int, rest, largest int, found *[][]int) {
	t.Enter("partitions", "rest", rest, "largest", largest)
	p.Get(rest, largest) // how many partitions this call will list
	if rest == 0 {
		*found = append(*found, slices.Clone(*picked))
		t.Set("partitions listed", len(*found))
		var texts []string
		for _, v := range *picked {
			texts = append(texts, strconv.Itoa(v))
		}
		t.Set("latest", strings.Join(texts, " + "))
	}
	for part := largest; part >= 1; part-- {
		// Try the biggest next part first: that gives reverse lexicographic order.
		*picked = append(*picked, part)
		parts.Push(part)
		remaining := rest - part
		generate(p, t, parts, picked, remaining, min(part, remaining), found)
		*picked = (*picked)[:len(*picked)-1]
		parts.Pop()
	}
	t.Exit()
}

// partitions returns every partition of n, each as its parts from largest to smallest, in reverse
// lexicographic order.
func partitions(t *algoviz.Tracer, n int) [][]int {
	var rows, cols []string
	for m := 0; m <= n; m++ {
		rows = append(rows, "m="+strconv.Itoa(m))
		cols = append(cols, "k="+strconv.Itoa(m))
	}
	p := t.Table("counts", rows, cols) // counts[m][k] is p(m, k)
	t.Legend("path", "p(n): the number of partitions")
	countPartitions(p, n)
	parts := t.Stack("parts")
	var found [][]int
	var picked []int
	generate(p, t, parts, &picked, n, n, &found)
	return found
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	partitions(t, input.Get("n").Int())
}
