// Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
// symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
// log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//
// The encoder works through the message backwards and the decoder pops the symbols off forwards,
// reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
// arithmetic: frequencies out of a small total, a state below 2 * LOWER.
package asymmetricnumeralsystems

import (
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const rowFreq, rowStart, rowHuffman = 0, 1, 2 // the rows of the model
const scale = 2                               // the state is kept in [LOWER, 2 * LOWER) with LOWER = scale * total

// binary is the value in binary digits, most significant first.
func binary(value int) string {
	digits := ""
	for value > 0 {
		digits = strconv.Itoa(value%2) + digits
		value /= 2
	}
	if digits != "" {
		return digits
	}
	return "0"
}

// huffmanLengths is the code length of each symbol in a Huffman code for these frequencies, for
// comparison. Merge the two lightest groups until one is left; every merge adds a bit to each
// symbol in them. Ties go to the group that comes first.
func huffmanLengths(freqs []int) []int {
	var groups [][]int
	var weights []int
	for s := 0; s < len(freqs); s++ {
		groups = append(groups, []int{s})
		weights = append(weights, freqs[s])
	}
	lengths := make([]int, len(freqs))
	for len(groups) > 1 {
		a := 0
		for g := 1; g < len(groups); g++ {
			if weights[g] < weights[a] {
				a = g
			}
		}
		b := 1
		if a != 0 {
			b = 0
		}
		for g := 0; g < len(groups); g++ {
			if g != a && weights[g] < weights[b] {
				b = g
			}
		}
		first, second := min(a, b), max(a, b)
		for _, s := range groups[a] {
			lengths[s]++
		}
		for _, s := range groups[b] {
			lengths[s]++
		}
		groups[first] = append(groups[first], groups[second]...)
		weights[first] = weights[first] + weights[second]
		groups = append(groups[:second], groups[second+1:]...)
		weights = append(weights[:second], weights[second+1:]...)
	}
	for s := range lengths {
		lengths[s] = max(lengths[s], 1)
	}
	return lengths
}

// buildModel makes a table of each symbol's frequency, where its slots start, and its Huffman code
// length.
func buildModel(symbols string, freqs []int, t *algoviz.Tracer) *algoviz.Grid {
	var labels []string
	for k := 0; k < len(symbols); k++ {
		labels = append(labels, symbols[k:k+1])
	}
	model := t.Table("model", []string{"freq", "start", "Huffman bits"}, labels)
	lengths := huffmanLengths(freqs)
	below := 0
	for column := 0; column < len(symbols); column++ {
		model.Set(rowFreq, column, freqs[column])
		model.Set(rowStart, column, below)
		model.Set(rowHuffman, column, lengths[column])
		below += freqs[column]
	}
	return model
}

// encode pushes the symbols onto the state, last symbol first. It returns the final state.
func encode(message *algoviz.Text, symbols string, model *algoviz.Grid, total int, slots,
	state, bits *algoviz.Text, t *algoviz.Tracer) int {
	lower := scale * total
	x := lower
	for i := message.Len() - 1; i >= 0; i-- {
		column := strings.IndexByte(symbols, message.Get(i))
		f := model.Get(rowFreq, column)
		start := model.Get(rowStart, column)
		// Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
		for x >= 2*scale*f {
			bit := x % 2
			x /= 2
			state.Remove(state.Len()-1, 1)
			bits.Append(strconv.Itoa(bit))
		}
		// The symbol's x-th slot: x / f full rounds of the total, then slot x % f of its own.
		x = (x/f)*total + start + x%f
		state.Splice(0, state.Len(), binary(x))
		slots.Pointer("slot", x%total)
		t.Set("state", x)
		message.Mark(i, "done")
	}
	return x
}

// decode pops the symbols off the state, first symbol first, reading bits back in from the end of
// the stream.
func decode(x, count int, symbols string, model *algoviz.Grid, total int, slots,
	state, bits, decoded *algoviz.Text, t *algoviz.Tracer) int {
	lower := scale * total
	for k := 0; k < count; k++ {
		slot := x % total
		slots.Pointer("slot", slot)
		symbol := slots.Get(slot) // the slot says which symbol was pushed last
		column := strings.IndexByte(symbols, symbol)
		f := model.Get(rowFreq, column)
		start := model.Get(rowStart, column)
		x = f*(x/total) + slot - start
		state.Splice(0, state.Len(), binary(x))
		decoded.Append(string(symbol))
		for x < lower {
			bit := int(bits.Peek(bits.Len()-1) - '0')
			bits.Remove(bits.Len()-1, 1)
			x = 2*x + bit
			state.Append(strconv.Itoa(bit))
		}
		t.Set("state", x)
	}
	return x
}

// decimal is the number to two decimal places, written the same way in every language.
func decimal(value float64) string {
	hundredths := int(value*100.0 + 0.5)
	return strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths%100/10) + strconv.Itoa(hundredths%10)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	symbols := input.Get("symbols").Str()
	freqs := input.Get("freqs").Ints()
	t.Legend("done", "Coded")
	model := buildModel(symbols, freqs, t)
	total := 0
	for _, f := range freqs {
		total += f
	}
	allSlots := ""
	for s := 0; s < len(symbols); s++ {
		allSlots += strings.Repeat(symbols[s:s+1], freqs[s])
	}
	slots := t.Text("slots", allSlots)
	message := t.Text("message", input.Get("message").Str())
	state := t.Text("state", binary(scale*total))
	bits := t.Text("bits", "")
	t.Set("state", scale*total)
	x := encode(message, symbols, model, total, slots, state, bits, t)

	// Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
	stateBits := len(binary(scale*total)) - 1
	ans := bits.Len() + stateBits
	huffman := 0
	entropy := 0.0
	m := message.String()
	for k := 0; k < len(m); k++ {
		column := strings.IndexByte(symbols, m[k])
		huffman += model.Value(rowHuffman, column)
		entropy += (fmath.Log(float64(total)) - fmath.Log(float64(freqs[column]))) / fmath.Log(2.0)
	}
	t.Set("rANS bits", ans)
	t.Set("Huffman bits", huffman)
	t.Set("entropy", decimal(entropy))
	t.Note(strconv.Itoa(message.Len()) + " symbols: " + strconv.Itoa(bits.Len()) + " bits shifted out and " + strconv.Itoa(stateBits) +
		" for the state, " + strconv.Itoa(ans) + " in all; Huffman needs " + strconv.Itoa(huffman) + ", the entropy is " +
		decimal(entropy))

	decoded := t.Text("decoded", "")
	x = decode(x, message.Len(), symbols, model, total, slots, state, bits, decoded, t)
	t.Note("The state is back at " + strconv.Itoa(x) + ", where encoding began, and every bit has been read back")
}
