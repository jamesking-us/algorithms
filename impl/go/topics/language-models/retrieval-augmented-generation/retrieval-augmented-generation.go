// Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
// a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
// a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.
package retrievalaugmentedgeneration

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	overlapCol = 0
	rankCol    = 1
	tokensCol  = 2
	promptCol  = 3
)

const (
	pieceTokens = 0
	totalCol    = 1
)

const (
	sourceCol  = 0
	correctCol = 1
)

var stopwords = []string{"a", "an", "the", "is", "are", "do", "does", "i", "my", "you",
	"your", "to", "of", "in", "on", "for", "and", "how", "what", "when", "can", "it", "be", "get"}

const noAnswer = "I do not know."

// words returns the words of a text in lower case, with punctuation taken off.
func words(text string) []string {
	var found []string
	var word strings.Builder
	for i := 0; i < len(text); i++ {
		ch := text[i]
		if ch >= 'A' && ch <= 'Z' {
			word.WriteByte(ch + 32)
		} else if (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') {
			word.WriteByte(ch)
		} else if ch == ' ' && word.Len() > 0 {
			found = append(found, word.String())
			word.Reset()
		}
	}
	if word.Len() > 0 {
		found = append(found, word.String())
	}
	return found
}

// tokenCount is how many whitespace-separated words the text has.
func tokenCount(text string) int {
	count := 0
	inside := false
	for i := 0; i < len(text); i++ {
		ch := text[i]
		if ch != ' ' && !inside {
			count++
		}
		inside = ch != ' '
	}
	return count
}

// splitIntoChunks makes one chunk per sentence: the text up to and including each full stop, question mark or
// exclamation mark.
func splitIntoChunks(documents []string) []string {
	var chunks []string
	for _, document := range documents {
		var sentence strings.Builder
		for i := 0; i < len(document); i++ {
			ch := document[i]
			if ch == ' ' && sentence.Len() == 0 {
				continue
			}
			sentence.WriteByte(ch)
			if ch == '.' || ch == '?' || ch == '!' {
				chunks = append(chunks, sentence.String())
				sentence.Reset()
			}
		}
		if sentence.Len() > 0 {
			chunks = append(chunks, sentence.String())
		}
	}
	return chunks
}

// overlap counts how many different words of the question, stopwords aside, occur in the text.
func overlap(question []string, text string) int {
	textWords := words(text)
	var counted []string
	for _, word := range question {
		if !slices.Contains(stopwords, word) && !slices.Contains(counted, word) && slices.Contains(textWords, word) {
			counted = append(counted, word)
		}
	}
	return len(counted)
}

// contains tells whether the words of the phrase occur in the text, in a row.
func contains(text, phrase string) bool {
	haystack := words(text)
	needle := words(phrase)
	if len(needle) == 0 {
		return false
	}
	for start := 0; start+len(needle) <= len(haystack); start++ {
		if slices.Equal(haystack[start:start+len(needle)], needle) {
			return true
		}
	}
	return false
}

// retrieve returns the k chunks that share most words with the question, best first. Chunks that share none are
// left out.
func retrieve(table *algoviz.Grid, question, chunks []string, k int) []int {
	var scores []int
	var ranked []int
	for c := 0; c < len(chunks); c++ {
		scores = append(scores, overlap(question, chunks[c]))
		table.Set(c, overlapCol, scores[c])
		if scores[c] == 0 {
			continue
		}
		place := len(ranked)
		for place > 0 && scores[c] > scores[ranked[place-1]] {
			place--
		}
		if place < k {
			ranked = slices.Insert(ranked, place, c)
			if len(ranked) > k {
				ranked = ranked[:len(ranked)-1]
			}
		}
	}
	for position := 0; position < len(ranked); position++ {
		table.Set(ranked[position], rankCol, position+1)
		table.Mark(ranked[position], rankCol, "frontier")
	}
	return ranked
}

