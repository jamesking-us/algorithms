// A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time.
package ngramlanguagemodel

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const end = "END" // the token that closes every sentence of the corpus, and stops generation when it is chosen

// splitTokens returns the tokens of a text. Here a token is a word: a stretch between spaces.
func splitTokens(text string) []string {
	var tokens []string
	for _, token := range strings.Split(text, " ") {
		if token != "" {
			tokens = append(tokens, token)
		}
	}
	return tokens
}

// countBigrams adds one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END.
func countBigrams(sentence, vocabulary []string, counts *algoviz.Grid) {
	tokens := append(slices.Clone(sentence), end)
	for i := 0; i+1 < len(tokens); i++ {
		row := slices.Index(vocabulary, tokens[i])
		col := slices.Index(vocabulary, tokens[i+1])
		counts.Set(row, col, counts.Value(row, col)+1)
	}
}

// normalise divides every count by the total of its row: row a becomes the chance of each token coming after a.
func normalise(counts, probabilities *algoviz.Grid) {
	for row := 0; row < counts.Rows(); row++ {
		total := 0
		for col := 0; col < counts.Cols(); col++ {
			total += counts.Value(row, col)
		}
		for col := 0; col < counts.Cols(); col++ {
			if counts.Value(row, col) > 0 {
				probabilities.SetReal(row, col, float64(counts.Value(row, col))/float64(total))
			}
		}
	}
}

// mostLikely is the greedy choice: the token with the largest probability in the row; the earliest of several equal.
func mostLikely(probabilities *algoviz.Grid, row int) int {
	best := -1
	bestP := 0.0
	for col := 0; col < probabilities.Cols(); col++ {
		if probabilities.RealValue(row, col) == 0.0 {
			continue // never seen after this token
		}
		p := probabilities.GetReal(row, col)
		if p > bestP {
			best = col
			bestP = p
		}
	}
	return best
}

// sample is the sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`.
func sample(probabilities *algoviz.Grid, row int, draw float64) int {
	chosen := -1
	cumulative := 0.0
	for col := 0; col < probabilities.Cols(); col++ {
		if probabilities.RealValue(row, col) == 0.0 {
			continue
		}
		cumulative += probabilities.GetReal(row, col)
		chosen = col
		if draw < cumulative {
			break
		}
	}
	return chosen
}

// generate extends the prompt one token at a time until END is chosen or `maxTokens` tokens have been written.
//
// Each choice looks at one row of the table, the row of the last token: that token is the whole
// context window of a bigram model.
func generate(prompt, vocabulary []string, probabilities, output *algoviz.Grid, maxTokens int, greedy bool,
	prng *algoviz.Prng, t *algoviz.Tracer) []string {
	text := slices.Clone(prompt)
	for i := 0; i < len(text); i++ {
		output.SetText(0, i, text[i])
		output.Mark(0, i, "visited")
	}
	for made := 0; made < maxTokens; made++ {
		last := len(text) - 1
		row := slices.Index(vocabulary, text[last])
		if row < 0 || row >= probabilities.Rows() {
			output.Mark(0, last, "rejected")
			t.Note("The corpus never used " + text[last] + ": the model has no counts to go on and stops")
			return text
		}
		output.Mark(0, last, "active")
		var col int
		if greedy {
			col = mostLikely(probabilities, row)
		} else {
			draw := prng.NextDouble()
			t.Set("draw", draw)
			col = sample(probabilities, row, draw)
		}
		probabilities.Mark(row, col, "path")
		if last < len(prompt) {
			output.Mark(0, last, "visited")
		} else {
			output.Mark(0, last, "idle")
		}
		text = append(text, vocabulary[col])
		output.SetText(0, last+1, vocabulary[col])
		t.Set("tokens written", made+1)
		if vocabulary[col] == end {
			output.Mark(0, last+1, "done")
			return text
		}
	}
	t.Note("The limit of " + strconv.Itoa(maxTokens) + " output tokens is reached: the text is cut off without an end token")
	return text
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Prompt")
	t.Legend("active", "Context: the last token")
	t.Legend("path", "Chosen")
	t.Legend("done", "End token")
	t.Legend("rejected", "Unknown token")
	var sentences [][]string
	for _, sentence := range input.Get("corpus").Items() {
		sentences = append(sentences, splitTokens(sentence.Str()))
	}
	var vocabulary []string // every token of the corpus in the order first met, then END
	for _, sentence := range sentences {
		for _, token := range sentence {
			if !slices.Contains(vocabulary, token) {
				vocabulary = append(vocabulary, token)
			}
		}
	}
	words := slices.Clone(vocabulary)
	vocabulary = append(vocabulary, end)
	prompt := splitTokens(input.Get("prompt").Str())
	maxTokens := input.Get("max_tokens").Int()

	counts := t.Table("counts", words, vocabulary)
	for s := 0; s < len(sentences); s++ {
		t.Note("Sentence " + strconv.Itoa(s+1) + ": " + strings.Join(sentences[s], " "))
		countBigrams(sentences[s], vocabulary, counts)
	}
	probabilities := t.Table("probabilities", words, vocabulary)
	normalise(counts, probabilities)

	var places []string
	for i := 0; i < len(prompt)+maxTokens; i++ {
		places = append(places, strconv.Itoa(i+1))
	}
	output := t.Table("output", []string{"token"}, places)
	t.Set("max output tokens", maxTokens)
	generate(prompt, vocabulary, probabilities, output, maxTokens, input.Get("mode").Str() == "greedy",
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
}
