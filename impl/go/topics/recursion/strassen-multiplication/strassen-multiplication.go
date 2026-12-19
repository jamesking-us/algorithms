// Strassen multiplication: multiply two matrices with seven half-size products instead of eight.
package strassenmultiplication

import (
	"strconv"

	"algoviz"
)

// products: the seven products, written with the quarters of the two matrices a call is given.
var products = []string{
	"(A11 + A22) × (B11 + B22)",
	"(A21 + A22) × B11",
	"A11 × (B12 − B22)",
	"A22 × (B21 − B11)",
	"(A11 + A12) × B22",
	"(A21 − A11) × (B11 + B12)",
	"(A12 − A22) × (B21 + B22)",
}

// quarters of the result, in reading order: C11, C12, C21, C22.
var quarters = []string{"M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"}

type matrix = [][]int

// strassen is one multiplication, drawn as the tree of the calls it makes.
type strassen struct {
	t               *algoviz.Tracer
	calls           *algoviz.Nodes
	multiplications int  // how many products of two numbers have been needed
	explained       bool // whether the note about undrawn products has been given
}

func newStrassen(t *algoviz.Tracer) *strassen {
	return &strassen{t: t, calls: t.Nodes("calls", "tree")}
}

func square(n int) matrix {
	m := make(matrix, n)
	for r := range m {
		m[r] = make([]int, n)
	}
	return m
}

func add(x, y matrix) matrix {
	n := len(x)
	sum := square(n)
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			sum[r][c] = x[r][c] + y[r][c]
		}
	}
	return sum
}

func subtract(x, y matrix) matrix {
	n := len(x)
	difference := square(n)
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			difference[r][c] = x[r][c] - y[r][c]
		}
	}
	return difference
}

// quarter is the quarter of x whose first cell is (top, left).
func quarter(x matrix, top, left int) matrix {
	half := len(x) / 2
	part := square(half)
	for r := 0; r < half; r++ {
		for c := 0; c < half; c++ {
			part[r][c] = x[top+r][left+c]
		}
	}
	return part
}

// join puts four quarters back together.
func join(c11, c12, c21, c22 matrix) matrix {
	half := len(c11)
	whole := square(2 * half)
	for r := 0; r < half; r++ {
		for c := 0; c < half; c++ {
			whole[r][c] = c11[r][c]
			whole[r][half+c] = c12[r][c]
			whole[half+r][c] = c21[r][c]
			whole[half+r][half+c] = c22[r][c]
		}
	}
	return whole
}

// multiply returns a times b. Both are n by n, and n is a power of two. node is this call's node
// in the tree, or nil if the call is not drawn.
func (s *strassen) multiply(a, b matrix, node *algoviz.Node) matrix {
	n := len(a)
	if n == 1 {
		s.multiplications++
		return matrix{{a[0][0] * b[0][0]}} // the base case: one multiplication of two numbers
	}
	half := n / 2
	a11, a12, a21, a22 := quarter(a, 0, 0), quarter(a, 0, half), quarter(a, half, 0), quarter(a, half, half)
	b11, b12, b21, b22 := quarter(b, 0, 0), quarter(b, 0, half), quarter(b, half, 0), quarter(b, half, half)
	m1 := s.product(1, add(a11, a22), add(b11, b22), node)
	m2 := s.product(2, add(a21, a22), b11, node)
	m3 := s.product(3, a11, subtract(b12, b22), node)
	m4 := s.product(4, a22, subtract(b21, b11), node)
	m5 := s.product(5, add(a11, a12), b22, node)
	m6 := s.product(6, subtract(a21, a11), add(b11, b12), node)
	m7 := s.product(7, subtract(a12, a22), add(b21, b22), node)
	c11 := add(subtract(add(m1, m4), m5), m7)
	c12 := add(m3, m5)
	c21 := add(m2, m4)
	c22 := add(add(subtract(m1, m2), m3), m6)
	return join(c11, c12, c21, c22)
}

// product returns x times y, which is product M-number of the call drawn at parent.
//
// The first product of a drawn call is drawn in full. Each of the other six is a single
// node: it is computed in the same way, without drawing the calls below it.
func (s *strassen) product(number int, x, y matrix, parent *algoviz.Node) matrix {
	if parent == nil {
		return s.multiply(x, y, nil)
	}
	name := "M" + strconv.Itoa(number)
	s.t.Set(name, products[number-1])
	node := s.calls.Create(len(x), name)
	parent.SetChild(strconv.Itoa(number), node)
	return s.call(node, x, y, number == 1)
}

// call runs the call drawn at node and returns x times y. Its own seven products are drawn only if inFull.
func (s *strassen) call(node *algoviz.Node, x, y matrix, inFull bool) matrix {
	t := s.t
	n := len(x)
	if n == 1 {
		t.Enter("multiply", "a", x[0][0], "b", y[0][0])
	} else {
		t.Enter("multiply", "n", n)
		if !inFull && !s.explained {
			s.explained = true
			t.Note("From here on a product of two matrices is a single node. It makes seven products " +
				"of its own in the same way, and only the count of multiplications shows them")
		}
	}
	node.Mark("active")
	var drawn *algoviz.Node
	if inFull {
		drawn = node
	}
	result := s.multiply(x, y, drawn)
	if n == 1 {
		node.Note(strconv.Itoa(result[0][0]))
	}
	node.Mark("done")
	if n == 1 || !inFull {
		t.Set("multiplications", s.multiplications) // otherwise the calls below have shown it already
	}
	t.Exit()
	return result
}

// valuesOf gives the numbers of a table in the standard input shape.
func valuesOf(table algoviz.JSON) matrix {
	var values matrix
	for _, row := range table.Get("values").Items() {
		values = append(values, row.Ints())
	}
	return values
}

// multiplyTables returns the product of two n by n matrices of integers, where n is a power of
// two. a and b are tables in the standard input shape: values and the labels of the rows and columns.
func multiplyTables(a, b algoviz.JSON, t *algoviz.Tracer) matrix {
	aValues := valuesOf(a)
	bValues := valuesOf(b)
	n := len(aValues)
	var labels []string
	for k := 0; k < n; k++ {
		labels = append(labels, strconv.Itoa(k+1))
	}
	t.Grid("A", a)
	t.Grid("B", b)
	c := t.Table("C", labels, labels)
	t.Set("schoolbook multiplications", n*n*n)

	work := newStrassen(t)
	root := work.calls.Create(n, "A×B")
	product := work.call(root, aValues, bValues, true)

	if n == 1 {
		c.Set(0, 0, product[0][0])
		return product
	}
	half := n / 2
	for k := 0; k < 4; k++ {
		top := half * (k / 2)
		left := half * (k % 2)
		t.Set("C"+strconv.Itoa(k/2+1)+strconv.Itoa(k%2+1), quarters[k])
		for r := top; r < top+half; r++ {
			for col := left; col < left+half; col++ {
				c.Set(r, col, product[r][col])
			}
		}
	}
	return product
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	multiplyTables(input.Get("a"), input.Get("b"), t)
}
