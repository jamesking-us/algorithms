// Ackermann function: a total, computable function that grows faster than any primitive recursive one.
package ackermannfunction

import (
	"strconv"

	"algoviz"
)

// ackermann evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is.
type ackermann struct {
	values *algoviz.Grid // values[m][n] = A(m, n), written each time a call returns it
	depth  *algoviz.Plot
	t      *algoviz.Tracer
	calls  int
}

func (k *ackermann) a(m, n, level int) int {
	t := k.t
	t.Enter("A", "m", m, "n", n)
	k.calls++
	t.Set("calls", k.calls)
	k.depth.Add("stack depth", float64(k.calls), float64(level))
	var result int
	if m == 0 {
		result = n + 1
	} else if n == 0 {
		result = k.a(m-1, 1, level+1)
	} else {
		inner := k.a(m, n-1, level+1) // the inner call must finish before the outer can start
		result = k.a(m-1, inner, level+1)
	}
	k.values.Set(m, n, result)
	t.Exit()
	return result
}

// widestN is A(m, n), untraced, keeping in widest the largest second argument of any call. It sizes the table.
func widestN(m, n int, widest *int) int {
	*widest = max(*widest, n)
	if m == 0 {
		return n + 1
	}
	if n == 0 {
		return widestN(m-1, 1, widest)
	}
	inner := widestN(m, n-1, widest)
	return widestN(m-1, inner, widest)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	m := input.Get("m").Int()
	n := input.Get("n").Int()
	widest := 0
	widestN(m, n, &widest)
	var rows, cols []string
	for r := 0; r <= m; r++ {
		rows = append(rows, "m="+strconv.Itoa(r))
	}
	for c := 0; c <= widest; c++ {
		cols = append(cols, strconv.Itoa(c))
	}
	values := t.Table("values", rows, cols)
	depth := t.Plot("depth", []string{"stack depth"}, "call", "depth")
	k := &ackermann{values: values, depth: depth, t: t}
	result := k.a(m, n, 1)
	values.Mark(m, n, "done")
	t.Set("A", result)
}
