// Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges.
package bytepairencoding

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	left, right, count         = 0, 1, 2 // the rows of the pair table: one column for each pair
	token, fromLeft, fromRight = 0, 1, 2 // the rows of the vocabulary: one column for each token id
	unknown                    = -1      // the id of a symbol the vocabulary does not have
)

// pair is two neighbouring symbols.
type pair struct{ left, right string }

// sheet is a table of short texts that rewrites only the cells whose content changes.
type sheet struct {
	table *algoviz.Grid
	shown [][]string
}

func newSheet(table *algoviz.Grid) *sheet {
	s := &sheet{table: table, shown: make([][]string, table.Rows())}
	for r := range s.shown {
		s.shown[r] = make([]string, table.Cols())
	}
	return s
}

func (s *sheet) write(r, c int, text string) {
	if s.shown[r][c] == text {
		return
	}
	s.shown[r][c] = text
	if text == "" {
		s.table.Clear(r, c)
	} else {
		s.table.SetText(r, c, text)
	}
}

// writeRow shows `symbols` from the left of row `r` and empties the cells after them.
func (s *sheet) writeRow(r int, symbols []string) {
	for c := 0; c < s.table.Cols(); c++ {
		text := ""
		if c < len(symbols) {
			text = symbols[c]
		}
		s.write(r, c, text)
	}
}

// splitWords returns the words of a text: the stretches between spaces.
func splitWords(text string) []string {
	var words []string
	for _, word := range strings.Split(text, " ") {
		if word != "" {
			words = append(words, word)
		}
	}
	return words
}

// characters returns a word as its characters, each a symbol of its own.
func characters(word string) []string {
	var symbols []string
	for i := 0; i < len(word); i++ {
		symbols = append(symbols, word[i:i+1])
	}
	return symbols
}

// countPairs returns every pair of neighbouring symbols and how often it occurs in the corpus, in the order the
// pairs are first met.
//
// A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
func countPairs(words [][]string, counts []int) ([]pair, []int) {
	var pairs []pair
	var totals []int
	for w := 0; w < len(words); w++ {
		symbols := words[w]
		for i := 0; i+1 < len(symbols); i++ {
			p := pair{symbols[i], symbols[i+1]}
			if !slices.Contains(pairs, p) {
				pairs = append(pairs, p)
				totals = append(totals, 0)
			}
			at := slices.Index(pairs, p)
			totals[at] += counts[w]
		}
	}
	return pairs, totals
}

// merge replaces each `left` followed by `right` with the one symbol `left + right`, scanning from the left.
func merge(symbols []string, l, r string) []string {
	var merged []string
	i := 0
	for i < len(symbols) {
		if i+1 < len(symbols) && symbols[i] == l && symbols[i+1] == r {
			merged = append(merged, l+r)
			i += 2
		} else {
			merged = append(merged, symbols[i])
			i++
		}
	}
	return merged
}

// train merges the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
//
// `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
// adds its new symbol to `tokens`, so a token's id is its place in that list.
func train(words [][]string, counts []int, limit int, tokens *[]string, wordSheet, pairSheet *sheet,
	vocabulary *algoviz.Grid, t *algoviz.Tracer) []pair {
	var merges []pair
	for len(merges) < limit {
		pairs, totals := countPairs(words, counts)
		for k := 0; k < pairSheet.table.Cols(); k++ {
			l, r, c := "", "", ""
			if k < len(pairs) {
				l, r, c = pairs[k].left, pairs[k].right, strconv.Itoa(totals[k])
			}
			pairSheet.write(left, k, l)
			pairSheet.write(right, k, r)
			pairSheet.write(count, k, c)
		}
		if len(pairs) == 0 {
			t.Note("Every word is one token: there is no pair left to merge")
			break
		}
		best := 0 // the most frequent pair; of several equally frequent, the one met first
		for k := 1; k < len(pairs); k++ {
			if totals[k] > totals[best] {
				best = k
			}
		}
		l := pairs[best].left
		r := pairs[best].right
		pairSheet.table.Mark(count, best, "pivot")
		merges = append(merges, pair{l, r})
		t.Set("merges", len(merges))
		id := len(*tokens)
		*tokens = append(*tokens, l+r)
		vocabulary.SetText(token, id, l+r)
		vocabulary.SetText(fromLeft, id, l)
		vocabulary.SetText(fromRight, id, r)
		for w := 0; w < len(words); w++ {
			words[w] = merge(words[w], l, r)
			wordSheet.writeRow(w, words[w])
		}
		pairSheet.table.Mark(count, best, "idle")
	}
	return merges
}

