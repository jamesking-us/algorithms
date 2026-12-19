// BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
// collection and the more often it occurs in the document, with less gain from each repeat, and
// occurrences in a long document count for less. A token here is a whitespace-separated word.
package bm25

import (
	"math"
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// bm25 is a small collection ready to be searched: for each document its length and how often each
// query word occurs in it, in the table counts, and the scores as they are worked out.
type bm25 struct {
	t             *algoviz.Tracer
	documents     []string
	words         []string
	k1            float64
	b             float64
	counts        *algoviz.Grid
	scores        *algoviz.Grid
	averageLength float64
	idf           []float64
}

func newBm25(t *algoviz.Tracer, documents, words []string, k1, b float64) *bm25 {
	index := &bm25{t: t, documents: documents, words: words, k1: k1, b: b, averageLength: 1.0}
	var countRows, scoreRows []string
	for d := 0; d < len(documents); d++ {
		countRows = append(countRows, "D"+strconv.Itoa(d+1)+": "+documents[d])
		scoreRows = append(scoreRows, "D"+strconv.Itoa(d+1))
	}
	countRows = append(countRows, "documents with the word", "idf")
	countColumns := append(slices.Clone(words), "length")
	scoreColumns := append(slices.Clone(words), "score", "rank")
	index.counts = t.Table("counts", countRows, countColumns)
	index.scores = t.Table("scores", scoreRows, scoreColumns)
	return index
}

// decimal writes the number to two decimal places without trailing zeros, the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Floor(math.Abs(value)*100.0 + 0.5))
	text := strconv.Itoa(hundredths / 100)
	if hundredths%100 != 0 {
		text += "." + strconv.Itoa(hundredths%100/10)
		if hundredths%10 != 0 {
			text += strconv.Itoa(hundredths % 10)
		}
	}
	if value < 0.0 && hundredths > 0 {
		return "-" + text
	}
	return text
}

// splitWords returns the whitespace-separated words of a text.
func splitWords(text string) []string {
	var found []string
	var word strings.Builder
	for i := 0; i < len(text); i++ {
		ch := text[i]
		if ch != ' ' {
			word.WriteByte(ch)
		} else if word.Len() > 0 {
			found = append(found, word.String())
			word.Reset()
		}
	}
	if word.Len() > 0 {
		found = append(found, word.String())
	}
	return found
}

// distinct returns the different words of a list, in order of first appearance.
func distinct(words []string) []string {
	var found []string
	for _, word := range words {
		if !slices.Contains(found, word) {
			found = append(found, word)
		}
	}
	return found
}

// inverseDocumentFrequency is how much one occurrence of a word is worth: large for a word few documents contain,
// near zero for one in all.
func inverseDocumentFrequency(documents, containing int) float64 {
	return fmath.Log(1.0 + (float64(documents-containing)+0.5)/(float64(containing)+0.5))
}

// termScore is one query word's part of one document's score.
func termScore(idf float64, frequency, length int, averageLength, k1, b float64) float64 {
	if frequency == 0 {
		return 0.0
	}
	crowding := 1.0 - b + b*float64(length)/averageLength // 1 for a document of average length
	return idf * float64(frequency) * (k1 + 1.0) / (float64(frequency) + k1*crowding)
}

// countDocument counts the document's tokens and how often each query word occurs among them.
func (index *bm25) countDocument(d int) {
	tokens := splitWords(index.documents[d])
	for j := 0; j < len(index.words); j++ {
		frequency := 0
		for _, token := range tokens {
			if token == index.words[j] {
				frequency++
			}
		}
		index.counts.Set(d, j, frequency)
	}
	index.counts.Set(d, len(index.words), len(tokens))
}

// weighWords works out the average document length and each query word's inverse document frequency.
func (index *bm25) weighWords() {
	total := 0
	for d := 0; d < len(index.documents); d++ {
		total += index.counts.Value(d, len(index.words))
	}
	if total > 0 {
		index.averageLength = float64(total) / float64(len(index.documents))
	}
	index.t.Set("average length", decimal(index.averageLength))
	for j := 0; j < len(index.words); j++ {
		containing := 0
		for d := 0; d < len(index.documents); d++ {
			if index.counts.Get(d, j) > 0 {
				containing++
			}
		}
		index.counts.Set(len(index.documents), j, containing)
		index.idf = append(index.idf, inverseDocumentFrequency(len(index.documents), containing))
		index.counts.SetReal(len(index.documents)+1, j, index.idf[j])
	}
}

// score is the document's BM25 score: the sum of every query word's part.
func (index *bm25) score(d int) float64 {
	length := index.counts.Get(d, len(index.words))
	total := 0.0
	for j := 0; j < len(index.words); j++ {
		frequency := index.counts.Get(d, j)
		part := termScore(index.idf[j], frequency, length, index.averageLength, index.k1, index.b)
		index.scores.SetReal(d, j, part)
		total += part
	}
	index.scores.SetReal(d, len(index.words), total)
	return total
}

// ranking lists the documents from highest score to lowest. Equal scores keep their original order.
func ranking(scores []float64) []int {
	var order []int
	for d := 0; d < len(scores); d++ {
		place := len(order)
		for place > 0 && scores[d] > scores[order[place-1]] {
			place--
		}
		order = slices.Insert(order, place, d)
	}
	return order
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	documents := input.Get("documents").Strs()
	query := input.Get("query").Str()
	words := distinct(splitWords(query))
	k1 := input.Get("k1").Float()
	b := input.Get("b").Float()
	t.Legend("path", "Best match")
	t.Set("query", query)
	t.Set("k1", decimal(k1))
	t.Set("b", decimal(b))
	index := newBm25(t, documents, words, k1, b)
	for d := 0; d < len(documents); d++ {
		index.countDocument(d)
	}
	index.weighWords()
	var scores []float64
	for d := 0; d < len(documents); d++ {
		scores = append(scores, index.score(d))
	}
	order := ranking(scores)
	for rank := 0; rank < len(order); rank++ {
		index.scores.Set(order[rank], len(words)+1, rank+1)
	}
	if len(order) > 0 {
		index.scores.Mark(order[0], len(words), "path")
		index.scores.Mark(order[0], len(words)+1, "path")
		t.Set("best", "D"+strconv.Itoa(order[0]+1))
	}
}
