// Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
// a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
// size limit. A token here is a whitespace-separated word.
package textchunking

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	endsRow = 0 // the two rows above the chunks
	factRow = 1
)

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

// fixedChunks cuts chunks of size tokens, each starting size - overlap tokens after the one before.
//
// A chunk is returned as its first and last token. The last chunk may be shorter.
func fixedChunks(table *algoviz.Grid, count, size, overlap int) [][2]int {
	var chunks [][2]int
	step := size - overlap
	start := 0
	for start < count {
		end := min(start+size, count) - 1
		row := table.AddRow("fixed " + strconv.Itoa(len(chunks)+1))
		for k := start; k <= end; k++ {
			table.Set(row, k, k-start+1) // the chunk takes one more token
		}
		chunks = append(chunks, [2]int{start, end})
		if end == count-1 {
			break
		}
		start += step
	}
	return chunks
}

// lastBreak is the best token to end a chunk on, among tokens start..reach.
//
// That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
// failing that, reach itself, which cuts a sentence in two.
func lastBreak(sentenceEnd, paragraphEnd []bool, start, reach int) int {
	if reach == len(sentenceEnd)-1 {
		return reach // the rest of the document fits
	}
	for k := reach; k >= start; k-- {
		if paragraphEnd[k] {
			return k
		}
	}
	for k := reach; k >= start; k-- {
		if sentenceEnd[k] {
			return k
		}
	}
	return reach
}

// boundaryChunks cuts chunks of at most limit tokens that end at a paragraph or sentence end wherever one is in reach.
func boundaryChunks(table *algoviz.Grid, sentenceEnd, paragraphEnd []bool, limit int) [][2]int {
	var chunks [][2]int
	count := len(sentenceEnd)
	start := 0
	for start < count {
		reach := min(start+limit, count) - 1
		row := table.AddRow("boundary " + strconv.Itoa(len(chunks)+1))
		for k := start; k <= reach; k++ {
			table.Set(row, k, k-start+1) // take as many tokens as the limit allows
		}
		end := lastBreak(sentenceEnd, paragraphEnd, start, reach)
		for k := reach; k > end; k-- {
			table.Clear(row, k) // then give back the tokens after the break
		}
		chunks = append(chunks, [2]int{start, end})
		start = end + 1
	}
	return chunks
}

// findPhrase returns the first and last token of the first place the phrase's words occur in a row, or (-1, -1).
func findPhrase(words, phrase []string) [2]int {
	for first := 0; first+len(phrase) <= len(words); first++ {
		matched := 0
		for matched < len(phrase) && words[first+matched] == phrase[matched] {
			matched++
		}
		if matched == len(phrase) && matched > 0 {
			return [2]int{first, first + matched - 1}
		}
	}
	return [2]int{-1, -1}
}

// holder is the first chunk that contains tokens first..last entirely, or -1 if every chunk misses some.
func holder(chunks [][2]int, first, last int) int {
	for c := 0; c < len(chunks); c++ {
		if chunks[c][0] <= first && last <= chunks[c][1] {
			return c
		}
	}
	return -1
}

// report says which chunks hold the fact, whole or in part. The chunks' rows start at row top.
func report(t *algoviz.Tracer, table *algoviz.Grid, method string, top int, chunks [][2]int, fact [2]int) {
	if fact[0] < 0 {
		return
	}
	held := table.Cols() - 1
	for c := 0; c < len(chunks); c++ {
		first := chunks[c][0]
		last := chunks[c][1]
		if first <= fact[0] && fact[1] <= last {
			table.SetText(top+c, held, "all")
			table.Mark(top+c, held, "done")
		} else if first <= fact[1] && fact[0] <= last {
			table.SetText(top+c, held, "part")
			table.Mark(top+c, held, "rejected")
		}
	}
	whole := holder(chunks, fact[0], fact[1])
	if whole >= 0 {
		t.Note("The chunk " + method + " " + strconv.Itoa(whole+1) + " holds the whole fact")
	} else {
		t.Note("The fact is cut: no " + method + " chunk holds all of it")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var words []string
	var paragraphEnd []bool
	for _, paragraph := range input.Get("paragraphs").Items() {
		for _, word := range splitWords(paragraph.Str()) {
			words = append(words, word)
			paragraphEnd = append(paragraphEnd, false)
		}
		if len(words) > 0 {
			paragraphEnd[len(paragraphEnd)-1] = true
		}
	}
	var sentenceEnd []bool
	for _, word := range words {
		sentenceEnd = append(sentenceEnd, strings.IndexByte(".!?", word[len(word)-1]) >= 0)
	}
	fact := findPhrase(words, splitWords(input.Get("fact").Str()))

	columns := append(slices.Clone(words), "fact held")
	table := t.Table("chunks", []string{"ends", "fact"}, columns)
	t.Legend("target", "The fact")
	t.Legend("done", "Holds the whole fact")
	t.Legend("rejected", "Holds part of the fact")
	t.Set("tokens", len(words))
	for k := 0; k < len(words); k++ {
		if paragraphEnd[k] {
			table.SetText(endsRow, k, "P")
		} else if sentenceEnd[k] {
			table.SetText(endsRow, k, "S")
		}
	}
	if fact[0] >= 0 {
		for k := fact[0]; k <= fact[1]; k++ {
			table.Mark(factRow, k, "target")
		}
	}

	size := input.Get("size").Int()
	overlap := input.Get("overlap").Int()
	t.Set("size", size)
	t.Set("overlap", overlap)
	chunks := fixedChunks(table, len(words), size, overlap)
	report(t, table, "fixed", 2, chunks, fact)

	limit := input.Get("limit").Int()
	t.Set("limit", limit)
	top := table.Rows()
	chunks = boundaryChunks(table, sentenceEnd, paragraphEnd, limit)
	report(t, table, "boundary", top, chunks, fact)
}
