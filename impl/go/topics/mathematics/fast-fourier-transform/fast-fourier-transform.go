// Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th
// roots of 1, multiplying value by value, and turning the products back into coefficients.
package fastfouriertransform

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// values are complex numbers, kept as real and imaginary parts and drawn as points of the complex
// plane.
type values struct {
	name  string
	re    []float64
	im    []float64
	plane *algoviz.Plane
}

func newValues(name string, extent int, t *algoviz.Tracer) *values {
	e := strconv.Itoa(extent)
	return &values{name: name, plane: t.Plane(name, algoviz.MustParseJSON("{\"x_min\": "+strconv.Itoa(-extent)+
		", \"x_max\": "+e+", \"y_min\": "+strconv.Itoa(-extent)+", \"y_max\": "+e+
		", \"x_label\": \"real\", \"y_label\": \"imaginary\"}"))}
}

func (v *values) add(x, y float64) {
	v.re = append(v.re, x)
	v.im = append(v.im, y)
	v.plane.AddPoint(x, y, v.name+strconv.Itoa(len(v.re)-1), "dot")
}

func (v *values) size() int {
	return len(v.re)
}

func (v *values) set(k int, x, y float64) {
	v.re[k] = x
	v.im[k] = y
	v.plane.Move(k, x, y)
}

