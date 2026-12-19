// Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
// in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
// running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
// it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
// only one tile in fast memory. The result is checked against the ordinary two-pass computation.
package onlinesoftmax

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	maxCol     = 0 // the columns of the running table
	rescaleCol = 1
	sumCol     = 2
	out1Col    = 3
	out2Col    = 4
)

var columns = []string{"max m", "rescale", "sum l", "out 1", "out 2"}

const largestExponent = 709.0 // exp of anything larger is beyond the largest double, about 1.8e308

// decimal is the number to two decimal places without trailing zeros, written the same way in every language.
func decimal(value float64) string {
	hundredths := int(math.Abs(value)*100.0 + 0.5)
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

// sizeOf is how big a rescale factor is, for a note.
func sizeOf(factor float64) string {
	if factor >= 0.01 {
		return " = " + decimal(factor)
	}
	if factor == 0.0 {
		return ", which is 0 in a double: the earlier terms vanish"
	}
	return ", less than 0.01"
}

// onlinePass is one pass over the scores, tile at a time. It returns what the pass leaves: the final
// maximum m, the sum l of exp(score - m) and the output o; the attention output is o / l.
func onlinePass(scores *algoviz.Array, values *algoviz.Grid, tile int, running *algoviz.Grid,
	t *algoviz.Tracer) (float64, float64, [2]float64) {
	n := scores.Len()
	m := 0.0
	total := 0.0
	out := [2]float64{0.0, 0.0}
	rescales := 0
	for start := 0; start < n; start += tile {
		end := min(start+tile, n) - 1
		scores.Range("tile", start, end)
		label := strconv.Itoa(start + 1)
		if end > start {
			label = strconv.Itoa(start+1) + "-" + strconv.Itoa(end+1)
		}
		row := running.AddRow(label)
		var seen []int // the tile is read once
		for i := start; i <= end; i++ {
			seen = append(seen, scores.Get(i))
		}
		tileMax := seen[0]
		for _, s := range seen {
			tileMax = max(tileMax, s)
		}
		if start == 0 {
			m = float64(tileMax)
			running.SetText(row, rescaleCol, "-")
		} else if float64(tileMax) > m {
			factor := fmath.Exp(m - float64(tileMax)) // the old terms were relative to m, they must be relative to tileMax
			t.Note("The maximum grows from " + decimal(m) + " to " + strconv.Itoa(tileMax) + ": everything summed so far is multiplied " +
				"by exp(" + decimal(m) + " - " + strconv.Itoa(tileMax) + ")" + sizeOf(factor))
			m = float64(tileMax)
			total *= factor
			out[0] *= factor
			out[1] *= factor
			rescales++
			running.SetReal(row, rescaleCol, factor)
			running.Mark(row, rescaleCol, "active")
		} else {
			running.SetText(row, rescaleCol, "-")
		}
		for k := 0; k < len(seen); k++ {
			weight := fmath.Exp(float64(seen[k]) - m) // never more than 1: the exponent is at most 0
			v1 := values.Get(start+k, 0)
			v2 := values.Get(start+k, 1)
			total += weight
			out[0] += weight * float64(v1)
			out[1] += weight * float64(v2)
		}
		running.SetReal(row, maxCol, m)
		running.SetReal(row, sumCol, total)
		running.SetReal(row, out1Col, out[0])
		running.SetReal(row, out2Col, out[1])
	}
	scores.Range("tile", 1, 0)
	t.Set("rescales", rescales)
	return m, total, out
}

// twoPass is the ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
// weighted values, then divide.
func twoPass(scores []int, values [][]int) [2]float64 {
	m := scores[0]
	for _, s := range scores {
		m = max(m, s)
	}
	total := 0.0
	out := [2]float64{0.0, 0.0}
	for i := 0; i < len(scores); i++ {
		weight := fmath.Exp(float64(scores[i] - m))
		total += weight
		out[0] += weight * float64(values[i][0])
		out[1] += weight * float64(values[i][1])
	}
	return [2]float64{out[0] / total, out[1] / total}
}

// probabilities is the softmax itself, from the final m and l: this needs a second read of every score.
func probabilities(scores *algoviz.Array, values *algoviz.Grid, m, total float64, column int) []float64 {
	var result []float64
	for i := 0; i < scores.Len(); i++ {
		p := fmath.Exp(float64(scores.Get(i))-m) / total
		values.SetReal(i, column, p)
		result = append(result, p)
	}
	return result
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Rescaled")
	rawScores := input.Get("scores").Ints()
	var rawValues [][]int
	for _, row := range input.Get("values").Items() {
		rawValues = append(rawValues, row.Ints())
	}
	tile := input.Get("tile").Int()
	n := len(rawScores)
	var labels []string
	for i := 0; i < n; i++ {
		labels = append(labels, "k"+strconv.Itoa(i+1))
	}
	scores := t.LabelledArray("scores", rawScores, labels)
	values := t.Table("values", labels, []string{"v1", "v2", "weight"})
	for i := 0; i < n; i++ {
		values.Set(i, 0, rawValues[i][0])
		values.Set(i, 1, rawValues[i][1])
	}
	running := t.Table("running", []string{}, columns)
	t.Set("tile size", tile)
	largest := rawScores[0]
	for _, s := range rawScores {
		largest = max(largest, s)
	}
	if float64(largest) > largestExponent {
		digits := int(float64(largest) / fmath.Log(10.0))
		t.Note("A naive softmax would start with exp(" + strconv.Itoa(largest) + "), about 10^" + strconv.Itoa(digits) +
			": beyond the largest double (about 1.8 x 10^308). It overflows to infinity and infinity / infinity is not a number. " +
			"Subtracting the maximum first keeps every exponent at or below 0")
	}
	m, total, out := onlinePass(scores, values, tile, running, t)
	result := [2]float64{out[0] / total, out[1] / total}
	row := running.AddRow("o / l")
	running.SetReal(row, out1Col, result[0])
	running.SetReal(row, out2Col, result[1])
	running.Mark(row, out1Col, "done")
	running.Mark(row, out2Col, "done")
	expected := twoPass(rawScores, rawValues)
	gap := max(math.Abs(result[0]-expected[0]), math.Abs(result[1]-expected[1]))
	agreement := "different"
	if gap < 1e-12 {
		agreement = "equal to 12 decimal places"
	}
	t.Note("Attention output (" + decimal(result[0]) + ", " + decimal(result[1]) + ") after one pass; the two-pass " +
		"computation gives (" + decimal(expected[0]) + ", " + decimal(expected[1]) + "): " + agreement + ". " +
		"The weights themselves need a second read of the scores")
	probabilities(scores, values, m, total, 2)
}
