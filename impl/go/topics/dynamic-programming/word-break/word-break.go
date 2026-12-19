// Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.
package wordbreak

import (
	"slices"
	"strings"

	"algoviz"
)

// solve returns dictionary words that, written one after another, spell s, and false if no words do.
func solve(s string, words []string, t *algoviz.Tracer) ([]string, bool) {
	n := len(s)
	text := t.Text("text", s)
	// Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
	rowLabels := append([]string{"split"}, words...)
	colLabels := []string{""}
	for i := 0; i < n; i++ {
		colLabels = append(colLabels, s[i:i+1])
	}
	dp := t.Table("dp", rowLabels, colLabels)
	dp.Set(0, 0, 1) // the empty prefix needs no words

	for end := 1; end <= n; end++ {
		splits := 0
		for k := 0; k < len(words); k++ {
			word := words[k]
			begin := end - len(word)
			if begin < 0 {
				continue // the word is longer than the prefix
			}
			text.Range("word", begin, end-1)
			if strings.HasPrefix(s[begin:], word) {
				before := dp.Get(0, begin) // can the text before this word be split?
				dp.Set(k+1, end, before)
				if before == 1 {
					splits = 1
				}
			}
		}
		dp.Set(0, end, splits)
	}
	text.Range("word", 1, 0)

	if dp.Value(0, n) == 0 {
		t.Note("No split into dictionary words covers the whole text")
		return nil, false
	}

	// Walk back from the end: a 1 in a word's row says that word can end the split there.
	var sentence []string
	end := n
	dp.Mark(0, end, "path")
	for end > 0 {
		k := 0
		for dp.Value(k+1, end) != 1 {
			k++
		}
		dp.Mark(k+1, end, "path")
		begin := end - len(words[k])
		text.Range("word", begin, end-1)
		sentence = append(sentence, words[k])
		end = begin
		dp.Mark(0, end, "path")
	}
	text.Range("word", 1, 0)
	slices.Reverse(sentence)
	t.Set("words", strings.Join(sentence, " "))
	return sentence, true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	solve(input.Get("text").Str(), input.Get("words").Strs(), t)
}