func (v *values) swap(i, j int) {
	x := v.re[i]
	y := v.im[i]
	v.set(i, v.re[j], v.im[j])
	v.set(j, x, y)
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// sizeBound: no value of the polynomial on the unit circle is larger than the sum of its
// coefficients' sizes.
func sizeBound(coefficients []int) int {
	total := 0
	for _, c := range coefficients {
		total += abs(c)
	}
	return total
}

// extent is half the width of a plane that holds values up to the bound, with a margin.
func extent(bound int) int {
	return bound + bound/4 + 1
}

// coefficients is a polynomial's coefficients, lowest power first, padded with zeros to n.
func coefficients(name string, given []int, n int, t *algoviz.Tracer) *values {
	v := newValues(name, extent(sizeBound(given)), t)
	for k := 0; k < n; k++ {
		if k < len(given) {
			v.add(float64(given[k]), 0.0)
		} else {
			v.add(0.0, 0.0)
		}
	}
	return v
}

// reorder moves every element to the index whose binary digits are those of its own index, reversed.
func reorder(v *values) {
	n := v.size()
	j := 0 // i with its bits reversed: counts upwards from the high bit instead of the low one
	for i := 1; i < n; i++ {
		bit := n / 2
		for j >= bit { // this bit of j is 1: clear it and carry into the next lower bit
			j -= bit
			bit /= 2
		}
		j += bit
		if i < j {
			v.swap(i, j)
		}
	}
}

func number(x float64) string { return strconv.FormatFloat(x, 'g', -1, 64) }

// networkDrawing is the butterfly network: a column of n nodes before the first stage and after
// each one, and its wires.
func networkDrawing(n int) algoviz.JSON {
	stages := 0
	for (1 << stages) < n {
		stages++
	}
	var nodes []string
	for stage := 0; stage <= stages; stage++ {
		for row := 0; row < n; row++ {
			x := 0.5
			if stages != 0 {
				x = 0.08 + 0.84*float64(stage)/float64(stages)
			}
			y := 0.5
			if n != 1 {
				y = 0.1 + 0.8*float64(row)/float64(n-1)
			}
			nodes = append(nodes, "{\"label\": \""+strconv.Itoa(row)+"\", \"x\": "+number(x)+", \"y\": "+number(y)+"}")
		}
	}
	var edges []string
	half := 1
	for stage := 0; stage < stages; stage++ {
		for row := 0; row < n; row++ {
			partner := row ^ half // the other end of its butterfly
			edges = append(edges, "["+strconv.Itoa(stage*n+row)+", "+strconv.Itoa((stage+1)*n+row)+"]")
			edges = append(edges, "["+strconv.Itoa(stage*n+partner)+", "+strconv.Itoa((stage+1)*n+row)+"]")
		}
		half *= 2
	}
	return algoviz.MustParseJSON("{\"directed\": true, \"nodes\": [" + strings.Join(nodes, ", ") +
		"], \"edges\": [" + strings.Join(edges, ", ") + "]}")
}

// transform replaces a polynomial's n coefficients by its values at the n-th roots of 1, in place.
// n must be a power of two.
//
// Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns
// the other way and every butterfly halves its results: that turns values back into coefficients.
func transform(v *values, invert bool, t *algoviz.Tracer, network *algoviz.Graph) {
	n := v.size()
	reorder(v)
	stage := 0
	for size := 2; size <= n; size *= 2 {
		half := size / 2
		for k := 0; k < half; k++ {
			// The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
			angle := 2.0 * fmath.Pi * float64(k) / float64(size)
			if invert {
				angle = -angle
			}
			wr := fmath.Cos(angle)
			wi := fmath.Sin(angle)
			sign := ""
			if invert {
				sign = "-"
			}
			t.Set("w", "e^("+sign+"2πi·"+strconv.Itoa(k)+"/"+strconv.Itoa(size)+")")
			for start := 0; start < n; start += size {
				i := start + k
				j := i + half
				v.plane.Pair(i, j)
				// i holds the value of the even-indexed half, j that of the odd-indexed half.
				ur := v.re[i]
				ui := v.im[i]
				vr := v.re[j]*wr - v.im[j]*wi // w times the value at j
				vi := v.re[j]*wi + v.im[j]*wr
				if invert {
					v.set(i, (ur+vr)*0.5, (ui+vi)*0.5)
					v.set(j, (ur-vr)*0.5, (ui-vi)*0.5)
				} else {
					v.set(i, ur+vr, ui+vi)
					v.set(j, ur-vr, ui-vi)
				}
				if network != nil {
					for _, row := range []int{i, j} {
						network.MarkEdge(stage*n+i, (stage+1)*n+row, "tree")
						network.MarkEdge(stage*n+j, (stage+1)*n+row, "tree")
					}
				}
			}
		}
		stage++
	}
	t.Set("w", nil)
}

// multiply returns the coefficients of the product of two polynomials, each given lowest power
// first.
func multiply(first, second []int, t *algoviz.Tracer) *algoviz.Array {
	length := len(first) + len(second) - 1
	n := 1
	for n < length {
		n *= 2
	}
	a := coefficients("a", first, n, t)
	b := coefficients("b", second, n, t)
	t.Note("The product has " + strconv.Itoa(length) + " coefficients, so both are padded with zeros to " + strconv.Itoa(n) + ", a power of two")

	t.Note("Transform a: reorder by reversed binary index, then combine pairs, stage by stage")
	transform(a, false, t, nil)
	t.Note("Transform b in the same way")
	transform(b, false, t, nil)

	t.Note("Multiply value by value: these are the values of the product at the same points")
	c := newValues("c", extent(sizeBound(first)*sizeBound(second)), t) // no value of the product is larger
	for k := 0; k < n; k++ {
		c.add(a.re[k]*b.re[k]-a.im[k]*b.im[k],
			a.re[k]*b.im[k]+a.im[k]*b.re[k])
	}

	t.Note("Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end")
	transform(c, true, t, nil)
	t.Note("Every value now lies on the real axis, up to rounding error: round each to a whole number")
	product := t.Array("product", make([]int, length))
	for k := 0; k < length; k++ {
		product.Set(k, int(math.Floor(c.re[k]+0.5)))
	}
	return product
}

// digits is the decimal digits of x, the units first.
func digits(x int) []int {
	result := []int{x % 10}
	x /= 10
	for x > 0 {
		result = append(result, x%10)
		x /= 10
	}
	return result
}

// multiplyNumbers returns x times y, multiplying their digits as the coefficients of two
// polynomials in 10.
func multiplyNumbers(x, y int, t *algoviz.Tracer) int {
	units := digits(x)
	first := make([]int, len(units)+1) // one more digit, a zero, so that the last carry has a place to go
	copy(first, units)
	product := multiply(first, digits(y), t)
	t.Note("Each coefficient is a sum of digit products. Carry the tens upwards to get the digits")
	carry := 0
	for i := 0; i < product.Len(); i++ {
		total := product.Get(i) + carry
		product.Set(i, total%10)
		carry = total / 10
		t.Set("carry", carry)
	}
	result := 0
	for i := product.Len() - 1; i >= 0; i-- {
		result = result*10 + product.Peek(i)
	}
	t.Set("product", result)
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	if input.Has("x") {
		multiplyNumbers(input.Get("x").Int(), input.Get("y").Int(), t)
	} else if input.Has("values") {
		given := input.Get("values").Ints()
		n := len(given)
		v := coefficients("a", given, n, t)
		network := t.Graph("network", networkDrawing(n))
		t.Note("Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly")
		transform(v, false, t, network)
		t.Note("Entry k now holds the value of the polynomial at the k-th of the " + strconv.Itoa(n) + " roots of 1")
	} else {
		multiply(input.Get("a").Ints(), input.Get("b").Ints(), t)
	}
}
