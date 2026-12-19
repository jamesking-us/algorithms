// Run-length encoding: write each run of a repeated character as its length followed by the
// character.
package runlengthencoding

import (
	"strconv"
	"strings"

	"algoviz"
)

// encode replaces every run of equal characters with its length in decimal and the character.
//
// The text must not contain digits, or the decoder could not tell a count from a character.
func encode(source, encoded *algoviz.Text) string {
	n := source.Len()
	start := 0 // where the current run begins
	for start < n {
		ch := source.Get(start)
		length := 1
		for start+length < n && source.Equal(start+length, source, start) {
			length++
		}
		source.Range("run", start, start+length-1)
		encoded.Append(strconv.Itoa(length) + string(ch))
		for i := start; i < start+length; i++ {
			source.Mark(i, "done")
		}
		start += length
	}
	if n > 0 {
		source.Range("run", 0, -1)
	}
	return encoded.String()
}

// decode reads a count, digit by digit, then the character it applies to, and writes the run out
// again.
func decode(encoded, decoded *algoviz.Text, t *algoviz.Tracer) string {
	count := 0
	token := 0 // where the current count begins
	for k := 0; k < encoded.Len(); k++ {
		ch := encoded.Get(k)
		if ch >= '0' && ch <= '9' {
			count = count*10 + int(ch-'0')
			t.Set("count", count)
		} else {
			encoded.Range("token", token, k)
			decoded.Append(strings.Repeat(string(ch), count))
			count = 0
			token = k + 1
		}
	}
	if encoded.Len() > 0 {
		encoded.Range("token", 0, -1)
	}
	return decoded.String()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Encoded")
	source := t.Text("input", input.Get("text").Str())
	encoded := t.Text("encoded", "")
	encode(source, encoded)
	decoded := t.Text("decoded", "")
	decode(encoded, decoded, t)
	t.Set("count", nil)
	t.Note(strconv.Itoa(source.Len()) + " characters became " + strconv.Itoa(encoded.Len()))
}
