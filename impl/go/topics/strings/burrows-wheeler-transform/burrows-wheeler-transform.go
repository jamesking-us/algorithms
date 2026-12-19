// Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the
// LF mapping.
package burrowswheelertransform

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// sentinel ends the text; it sorts before every letter and occurs nowhere else.
const sentinel = '$'

const rowCount, rowNext = 0, 1 // the rows of the table of counts

// rotationLess says whether the rotation that starts at a sorts before the one that starts at b.
//
// The two are compared character by character, wrapping around the end of the text. The sentinel
// occurs once, so two different rotations always differ somewhere.
func rotationLess(text *algoviz.Text, a, b int) bool {
	n := text.Len()
	for k := 0; k < n; k++ {
		if !text.Equal((a+k)%n, text, (b+k)%n) {
			return text.Peek((a+k)%n) < text.Peek((b+k)%n)
		}
	}
	return false
}

func numbers(n int) []string {
	var labels []string
	for j := 0; j < n; j++ {
		labels = append(labels, strconv.Itoa(j))
	}
	return labels
}

// sortRotations gives the start of every rotation, in sorted order of the rotations: an insertion
// sort.
func sortRotations(text *algoviz.Text, t *algoviz.Tracer) *algoviz.Grid {
	n := text.Len()
	order := t.Table("order", []string{"start"}, numbers(n))
	for j := 0; j < n; j++ {
		order.Set(0, j, j)
	}
	for i := 1; i < n; i++ {
		start := order.Get(0, i)
		j := i - 1
		for j >= 0 {
			other := order.Get(0, j)
			if !rotationLess(text, start, other) {
				break
			}
			order.Set(0, j+1, other) // the larger rotation moves one place right
			j--
		}
		order.Set(0, j+1, start)
	}
	return order
}

// transform writes out the sorted rotations, one row each, and reads their last characters.
func transform(text *algoviz.Text, order *algoviz.Grid, t *algoviz.Tracer) *algoviz.Text {
	n := text.Len()
	s := text.String()
	var rows []*algoviz.Text
	for j := 0; j < n; j++ {
		start := order.Get(0, j)
		row := t.Text("row "+strconv.Itoa(j), s[start:]+s[:start])
		row.Align(text, 0)
		rows = append(rows, row)
	}
	last := t.Text("last", "")
	for j := 0; j < n; j++ {
		ch := rows[j].Get(n - 1)
		rows[j].Mark(n-1, "done")
		last.Append(string(ch))
	}
	return last
}

// lfMapping: LF[j] is the row whose rotation is row j's rotation turned one step right.
//
// That rotation starts with row j's last character. Rows that start with the same character keep
// the order of the rows they come from, so LF[j] is where that character's block of rows starts,
// plus the number of the same character above row j in the last column: a counting sort of the
// last column.
func lfMapping(last *algoviz.Text, t *algoviz.Tracer) *algoviz.Grid {
	n := last.Len()
	chars := []byte(last.String())
	slices.Sort(chars)
	alphabet := string(slices.Compact(chars))
	var labels []string
	for k := 0; k < len(alphabet); k++ {
		labels = append(labels, alphabet[k:k+1])
	}
	counts := t.Table("counts", []string{"count", "next"}, labels)
	for j := 0; j < n; j++ {
		column := strings.IndexByte(alphabet, last.Get(j))
		counts.Set(rowCount, column, counts.Value(rowCount, column)+1)
	}
	above := 0 // rows that start with a smaller character
	for column := 0; column < len(alphabet); column++ {
		counts.Set(rowNext, column, above)
		above += counts.Get(rowCount, column)
	}
	lf := t.Table("lf", []string{"LF"}, numbers(n))
	for j := 0; j < n; j++ {
		column := strings.IndexByte(alphabet, last.Get(j))
		row := counts.Get(rowNext, column)
		lf.Set(0, j, row)
		counts.Set(rowNext, column, row+1)
	}
	return lf
}

// inverse rebuilds the text from its last character backwards.
//
// Row 0 starts with the sentinel, so its last character is the last letter of the text. LF leads
// to the row that starts with that letter, whose last character comes before it.
func inverse(last *algoviz.Text, lf *algoviz.Grid, t *algoviz.Tracer) string {
	n := last.Len()
	decoded := t.Nodes("decoded", "list")
	var head *algoviz.Node
	row := 0
	for k := 0; k < n-1; k++ {
		last.Pointer("row", row)
		ch := last.Get(row)
		node := decoded.Create(int(ch), string(ch))
		if head != nil {
			node.SetNext(head) // each character goes in front of those after it
		}
		head = node
		row = lf.Get(0, row)
	}
	last.Pointer("row", -1)
	return spelled(head)
}

// spelled is the characters of a list, untraced.
func spelled(head *algoviz.Node) string {
	var text []byte
	for node := head; node != nil; node = node.Next() {
		text = append(text, byte(node.Peek()))
	}
	return string(text)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Last column")
	text := t.Text("text", input.Get("text").Str())
	text.Append(string(rune(sentinel)))
	order := sortRotations(text, t)
	last := transform(text, order, t)
	t.Note("The transform is " + last.String() + ": only this is stored")
	lf := lfMapping(last, t)
	decoded := inverse(last, lf, t)
	t.Note("Following LF from row 0 spelled the text from its end: " + decoded)
}
