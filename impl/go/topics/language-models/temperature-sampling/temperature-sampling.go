// Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one.
package temperaturesampling

import (
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// The colours of the outlines drawn for the temperatures being compared.
var colours = []string{"tree", "pivot", "target", "visited"}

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

// softmax gives probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything.
func softmax(scores []float64, temperature float64) []float64 {
	top := 0
	for i := 1; i < len(scores); i++ {
		if scores[i] > scores[top] {
			top = i
		}
	}
	raised := make([]float64, len(scores))
	if temperature <= 0.0 {
		raised[top] = 1.0
		return raised
	}
	// Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
	for i := range scores {
		raised[i] = fmath.Exp((scores[i] - scores[top]) / temperature)
	}
	return renormalise(raised)
}

// ranked lists the tokens that still have a chance, most likely first; equally likely ones in table order.
func ranked(p []float64) []int {
	var order []int
	for i := range p {
		if p[i] > 0.0 {
			at := len(order)
			for at > 0 && p[order[at-1]] < p[i] {
				at--
			}
			order = slices.Insert(order, at, i)
		}
	}
	return order
}

// topK keeps only the k most likely tokens.
func topK(p []float64, k int) []float64 {
	kept := make([]float64, len(p))
	order := ranked(p)
	for _, i := range order[:min(k, len(order))] {
		kept[i] = p[i]
	}
	return renormalise(kept)
}

// topP keeps the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus).
func topP(p []float64, mass float64) []float64 {
	kept := make([]float64, len(p))
	total := 0.0
	for _, i := range ranked(p) {
		kept[i] = p[i]
		total += p[i]
		if total >= mass {
			break
		}
	}
	return renormalise(kept)
}

// renormalise scales what is left so that it adds up to 1 again.
func renormalise(p []float64) []float64 {
	total := 0.0
	for _, value := range p {
		total += value
	}
	scaled := make([]float64, len(p))
	for i := range p {
		scaled[i] = p[i] / total
	}
	return scaled
}

// pick is the token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order.
func pick(p []float64, draw float64) int {
	chosen := -1
	cumulative := 0.0
	for i := range p {
		if p[i] > 0.0 {
			cumulative += p[i]
			chosen = i
			if draw < cumulative {
				break
			}
		}
	}
	return chosen
}

// outline draws the probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1.
func outline(p []float64) [][2]float64 {
	line := [][2]float64{{0.0, 0.0}}
	for i := range p {
		line = append(line, [2]float64{float64(i), p[i]})
		line = append(line, [2]float64{float64(i + 1), p[i]})
	}
	line = append(line, [2]float64{float64(len(p)), 0.0})
	return line
}

// show adds a row to the table for a distribution; a token that was cut off gets no number.
func show(table *algoviz.Grid, label string, p []float64) {
	row := table.AddRow(label)
	for i := range p {
		if p[i] > 0.0 {
			table.SetReal(row, i, p[i])
		}
	}
}

// cut marks the tokens that a cut-off removed.
func cut(plane *algoviz.Plane, dots []int, before, after []float64) {
	var gone []int
	for i := range before {
		if before[i] > 0.0 && after[i] == 0.0 {
			gone = append(gone, dots[i])
		}
	}
	if len(gone) > 0 {
		plane.MarkAll(gone, "rejected")
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	table := t.Grid("scores", input.Get("scores"))
	tokens := input.Get("scores").Get("col_labels").Strs()
	n := len(tokens)
	scores := make([]float64, n)
	for i := 0; i < n; i++ {
		scores[i] = table.RealValue(0, i)
	}
	plane := t.Plane("distribution", input.Get("plane"))
	var dots []int
	for i := 0; i < n; i++ {
		dots = append(dots, plane.AddPoint(float64(i)+0.5, 0.0, tokens[i], "dot"))
	}
	t.Legend("path", "Sampled from")
	t.Legend("rejected", "Cut off")

	// The same scores at several temperatures: low sharpens the distribution, high flattens it.
	compared := input.Get("compare").Floats()
	for c := 0; c < len(compared); c++ {
		name := "T = " + decimal(compared[c])
		t.Legend(colours[c%len(colours)], name)
		sharpened := softmax(scores, compared[c])
		show(table, name, sharpened)
		plane.Path(name, outline(sharpened), false, colours[c%len(colours)])
	}

	// The distribution to draw from: the chosen temperature, then the cut-offs.
	temperature := input.Get("temperature").Float()
	t.Set("temperature", temperature)
	p := softmax(scores, temperature)
	if !slices.Contains(compared, temperature) {
		show(table, "T = "+decimal(temperature), p)
	}
	plane.Path("sampled from", outline(p), false, "path")
	k := input.Get("top_k").Int()
	if 0 < k && k < n {
		t.Set("top-k", k)
		kept := topK(p, k)
		cut(plane, dots, p, kept)
		p = kept
		show(table, "top-k "+strconv.Itoa(k), p)
		plane.Path("sampled from", outline(p), false, "path")
	}
	mass := input.Get("top_p").Float()
	if mass < 1.0 {
		t.Set("top-p", mass)
		kept := topP(p, mass)
		cut(plane, dots, p, kept)
		p = kept
		show(table, "top-p "+decimal(mass), p)
		plane.Path("sampled from", outline(p), false, "path")
	}

	// The same prompt, sampled again and again.
	draws := input.Get("draws").Int()
	if draws == 0 {
		return
	}
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	var numbers []string
	for d := 0; d < draws; d++ {
		numbers = append(numbers, strconv.Itoa(d+1))
	}
	outputs := t.Table("outputs", []string{"token"}, numbers)
	tally := table.AddRow("times drawn")
	counts := make([]int, n)
	for d := 0; d < draws; d++ {
		draw := prng.NextDouble()
		t.Set("draw", draw)
		chosen := pick(p, draw)
		plane.Probe(dots[chosen])
		counts[chosen]++
		table.Set(tally, chosen, counts[chosen])
		outputs.SetText(0, d, tokens[chosen])
	}
	different := 0
	for _, count := range counts {
		if count > 0 {
			different++
		}
	}
	plural := "s"
	if different == 1 {
		plural = ""
	}
	t.Note(strconv.Itoa(draws) + " draws from the same scores gave " + strconv.Itoa(different) + " different token" + plural)
}
