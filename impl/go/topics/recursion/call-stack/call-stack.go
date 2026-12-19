// Recursion and the call stack: two small recursive functions, watched one call at a time.
package callstack

import "algoviz"

// factorial: n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned.
func factorial(n int, results *algoviz.Array, t *algoviz.Tracer) int {
	t.Enter("factorial", "n", n)
	results.Pointer("n", n)
	var result int
	if n == 0 {
		result = 1 // the base case: no further call
	} else {
		smaller := factorial(n-1, results, t)
		results.Pointer("n", n)
		result = n * smaller // this multiplication had to wait for the call to return
	}
	results.Set(n, result)
	t.Exit()
	return result
}

// sumFrom is the sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned.
func sumFrom(values *algoviz.Array, i int, sums *algoviz.Array, t *algoviz.Tracer) int {
	t.Enter("sum_from", "i", i)
	sums.Pointer("i", i)
	var result int
	if i == values.Len() {
		result = 0 // the base case: nothing is left to add
	} else {
		first := values.Get(i)
		rest := sumFrom(values, i+1, sums, t)
		sums.Pointer("i", i)
		result = first + rest // this addition had to wait for the call to return
	}
	sums.Set(i, result)
	t.Exit()
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Has("n") {
		n := input.Get("n").Int()
		answer := factorial(n, t.Array("results", make([]int, n+1)), t)
		t.Set("factorial", answer)
	}
	if input.Has("values") {
		values := t.Array("values", input.Get("values").Ints())
		answer := sumFrom(values, 0, t.Array("sums", make([]int, values.Len()+1)), t)
		t.Set("sum", answer)
	}
}
