// Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
// found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
// whose number has p in its binary form. The checks that fail on arrival add up to the position of the
// flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.
package hammingcode

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

var (
	parityPositions = []int{1, 2, 4}    // positions of the parity bits: the powers of two
	dataPositions   = []int{3, 5, 6, 7} // positions of the data bits: all the others
)

const overall = 8 // position of the extra parity bit of the extended code

const (
	binaryRow   = 0 // rows of the codeword table
	sentRow     = 1
	receivedRow = 2
	decodedRow  = 3
)

// hammingCode is one codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1.
type hammingCode struct {
	extended bool
	t        *algoviz.Tracer
	length   int
	word     *algoviz.Grid
	checks   *algoviz.Grid
}

func newHammingCode(extended bool, t *algoviz.Tracer) *hammingCode {
	h := &hammingCode{extended: extended, t: t, length: 7}
	if extended {
		h.length = 8
	}
	labels := []string{"1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4"}
	checkNames := []string{"check 1", "check 2", "check 4"}
	if extended {
		labels = append(labels, "8 p8")
		checkNames = append(checkNames, "check all")
	}
	h.word = t.Table("codeword", []string{"binary", "sent", "received", "decoded"}, labels)
	h.checks = t.Table("checks", checkNames, []string{"fails"})
	for position := 1; position < 8; position++ {
		var digits strings.Builder
		for _, p := range []int{4, 2, 1} {
			if position&p != 0 {
				digits.WriteByte('1')
			} else {
				digits.WriteByte('0')
			}
		}
		h.word.SetText(binaryRow, position-1, digits.String())
	}
	return h
}

// parity is 1 if an odd number of the given positions hold a 1.
func (h *hammingCode) parity(row int, positions []int) int {
	odd := 0
	for _, position := range positions {
		odd ^= h.word.Get(row, position-1)
	}
	return odd
}

// covered is the positions from 1 to last that check p covers, without p itself if asked.
func covered(p, last int, withItself bool) []int {
	var positions []int
	for position := 1; position <= last; position++ {
		if position&p != 0 && (withItself || position != p) {
			positions = append(positions, position)
		}
	}
	return positions
}

// encode places the data bits, then sets each parity bit so that the positions it covers hold an even number of 1s.
func (h *hammingCode) encode(data []int) []int {
	for k := 0; k < len(dataPositions); k++ {
		h.word.Set(sentRow, dataPositions[k]-1, data[k])
	}
	for _, p := range parityPositions {
		bit := h.parity(sentRow, covered(p, 7, false))
		h.word.Set(sentRow, p-1, bit)
	}
	if h.extended {
		bit := h.parity(sentRow, []int{1, 2, 3, 4, 5, 6, 7})
		h.word.Set(sentRow, overall-1, bit)
	}
	sent := make([]int, h.length)
	for c := 0; c < h.length; c++ {
		sent[c] = h.word.Value(sentRow, c)
	}
	return sent
}

// transmit copies the codeword to the receiver, flipping the bits at the given positions on the way.
func (h *hammingCode) transmit(flips []int) {
	for c := 0; c < h.length; c++ {
		h.word.Set(receivedRow, c, h.word.Value(sentRow, c))
	}
	for _, position := range flips {
		h.word.Set(receivedRow, position-1, 1-h.word.Value(receivedRow, position-1))
		h.word.Mark(receivedRow, position-1, "target")
	}
}

// syndrome runs the three checks on the received word: the numbers of the checks that fail, added up.
func (h *hammingCode) syndrome() int {
	total := 0
	for i := 0; i < len(parityPositions); i++ {
		p := parityPositions[i]
		fails := h.parity(receivedRow, covered(p, 7, true))
		h.checks.Set(i, 0, fails)
		if fails != 0 {
			h.checks.Mark(i, 0, "target")
			total += p
		}
	}
	h.t.Set("syndrome", total)
	return total
}

// decode returns the data bits the receiver settles on, or nil if it can tell that it cannot correct the word.
func (h *hammingCode) decode() []int {
	syndrome := h.syndrome()
	wrong := syndrome // the position the decoder will flip back; 0 for none
	if h.extended {
		odd := h.parity(receivedRow, []int{1, 2, 3, 4, 5, 6, 7, 8})
		h.checks.Set(3, 0, odd)
		if odd != 0 {
			h.checks.Mark(3, 0, "target")
			if syndrome == 0 {
				wrong = overall // the three checks pass: the extra parity bit itself was hit
			}
		} else if syndrome != 0 {
			h.t.Note("The checks point at position " + strconv.Itoa(syndrome) + ", but the parity of all eight bits is even: " +
				"two bits were flipped. Detected, not corrected")
			return nil
		}
	}
	switch wrong {
	case 0:
		h.t.Note("Every check passes: the word is accepted as it is")
	case overall:
		h.t.Note("Only the parity of all eight bits is odd: bit 8 itself was flipped")
	default:
		var failed []string
		for _, p := range parityPositions {
			if syndrome&p != 0 {
				failed = append(failed, strconv.Itoa(p))
			}
		}
		if len(failed) == 1 {
			h.t.Note("Only check " + strconv.Itoa(syndrome) + " fails: flip bit " + strconv.Itoa(syndrome) + " back")
		} else {
			h.t.Note("The failing checks add up to " + strings.Join(failed, " + ") + " = " + strconv.Itoa(syndrome) + ": flip bit " +
				strconv.Itoa(syndrome) + " back")
		}
	}
	for c := 0; c < h.length; c++ {
		bit := h.word.Value(receivedRow, c)
		if c == wrong-1 {
			h.word.Set(decodedRow, c, 1-bit)
		} else {
			h.word.Set(decodedRow, c, bit)
		}
	}
	if wrong != 0 {
		h.word.Mark(decodedRow, wrong-1, "done")
	}
	data := make([]int, len(dataPositions))
	for k := 0; k < len(dataPositions); k++ {
		data[k] = h.word.Value(decodedRow, dataPositions[k]-1)
	}
	return data
}

func bitString(values []int) string {
	var text strings.Builder
	for _, v := range values {
		text.WriteString(strconv.Itoa(v))
	}
	return text.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Flipped, or a failing check")
	t.Legend("done", "Corrected")
	data := input.Get("data").Ints()
	flips := input.Get("flips").Ints()
	code := newHammingCode(input.Get("extended").Bool(), t)
	t.Set("data", bitString(data))
	t.Note("Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s")
	code.encode(data)
	if len(flips) > 0 {
		var which []string
		for _, position := range flips {
			which = append(which, "bit "+strconv.Itoa(position))
		}
		t.Note("In transit, noise flips " + strings.Join(which, " and "))
	} else {
		t.Note("The word arrives as it was sent")
	}
	code.transmit(flips)
	decoded := code.decode()
	if decoded != nil {
		t.Set("decoded data", bitString(decoded))
		if !slices.Equal(decoded, data) {
			t.Note("Decoded " + bitString(decoded) + ", but " + bitString(data) +
				" was sent: with two flips the checks point at a third bit, and the decoder cannot know")
		}
	}
}
