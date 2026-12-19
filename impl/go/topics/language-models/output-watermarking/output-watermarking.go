// Watermarking generated text with a green list: before each token is chosen, a hash of the token
// before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
// scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
// more of them than chance would give means the text carries the watermark.
//
// The "model" is a scripted table of scores, one column per step: no language model runs here.
package outputwatermarking

import (
	"math"
	"strconv"

	"algoviz"
)

const (
	fnvOffset uint32 = 2166136261
	fnvPrime  uint32 = 16777619
)

const (
	token  = 0 // the rows of the text table
	greens = 1
)

// decimal is the number to two decimal places without trailing zeros, written the same way in every language.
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

// fnv1a is the 32-bit FNV-1a hash of the characters of the text.
func fnv1a(text string) uint32 {
	h := fnvOffset
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= fnvPrime
	}
	return h
}

// isGreen: is the token on the green list that follows the previous one? The hash decides, so anyone with the key can tell.
func isGreen(key, previous, tok string, greenPercent int) bool {
	return int(fnv1a(key+" "+previous+" "+tok)%100) < greenPercent
}

// squareRoot is Newton's method: replace a guess r by the mean of r and x / r, again and again.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	r := 1.0
	if x > 1.0 {
		r = x
	}
	for i := 0; i < 40; i++ {
		r = (r + x/r) / 2.0
	}
	return r
}

// zScore is how many standard deviations the green count lies above what unmarked text would give.
func zScore(greenCount, count, greenPercent int) float64 {
	share := float64(greenPercent) / 100.0
	expected := float64(count) * share
	deviation := squareRoot(float64(count) * share * (1.0 - share))
	return (float64(greenCount) - expected) / deviation
}

// generate picks the top-scoring token at every step. With a bias, green tokens score that much more.
func generate(scores *algoviz.Grid, vocabulary []string, key, start string, bias, greenPercent int,
	shown *algoviz.Grid, t *algoviz.Tracer) []string {
	var text []string
	previous := start
	changed := 0
	for step := 0; step < scores.Cols(); step++ {
		best := -1
		bestScore := 0
		plain := 0
		for v := 0; v < len(vocabulary); v++ {
			score := scores.Value(v, step)
			if score > scores.Value(plain, step) {
				plain = v
			}
			if bias > 0 && isGreen(key, previous, vocabulary[v], greenPercent) {
				scores.Mark(v, step, "visited")
				score += bias
			}
			if best == -1 || score > bestScore {
				best = v
				bestScore = score
			}
		}
		if bias == 0 {
			scores.Mark(best, step, "path")
		} else if isGreen(key, previous, vocabulary[best], greenPercent) {
			scores.Mark(best, step, "done")
		} else {
			scores.Mark(best, step, "rejected")
		}
		if best != plain {
			changed++
			t.Set("choices changed by the watermark", changed)
		}
		previous = vocabulary[best]
		text = append(text, previous)
		shown.SetText(token, step, previous)
	}
	return text
}

// detect counts the green tokens of a text and scores the count. Needs the key and the text, not the model.
func detect(text []string, key, start string, greenPercent int, threshold float64,
	shown *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer) (int, float64) {
	chart.Add("threshold", 1, threshold)
	chart.Add("threshold", float64(max(len(text), 2)), threshold)
	greenCount := 0
	z := 0.0
	previous := start
	for i := 0; i < len(text); i++ {
		green := isGreen(key, previous, text[i], greenPercent)
		if green {
			greenCount++
		}
		shown.Set(greens, i, greenCount)
		if green {
			shown.Mark(greens, i, "done")
		} else {
			shown.Mark(greens, i, "rejected")
		}
		z = zScore(greenCount, i+1, greenPercent)
		chart.Add("z-score", float64(i+1), z)
		previous = text[i]
	}
	t.Set("green tokens", greenCount)
	t.Set("z-score", decimal(z))
	return greenCount, z
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "On the green list")
	t.Legend("done", "Green token")
	t.Legend("rejected", "Red token")
	t.Legend("path", "Chosen, no watermark")
	t.Legend("frontier", "Swapped afterwards")
	scores := t.Grid("scores", input.Get("scores"))
	vocabulary := input.Get("scores").Get("row_labels").Strs()
	key := input.Get("key").Str()
	start := input.Get("start").Str()
	bias := input.Get("bias").Int()
	greenPercent := input.Get("green_percent").Int()
	threshold := input.Get("threshold").Float()
	steps := input.Get("scores").Get("col_labels").Strs()
	shown := t.Table("text", []string{"token", "greens so far"}, steps)
	chart := t.Plot("detector", []string{"z-score", "threshold"}, "tokens read", "z-score")
	t.Set("bias", bias)

	text := generate(scores, vocabulary, key, start, bias, greenPercent, shown, t)

	// Somebody rewrites a few words before the text reaches the detector.
	for _, edit := range input.Get("edits").Items() {
		at := edit.At(0).Int()
		word := edit.At(1).Str()
		text[at] = word
		shown.SetText(token, at, word)
		shown.Mark(token, at, "frontier")
	}

	greenCount, z := detect(text, key, start, greenPercent, threshold, shown, chart, t)
	count := len(text)
	most := zScore(count, count, greenPercent)
	found := strconv.Itoa(greenCount) + " of " + strconv.Itoa(count) + " tokens are green: z = " + decimal(z)
	if z >= threshold {
		t.Note(found + ", at or above " + decimal(threshold) + ". Watermark detected")
	} else if most < threshold {
		t.Note(found + ". Too short to tell: even " + strconv.Itoa(count) + " green tokens out of " +
			strconv.Itoa(count) + " would only give z = " + decimal(most))
	} else {
		t.Note(found + ", below " + decimal(threshold) + ". No watermark detected")
	}
}
