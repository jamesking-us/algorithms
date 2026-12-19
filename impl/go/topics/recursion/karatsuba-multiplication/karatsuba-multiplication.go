// Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.
package karatsubamultiplication

import (
	"strconv"
	"strings"

	"algoviz"
)

// karatsuba is one multiplication, drawn as the tree of the calls it makes.
type karatsuba struct {
	t               *algoviz.Tracer
	calls           *algoviz.Nodes
	multiplications int // how many products of two single digits have been needed
}

func newKaratsuba(t *algoviz.Tracer) *karatsuba {
	return &karatsuba{t: t, calls: t.Nodes("calls", "tree")}
}

// digits is how many decimal digits x has. Zero has one.
func digits(x int) int {
	count := 1
	for x >= 10 {
		x /= 10
		count++
	}
	return count
}

// powerOfTen is ten to the power exponent.
func powerOfTen(exponent int) int {
	power := 1
	for k := 0; k < exponent; k++ {
		power *= 10
	}
	return power
}

// splitText is x with a bar before its last half digits: 1234 with half 2 is 12|34.
func splitText(x, half int) string {
	low := strconv.Itoa(x % powerOfTen(half))
	return strconv.Itoa(x/powerOfTen(half)) + "|" + strings.Repeat("0", half-len(low)) + low
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// multiply returns x times y, hanging the call's node under parent (if any), as child number part.
// Neither may be negative, and both must be below 10^8.
func (k *karatsuba) multiply(x, y int, parent *algoviz.Node, part string) int {
	t := k.t
	if x == 0 || y == 0 {
		return 0 // nothing to multiply, so nothing is drawn
	}
	t.Enter("multiply", "x", x, "y", y)
	size := max(digits(x), digits(y))
	if size == 1 {
		leaf := k.calls.Create(1, strconv.Itoa(x)+"×"+strconv.Itoa(y))
		if parent != nil {
			parent.SetChild(part, leaf)
		}
		single := x * y // the base case: one multiplication of two digits
		k.multiplications++
		leaf.Note(strconv.Itoa(single))
		leaf.Mark("done")
		t.Set("multiplications", k.multiplications)
		t.Exit()
		return single
	}

	node := k.calls.Create(size)
	if parent != nil {
		parent.SetChild(part, node)
	}
	half := size / 2
	scale := powerOfTen(half)
	a, b := x/scale, x%scale // x = a·scale + b
	c, d := y/scale, y%scale // y = c·scale + d
	node.Note(splitText(x, half) + " × " + splitText(y, half))
	node.Mark("active")
	high := k.multiply(a, c, node, "1")
	low := k.multiply(b, d, node, "2")
	// (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
	cross := k.multiply(abs(a-b), abs(c-d), node, "3")
	if (a < b) != (c < d) {
		cross = -cross // the two differences have opposite signs
	}
	middle := high + low - cross
	product := high*scale*scale + middle*scale + low
	sign := "+"
	if cross >= 0 {
		sign = "−"
	}
	t.Note(strconv.Itoa(x) + " × " + strconv.Itoa(y) + " = " + strconv.Itoa(high) + " × " + strconv.Itoa(scale*scale) +
		" + (" + strconv.Itoa(high) + " + " + strconv.Itoa(low) + " " + sign + " " +
		strconv.Itoa(abs(cross)) + ") × " + strconv.Itoa(scale) + " + " + strconv.Itoa(low))
	node.Note(strconv.Itoa(product))
	node.Mark("done")
	t.Exit()
	return product
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	x := input.Get("x").Int()
	y := input.Get("y").Int()
	t.Set("schoolbook multiplications", digits(x)*digits(y))
	product := newKaratsuba(t).multiply(x, y, nil, "")
	t.Set("product", strconv.Itoa(product))
}