// encode splits each word into characters, then applies the merges in the order they were learned. Returns the
// token ids.
//
// `base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
func encode(text []string, merges []pair, tokens []string, base int, s *sheet, vocabulary *algoviz.Grid,
	ids *algoviz.List[int], t *algoviz.Tracer) []int {
	var words [][]string
	for _, word := range text {
		words = append(words, characters(word))
	}
	for w := 0; w < len(words); w++ {
		s.writeRow(w, words[w])
	}
	for m := 0; m < len(merges); m++ {
		l := merges[m].left
		r := merges[m].right
		vocabulary.Mark(token, base+m, "active")
		used := false
		for w := 0; w < len(words); w++ {
			merged := merge(words[w], l, r)
			if len(merged) < len(words[w]) {
				used = true
				words[w] = merged
				s.writeRow(w, merged)
			}
		}
		if used {
			vocabulary.Mark(token, base+m, "visited")
		} else {
			vocabulary.Mark(token, base+m, "idle")
		}
	}
	var encoded []int
	for w := 0; w < len(words); w++ {
		for c := 0; c < len(words[w]); c++ {
			id := slices.Index(tokens, words[w][c]) // -1, which is unknown, if it is not there
			if id == unknown {
				s.table.Mark(w, c, "rejected") // a character the training text never had
			}
			ids.Append(id)
			encoded = append(encoded, id)
		}
		t.Note(text[w] + " = " + strings.Join(words[w], " + "))
	}
	return encoded
}

// numbered returns the labels first, first + 1, ... for the columns of a table.
func numbered(n, first int) []string {
	var labels []string
	for k := 0; k < n; k++ {
		labels = append(labels, strconv.Itoa(k+first))
	}
	return labels
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Most frequent pair")
	t.Legend("active", "Merge being applied")
	t.Legend("visited", "Merge used")
	t.Legend("rejected", "Not in the vocabulary")
	// The corpus as its distinct words, each with the number of times it occurs.
	var distinct []string
	var counts []int
	for _, word := range splitWords(input.Get("corpus").Str()) {
		if !slices.Contains(distinct, word) {
			distinct = append(distinct, word)
			counts = append(counts, 0)
		}
		at := slices.Index(distinct, word)
		counts[at]++
	}
	var words [][]string
	for _, word := range distinct {
		words = append(words, characters(word))
	}
	limit := input.Get("merges").Int()

	// The vocabulary starts as the single characters, in the order they first appear.
	var tokens []string
	for _, symbols := range words {
		for _, ch := range symbols {
			if !slices.Contains(tokens, ch) {
				tokens = append(tokens, ch)
			}
		}
	}
	base := len(tokens)

	longest := 0
	places := 0 // the number of neighbouring pairs in the corpus: no round can have more different pairs
	var labels []string
	for w := 0; w < len(distinct); w++ {
		longest = max(longest, len(distinct[w]))
		places += len(distinct[w]) - 1
		labels = append(labels, distinct[w]+" x"+strconv.Itoa(counts[w]))
	}
	wordTable := t.Table("words", labels, numbered(longest, 1))
	pairTable := t.Table("pair counts", []string{"left", "right", "count"}, numbered(max(1, places), 1))
	vocabulary := t.Table("vocabulary", []string{"token", "left", "right"}, numbered(base+limit, 0))
	wordSheet := newSheet(wordTable)
	for w := 0; w < len(words); w++ {
		wordSheet.writeRow(w, words[w])
	}
	for k := 0; k < base; k++ {
		vocabulary.SetText(token, k, tokens[k])
	}
	merges := train(words, counts, limit, &tokens, wordSheet, newSheet(pairTable), vocabulary, t)
	t.Note("Training is over: " + strconv.Itoa(base) + " characters and " + strconv.Itoa(len(merges)) + " merges make " +
		strconv.Itoa(len(tokens)) + " tokens")

	text := splitWords(input.Get("encode").Str())
	if len(text) == 0 {
		return
	}
	widest := 0
	for _, word := range text {
		widest = max(widest, len(word))
	}
	encoding := t.Table("encoding", text, numbered(widest, 1))
	ids := t.List("token ids")
	encode(text, merges, tokens, base, newSheet(encoding), vocabulary, ids, t)
}
