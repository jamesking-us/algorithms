// Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//
// Two tables over the stretches of the expression: the ways each stretch can be true, and false.
package booleanparenthesization

import (
	"strconv"

	"algoviz"
)

// countTrue takes an expression that alternates operands (T, F) and operators (& | ^), starting and
// ending with an operand.
func countTrue(expression *algoviz.Text, t *algoviz.Tracer) int {
	n := (expression.Len() + 1) / 2 // operand k is at position 2k, the operator after it at 2k + 1
	var names []string
	for k := 0; k < n; k++ {
		names = append(names, string(expression.Peek(2*k))+strconv.Itoa(k+1))
	}
	whenTrue := t.Table("true", names, names)   // true[i][j]: the ways operands i..j can be bracketed to give T
	whenFalse := t.Table("false", names, names) // false[i][j]: the same for F

	for i := 0; i < n; i++ {
		if expression.Get(2*i) == 'T' {
			whenTrue.Set(i, i, 1)
			whenFalse.Set(i, i, 0)
		} else {
			whenTrue.Set(i, i, 0)
			whenFalse.Set(i, i, 1)
		}
	}

	for length := 2; length <= n; length++ {
		for i := 0; i+length <= n; i++ {
			j := i + length - 1
			expression.Range("stretch", 2*i, 2*j)
			waysTrue := 0
			waysFalse := 0
			for k := i; k < j; k++ {
				// The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
				op := expression.Get(2*k + 1)
				leftTrue := whenTrue.Get(i, k)
				leftFalse := whenFalse.Get(i, k)
				rightTrue := whenTrue.Get(k+1, j)
				rightFalse := whenFalse.Get(k+1, j)
				both := (leftTrue + leftFalse) * (rightTrue + rightFalse) // every pairing of the two sides
				switch op {
				case '&':
					waysTrue += leftTrue * rightTrue
					waysFalse += both - leftTrue*rightTrue
				case '|':
					waysTrue += both - leftFalse*rightFalse
					waysFalse += leftFalse * rightFalse
				default: // '^'
					waysTrue += leftTrue*rightFalse + leftFalse*rightTrue
					waysFalse += leftTrue*rightTrue + leftFalse*rightFalse
				}
			}
			whenTrue.Set(i, j, waysTrue)
			whenFalse.Set(i, j, waysFalse)
		}
	}
	expression.Range("stretch", 1, 0)
	whenTrue.Mark(0, n-1, "done")
	t.Set("ways to get true", whenTrue.Value(0, n-1))
	return whenTrue.Value(0, n-1)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	countTrue(t.Text("expression", input.Get("expression").Str()), t)
}