// assemble builds the prompt: instructions, then retrieved chunks best first while they fit, then the question.
//
// The instructions and the question always go in, so their tokens are set aside first. A chunk
// goes in whole or not at all. Returns the chunks that went in.
func assemble(t *algoviz.Tracer, table, prompt *algoviz.Grid, instructions, question string,
	chunks []string, ranked []int, budget int) []int {
	used := tokenCount(instructions)
	row := prompt.AddRow("instructions")
	prompt.Set(row, pieceTokens, used)
	prompt.Set(row, totalCol, used)
	room := budget - used - tokenCount(question)
	t.Set("room for chunks", room)
	var included []int
	for _, c := range ranked {
		cost := tokenCount(chunks[c])
		table.Set(c, tokensCol, cost)
		if cost > room {
			table.SetText(c, promptCol, "out")
			table.Mark(c, promptCol, "rejected")
			continue
		}
		room -= cost
		used += cost
		included = append(included, c)
		table.SetText(c, promptCol, "in")
		table.Mark(c, promptCol, "done")
		row = prompt.AddRow("C" + strconv.Itoa(c+1))
		prompt.Set(row, pieceTokens, cost)
		prompt.Set(row, totalCol, used)
		t.Set("room for chunks", room)
	}
	used += tokenCount(question)
	row = prompt.AddRow("question")
	prompt.Set(row, pieceTokens, tokenCount(question))
	prompt.Set(row, totalCol, used)
	return included
}

// scriptedModel is the stand-in for a language model. It knows nothing of its own: it picks the context sentence
// that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any.
func scriptedModel(context []string, question string) int {
	asked := words(question)
	best := -1
	bestScore := 0
	for i := 0; i < len(context); i++ {
		score := overlap(asked, context[i])
		if score > bestScore {
			best = i
			bestScore = score
		}
	}
	return best
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	question := input.Get("question").Str()
	expected := input.Get("expected").Str()
	documents := input.Get("documents").Strs()
	chunks := splitIntoChunks(documents)
	t.Legend("target", "Holds the answer")
	t.Legend("frontier", "Retrieved")
	t.Legend("done", "In the prompt")
	t.Legend("rejected", "Left out: no room")
	t.Legend("path", "Copied as the reply")
	var rows []string
	for c := 0; c < len(chunks); c++ {
		rows = append(rows, "C"+strconv.Itoa(c+1)+": "+chunks[c])
	}
	table := t.Table("chunks", rows, []string{"overlap", "rank", "tokens", "prompt"})
	prompt := t.Table("prompt", []string{}, []string{"tokens", "total"})
	k := input.Get("k").Int()
	budget := input.Get("budget").Int()
	t.Set("question", question)
	t.Set("k", k)
	t.Set("token budget", budget)

	// Only the checker knows where the answer is; retrieval and the stand-in do not.
	needed := -1
	for c := 0; c < len(chunks); c++ {
		if needed < 0 && contains(chunks[c], expected) {
			needed = c
			table.Mark(c, overlapCol, "target")
		}
	}

	ranked := retrieve(table, words(question), chunks, k)
	included := assemble(t, table, prompt, input.Get("instructions").Str(), question, chunks, ranked, budget)

	var context []string
	for _, c := range included {
		context = append(context, chunks[c])
	}
	choice := scriptedModel(context, question)
	reply := noAnswer
	if choice >= 0 {
		reply = chunks[included[choice]]
	}
	answer := t.Table("reply", []string{}, []string{"source", "correct"})
	row := answer.AddRow(reply)
	if choice >= 0 {
		answer.SetText(row, sourceCol, "C"+strconv.Itoa(included[choice]+1))
		table.Mark(included[choice], promptCol, "path")
	} else {
		answer.SetText(row, sourceCol, "-")
	}
	correct := choice >= 0 && contains(reply, expected)
	if correct {
		answer.SetText(row, correctCol, "yes")
	} else {
		answer.SetText(row, correctCol, "no")
	}
	if correct {
		answer.Mark(row, correctCol, "target")
	}

	name := "C" + strconv.Itoa(needed+1)
	switch {
	case correct:
		t.Note("Grounded: the reply is copied from C" + strconv.Itoa(included[choice]+1) + ", which is in the prompt and holds the fact")
	case needed < 0:
		t.Note("No chunk of the corpus holds the fact, so nothing retrieved could ground the reply")
	case !slices.Contains(ranked, needed):
		t.Note(name + " holds the fact but was not retrieved, so the reply has nothing to ground it")
	case !slices.Contains(included, needed):
		t.Note(name + " was retrieved but did not fit the token budget, so the reply has nothing to ground it")
	default:
		t.Note(name + " was in the prompt, but the stand-in copied another sentence that matches the question at least as well")
	}
}
