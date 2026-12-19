// RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by
// raising numbers to powers modulo n.
package rsa

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const colP, colQ, colN, colPhi, colE, colD = 0, 1, 2, 3, 4, 5 // the columns of the key
const quotient, remainder, multiple = 0, 1, 2                 // the columns of the Euclid table

// key: the public key is n and e; the private key is n and d.
type key struct {
	table   *algoviz.Grid
	n, e, d int
}

func gcd(a, b int) int {
	for b != 0 {
		r := a % b
		a = b
		b = r
	}
	return a
}

// countDivisions is how many divisions Euclid's algorithm makes for a and b, so that the table has
// a row for each.
func countDivisions(a, b int) int {
	count := 0
	for b != 0 {
		r := a % b
		a = b
		b = r
		count++
	}
	return count
}

// inverse returns the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean
// algorithm. e and phi must share no factor. Only the multiple of e is kept: every row has
// r ≡ e·y, modulo phi.
func inverse(e, phi int, t *algoviz.Tracer) int {
	rows := countDivisions(phi, e) + 2
	var rowLabels []string
	for i := 0; i < rows; i++ {
		rowLabels = append(rowLabels, strconv.Itoa(i))
	}
	table := t.Table("euclid", rowLabels, []string{"q", "r", "y"})
	oldR, oldY := phi, 0 // phi ≡ e·0
	table.Set(0, remainder, oldR)
	table.Set(0, multiple, oldY)
	r, y := e, 1 // e ≡ e·1
	table.Set(1, remainder, r)
	table.Set(1, multiple, y)
	i := 1 // the row that holds r and y
	for r != 0 {
		q := oldR / r
		// The row before, minus q times this row: the congruence stays true.
		nextR := oldR - q*r
		oldR = r
		r = nextR
		nextY := oldY - q*y
		oldY = y
		y = nextY
		i++
		table.Set(i, quotient, q)
		table.Set(i, remainder, r)
		table.Set(i, multiple, y)
	}
	// The last remainder before 0 is the common divisor, 1, so 1 ≡ e·oldY.
	table.Mark(i-1, remainder, "path")
	table.Mark(i-1, multiple, "path")
	d := oldY
	if d < 0 {
		d += phi // the same number modulo phi, brought into the range 0 to phi - 1
	}
	t.Note(strconv.Itoa(e) + " × " + strconv.Itoa(d) + " leaves 1 when divided by " + strconv.Itoa(phi) + ": d = " + strconv.Itoa(d))
	return d
}

// makeKey makes a key. p and q must be different odd primes with a product below 2^31. If e shares
// a factor with (p - 1)(q - 1), the next odd numbers are tried.
func makeKey(p, q, e int, t *algoviz.Tracer) key {
	k := t.Table("key", []string{"key"}, []string{"p", "q", "n", "φ", "e", "d"})
	k.Set(0, colP, p)
	k.Set(0, colQ, q)
	n := p * q
	k.Set(0, colN, n)
	phi := (p - 1) * (q - 1) // how many numbers below n share no factor with n
	k.Set(0, colPhi, phi)
	t.Note("For every m below n and every k, m to the power k·" + strconv.Itoa(phi) + " + 1 leaves m when divided by n")
	common := gcd(e, phi)
	for common != 1 {
		t.Note(strconv.Itoa(e) + " and " + strconv.Itoa(phi) + " share the factor " + strconv.Itoa(common) + ", so " +
			strconv.Itoa(e) + " has no inverse modulo " + strconv.Itoa(phi) + ": try " + strconv.Itoa(e+2))
		e += 2
		common = gcd(e, phi)
	}
	k.Set(0, colE, e)
	d := inverse(e, phi, t)
	k.Set(0, colD, d)
	// e·d = k·phi + 1, so raising to e and then to d gives back what was there.
	for _, column := range []int{colN, colE} {
		k.Mark(0, column, "done")
	}
	k.Mark(0, colD, "path")
	t.Note("Publish n = " + strconv.Itoa(n) + " and e = " + strconv.Itoa(e) + "; keep d secret. Without p and q, finding d means factoring n")
	return key{k, n, e, d}
}

// binaryDigits returns the bits of n as they are written in binary: the most significant first.
func binaryDigits(n int) []int {
	digits := []int{n % 2}
	n /= 2
	for n > 0 {
		digits = append(digits, n%2)
		n /= 2
	}
	slices.Reverse(digits)
	return digits
}

// powerMod returns base to the power exponent, modulo modulus, squaring once for each bit of the
// exponent. The modulus must be below 2^31, so that every product is below 2^62.
func powerMod(base, exponent, modulus int, name string, t *algoviz.Tracer) int {
	digits := binaryDigits(exponent)
	var values []string
	var places []string // the bit under k is worth 2^k
	for i := range digits {
		values = append(values, strconv.Itoa(digits[i]))
		places = append(places, "\""+strconv.Itoa(len(digits)-1-i)+"\"")
	}
	bits := t.Grid("bits of "+name, algoviz.MustParseJSON("{\"values\": [["+strings.Join(values, ", ")+
		"]], \"row_labels\": [\""+name+"\"], \"col_labels\": ["+strings.Join(places, ", ")+"]}"))
	result := 1 % modulus
	square := base % modulus // the base to the power 1, then 2, 4, 8, ...
	t.Set("result", result)
	t.Set("square", square)
	for i := len(digits) - 1; i >= 0; i-- { // from the least significant bit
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

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	k := makeKey(input.Get("p").Int(), input.Get("q").Int(), input.Get("e").Int(), t)
	es, ds := strconv.Itoa(k.e), strconv.Itoa(k.d)
	if input.Has("message") {
		message := input.Get("message").Int()
		t.Set("message", message)
		t.Note("Encrypt " + strconv.Itoa(message) + ": raise it to the power e = " + es + ", modulo n. Anyone with the public key can")
		k.table.Get(0, colE)
		cipher := powerMod(message, k.e, k.n, "e", t)
		t.Set("ciphertext", cipher)
		t.Note("Decrypt " + strconv.Itoa(cipher) + ": raise it to the power d = " + ds + ", modulo n. Only the holder of d can")
		k.table.Get(0, colD)
		plain := powerMod(cipher, k.d, k.n, "d", t)
		t.Set("decrypted", plain)
		t.Note(strconv.Itoa(message) + " to the power e·d is " + strconv.Itoa(plain) + " again, modulo n: the message is back")
	} else {
		digest := input.Get("digest").Int()
		t.Set("digest", digest)
		t.Note("Sign " + strconv.Itoa(digest) + ": raise it to the power d = " + ds + ", modulo n. Only the holder of d can")
		k.table.Get(0, colD)
		signature := powerMod(digest, k.d, k.n, "d", t)
		t.Set("signature", signature)
		t.Note("Check " + strconv.Itoa(signature) + ": raise it to the power e = " + es + ", modulo n. Anyone with the public key can")
		k.table.Get(0, colE)
		check := powerMod(signature, k.e, k.n, "e", t)
		t.Set("checked", check)
		if check == digest {
			t.Note("The check gives " + strconv.Itoa(digest) + " back: the signature was made with d")
		} else {
			t.Note("The check gives " + strconv.Itoa(check) + ", not " + strconv.Itoa(digest) + ": the signature is not valid")
		}
	}
}
