// Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.
package euclidgcd

import "algoviz"

// gcd returns the largest number that divides both a and b. Neither may be negative.
func gcd(a, b int, t *algoviz.Tracer) int {
	// The picture: a, then b, then every remainder. Each is the remainder of the two before it.
	numbers := make([]int, 2+countDivisions(a, b))
	numbers[0] = a
	numbers[1] = b
	remainders := t.Array("remainders", numbers)
	i := 1 // remainders[i - 1] is a and remainders[i] is b
	remainders.Range("current pair", i-1, i)
	t.Set("a", a)
	t.Set("b", b)
	for b != 0 {
		remainder := a % b // whatever divides both a and b divides a % b too, and the other way round
		a = b
		b = remainder
		i++
		remainders.Set(i, b)
		remainders.Range("current pair", i-1, i)
		t.Set("a", a)
		t.Set("b", b)
	}
	remainders.Range("current pair", 0, -1)
	remainders.Mark(i-1, "path") // the last remainder that is not zero
	t.Set("gcd", a)
	return a
}

// countDivisions is how many divisions the algorithm makes for a and b, so that the picture has a
// place for each remainder.
func countDivisions(a, b int) int {
	count := 0
	for b != 0 {
		remainder := a % b
		a = b
		b = remainder
		count++
	}
	return count
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	gcd(input.Get("a").Int(), input.Get("b").Int(), t)
}
