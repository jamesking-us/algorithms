// Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
// all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
// The text is exactly what the target would have written alone, in fewer target passes when the
// draft guesses well.
//
// Both models are scripted stand-ins: each is a table from the last few tokens to the next one.
package speculativedecoding

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	end         = "<end>"
	targetOrder = 4 // the target looks at up to this many tokens back
	draftOrder  = 1 // the draft only at the last one
)

// scriptedModel gives the next token after the context: the entry for its longest listed ending, at most order
// tokens long.
func scriptedModel(table algoviz.JSON, order int, context []string) string {
	for length := min(order, len(context)); length > 0; length-- {
		key := strings.Join(context[len(context)-length:], " ")
		if table.Has(key) {
			return table.Get(key).Str()
		}
	}
	return end
}

// plainDecoding is what the target writes by itself: one pass per token.
func plainDecoding(target algoviz.JSON, prompt []string, limit int) []string {
	text := slices.Clone(prompt)
	for len(text)-len(prompt) < limit {
		token := scriptedModel(target, targetOrder, text)
		if token == end {
			break
		}
		text = append(text, token)
	}
	return slices.Clone(text[len(prompt):])
}

// extended is the text followed by the first count guesses.
func extended(text, guesses []string, count int) []string {
	return append(slices.Clone(text), guesses[:count]...)
}

// speculativeDecoding writes up to limit tokens after the prompt. Returns the tokens written and the passes of
// the target and the draft.
func speculativeDecoding(target, draft algoviz.JSON, prompt []string, k, limit, targetCost, draftCost int,
	rounds, output *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) ([]string, int, int) {
	text := slices.Clone(prompt)
	written := 0
	targetPasses := 0
	draftPasses := 0
	wasted := 0
	finished := false
	for written < limit && !finished {
		// The draft model writes k tokens, one cheap pass each.
		var guesses []string
		row := rounds.AddRow("draft " + strconv.Itoa(targetPasses+1))
		for len(guesses) < k {
			guess := scriptedModel(draft, draftOrder, extended(text, guesses, len(guesses)))
			draftPasses++
			if guess == end {
				break // the draft has nothing to propose; whether the text ends here is for the target to say
			}
			guesses = append(guesses, guess)
			rounds.SetText(row, len(guesses)-1, guess)
		}
		t.Set("draft passes", draftPasses)

		// One target pass gives the target's own choice after the text and after each guess.
		var choices []string
		for i := 0; i <= len(guesses); i++ {
			choices = append(choices, scriptedModel(target, targetOrder, extended(text, guesses, i)))
		}
		targetPasses++
		t.Set("target passes", targetPasses)
		check := rounds.AddRow("target " + strconv.Itoa(targetPasses))
		accepted := 0
		for accepted < len(guesses) && guesses[accepted] == choices[accepted] {
			rounds.SetText(check, accepted, choices[accepted])
			rounds.Mark(row, accepted, "done")
			accepted++
		}
		for i := accepted; i < len(guesses); i++ {
			rounds.Mark(row, i, "rejected")
		}
		wasted += len(guesses) - accepted
		rounds.SetText(check, accepted, choices[accepted])
		rounds.Mark(check, accepted, "target")

		// Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
		for i := 0; i <= accepted; i++ {
			token := choices[accepted]
			if i < accepted {
				token = guesses[i]
			}
			if token == end || written == limit {
				finished = true
				break
			}
			text = append(text, token)
			output.SetText(0, written, token)
			if i < accepted {
				output.Mark(0, written, "done")
			} else {
				output.Mark(0, written, "target")
			}
			written++
		}
		t.Set("tokens written", written)
		t.Set("guesses thrown away", wasted)
		chart.Add("plain decoding", float64(written), float64(written))
		chart.Add("speculative", float64(written), float64(targetPasses))
	}
	t.Set("cost", targetPasses*targetCost+draftPasses*draftCost)
	return slices.Clone(text[len(prompt):]), targetPasses, draftPasses
}

func numbers(count int) []string {
	var labels []string
	for i := 1; i <= count; i++ {
		labels = append(labels, strconv.Itoa(i))
	}
	return labels
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Guess the target agrees with")
	t.Legend("rejected", "Guess thrown away")
	t.Legend("target", "The target's own token")
	prompt := strings.Fields(input.Get("prompt").Str())
	k := input.Get("k").Int()
	limit := input.Get("max_tokens").Int()
	targetCost := input.Get("costs").Get("target").Int()
	draftCost := input.Get("costs").Get("draft").Int()
	rounds := t.Table("rounds", []string{}, numbers(k+1))
	output := t.Table("output", []string{"token"}, numbers(limit))
	chart := t.Plot("target passes", []string{"plain decoding", "speculative"}, "tokens written", "target passes")
	t.Set("k", k)
	text, targetPasses, draftPasses := speculativeDecoding(input.Get("target"), input.Get("draft"), prompt, k, limit,
		targetCost, draftCost, rounds, output, chart, t)
	plain := plainDecoding(input.Get("target"), prompt, limit)
	// Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
	plainPasses := len(plain)
	if len(plain) < limit {
		plainPasses++
	}
	t.Set("cost of plain decoding", plainPasses*targetCost)
	same := "A different text from"
	if slices.Equal(text, plain) {
		same = "The same text as"
	}
	t.Note(same + " plain decoding. Target passes: " + strconv.Itoa(targetPasses) + " instead of " +
		strconv.Itoa(plainPasses) + ". Draft passes: " + strconv.Itoa(draftPasses))
}
