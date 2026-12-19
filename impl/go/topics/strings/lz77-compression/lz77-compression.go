// LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back
// to it.
package lz77compression

import (
	"strconv"

	"algoviz"
)

// window is how far back a match may start; real compressors look back tens of thousands of
// characters.
const window = 8

// token says: copy length characters starting offset back from the end of what has been written
// so far, then write the character literal.
type token struct {
	offset, length int
	literal        byte
}

// written is the token as it is shown in the output.
func (tk token) written() string {
	return "(" + strconv.Itoa(tk.offset) + "," + strconv.Itoa(tk.length) + "," + string(tk.literal) + ")"
}

// compress turns the text into tokens, each a copy of something in the window followed by one new
// character.
func compress(source, output *algoviz.Text) []token {
	n := source.Len()
	var tokens []token
	position := 0 // everything before this is encoded
	for position < n {
		if position > 0 {
			source.Range("window", max(0, position-window), position-1)
		}
		// Find the longest stretch starting in the window that repeats what starts at position.
		// It may run on past position, into the very text it is being compared with.
		limit := n - 1 - position // the last character is kept back to end the token
		bestOffset := 0
		bestLength := 0
		for offset := 1; offset <= min(window, position); offset++ { // nearest first, so that it wins a tie
			length := 0
			for length < limit && source.Equal(position-offset+length, source, position+length) {
				length++
			}
			if length > bestLength {
				bestOffset = offset
				bestLength = length
			}
		}
		if bestLength > 0 {
			source.Range("match", position-bestOffset, position-bestOffset+bestLength-1)
		}
		literal := source.Get(position + bestLength)
		tk := token{bestOffset, bestLength, literal}
		tokens = append(tokens, tk)
		output.Append(tk.written())
		for i := position; i <= position+bestLength; i++ {
			source.Mark(i, "done")
		}
		if bestLength > 0 {
			source.Range("match", 0, -1)
		}
		position += bestLength + 1
	}
	if n > 1 {
		source.Range("window", 0, -1)
	}
	return tokens
}

// decompress rebuilds the text from the tokens.
func decompress(tokens []token, output, decoded *algoviz.Text) string {
	at := 0 // where the current token starts in the output
	for _, tk := range tokens {
		width := len(tk.written())
		output.Range("token", at, at+width-1)
		at += width
		for k := 0; k < tk.length; k++ {
			// One character at a time: when length > offset this reads characters written a moment ago.
			ch := decoded.Get(decoded.Len() - tk.offset)
			decoded.Append(string(ch))
		}
		decoded.Append(string(tk.literal))
	}
	return decoded.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	source := t.Text("input", input.Get("text").Str())
	output := t.Text("output", "")
	tokens := compress(source, output)
	decoded := t.Text("decoded", "")
	decompress(tokens, output, decoded)
}
