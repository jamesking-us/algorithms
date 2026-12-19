// Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.
package fibonacci

import "algoviz"

// unknown is a memo slot whose answer has not been computed yet.
const unknown = -1

// naive follows the definition directly. Nothing is remembered, so subproblems are solved repeatedly.
func naive(n int, calls *algoviz.Array, t *algoviz.Tracer) int {
	t.Enter("fib", "n", n)
	calls.Set(n, calls.Peek(n)+1) // tally how often each subproblem is solved
	var result int
	if n < 2 {
		result = n
	} else {
		a := naive(n-1, calls, t)
		b := naive(n-2, calls, t)
		result = a + b
	}
	t.Exit()
	return result
}

// memoized is the same recursion, but each answer is written in the memo and looked up from then on.
func memoized(n int, memo *algoviz.Array, t *algoviz.Tracer) int {
	t.Enter("fib_memo", "n", n)
	result := memo.Get(n)
	if result == unknown {
		if n < 2 {
			result = n
		} else {
			a := memoized(n-1, memo, t)
			b := memoized(n-2, memo, t)
			result = a + b
		}
		memo.Set(n, result)
	}
	t.Exit()
	return result
}

// tabulated uses no recursion: it fills the table from the smallest subproblems upwards.
func tabulated(n int, t *algoviz.Tracer) int {
	table := t.Array("table", make([]int, n+1))
	table.Set(0, 0)
	if n >= 1 {
		table.Set(1, 1)
	}
	for i := 2; i <= n; i++ {
		a := table.Get(i - 1)
		b := table.Get(i - 2)
		table.Set(i, a+b)
	}
	answer := table.Get(n)
	table.Mark(n, "path")
	return answer
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	n := input.Get("n").Int()
	calls := t.Array("calls", make([]int, n+1))
	naive(n, calls, t)
	t.Note("Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.")
	unknowns := make([]int, n+1)
	for i := range unknowns {
		unknowns[i] = unknown
	}
	memo := t.Array("memo", unknowns)
	memoized(n, memo, t)
	t.Note("Last: no recursion at all. Fill a table from the smallest subproblem up.")
	answer := tabulated(n, t)
	t.Set("answer", answer)
}
