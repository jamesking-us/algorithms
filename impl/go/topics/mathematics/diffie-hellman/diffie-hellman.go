// Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.
package diffiehellman

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	colP = 0 // the columns of the public table: what an eavesdropper sees
	colG = 1
	colA = 2
	colB = 3
)

const (
	secretCol   = 0 // the columns of the parties table
	sendsCol    = 1
	receivesCol = 2
	sharedCol   = 3
)

const (
	alice = 0 // its rows
	bob   = 1
)

// binaryDigits is the bits of n as they are written in binary: the most significant first.
func binaryDigits(n int) []int {
	var digits []int
	digits = append(digits, n%2)
	n /= 2
	for n > 0 {
		digits = append(digits, n%2)
		n /= 2
	}
	slices.Reverse(digits)
	return digits
}

// bitsOf makes a table of the bits of an exponent, the most significant on the left.
func bitsOf(exponent int, name string, t *algoviz.Tracer) *algoviz.Grid {
	digits := binaryDigits(exponent)
	var values, places []string // the bit under k is worth 2^k
	for i := 0; i < len(digits); i++ {
		values = append(values, strconv.Itoa(digits[i]))
		places = append(places, "\""+strconv.Itoa(len(digits)-1-i)+"\"")
	}
	return t.Grid("bits of "+name, algoviz.MustParseJSON("{\"values\": [["+strings.Join(values, ", ")+
		"]], \"row_labels\": [\""+name+"\"], \"col_labels\": ["+strings.Join(places, ", ")+"]}"))
}

// powerMod returns base to the power whose bits are in the table, modulo modulus, squaring once for each bit.
// The modulus must be below 2^31, so that every product is below 2^62.
func powerMod(base int, bits *algoviz.Grid, modulus int, t *algoviz.Tracer) int {
	count := bits.Cols()
	for i := 0; i < count; i++ {
		if bits.Value(0, i) == 1 {
			bits.Mark(0, i, "idle") // clear the marks left by an earlier use of the same exponent
		}
	}
	result := 1 % modulus
	square := base % modulus // the base to the power 1, then 2, 4, 8, ...
	t.Set("result", result)
	t.Set("square", square)
	for i := count - 1; i >= 0; i-- { // from the least significant bit
		if bits.Get(0, i) == 1 {
			result = result * square % modulus // this power of two is part of the exponent
			bits.Mark(0, i, "path")
			t.Set("result", result)
		}
		if i > 0 { // after the last bit, another square would never be used
			square = square * square % modulus
			t.Set("square", square)
		}
	}
	t.Set("square", nil)
	t.Set("result", nil)
	return result
}

// exchange runs the exchange. p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret
// exponents, from 1 to p - 2. It returns the table of what was sent in the open, and the shared secret.
func exchange(p, g, a, b int, t *algoviz.Tracer) (*algoviz.Grid, int) {
	open := t.Table("public", []string{"sent"}, []string{"p", "g", "A", "B"})
	open.Set(0, colP, p)
	open.Set(0, colG, g)
	parties := t.Table("parties", []string{"Alice", "Bob"}, []string{"secret", "sends", "receives", "shared"})
	parties.Set(alice, secretCol, a)
	parties.Set(bob, secretCol, b)
	bitsA := bitsOf(a, "a", t)
	bitsB := bitsOf(b, "b", t)

	t.Note("Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem")
	aPublic := powerMod(g, bitsA, p, t)
	parties.Set(alice, sendsCol, aPublic)
	open.Set(0, colA, aPublic)
	t.Note("Bob sends B = g^b mod p")
	bPublic := powerMod(g, bitsB, p, t)
	parties.Set(bob, sendsCol, bPublic)
	open.Set(0, colB, bPublic)

	parties.Set(alice, receivesCol, bPublic)
	parties.Set(bob, receivesCol, aPublic)
	t.Note("Alice raises B to her secret a: (g^b)^a = g^(a·b)")
	aliceSecret := powerMod(bPublic, bitsA, p, t)
	parties.Set(alice, sharedCol, aliceSecret)
	t.Note("Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number")
	bobSecret := powerMod(aPublic, bitsB, p, t)
	parties.Set(bob, sharedCol, bobSecret)
	parties.Mark(alice, sharedCol, "path")
	parties.Mark(bob, sharedCol, "path")
	return open, aliceSecret
}

// eavesdrop finds the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p.
func eavesdrop(open *algoviz.Grid, t *algoviz.Tracer) int {
	p := open.Get(0, colP)
	g := open.Get(0, colG)
	aPublic := open.Get(0, colA)
	t.Note("An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = " + strconv.Itoa(aPublic))
	var exponents []string
	for x := 1; x < p; x++ {
		exponents = append(exponents, strconv.Itoa(x))
	}
	tries := t.Table("g^x", []string{"g^x"}, exponents)
	value := 1
	x := 0
	for { // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
		x++
		value = value * g % p
		tries.Set(0, x-1, value)
		if value == aPublic {
			break
		}
	}
	tries.Mark(0, x-1, "target")
	t.Note("g^" + strconv.Itoa(x) + " = A, so " + strconv.Itoa(x) + " does the work of Alice's secret: raise B to it")
	bPublic := open.Get(0, colB)
	bitsX := bitsOf(x, "x", t)
	secret := powerMod(bPublic, bitsX, p, t)
	t.Set("overheard secret", secret)
	return secret
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	open, _ := exchange(input.Get("p").Int(), input.Get("g").Int(), input.Get("a").Int(), input.Get("b").Int(), t)
	if input.Has("eavesdrop") && input.Get("eavesdrop").Bool() {
		eavesdrop(open, t)
	}
}
