// Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs.
package quantization

import (
	"math"
	"strconv"

	"algoviz"
)

const floatBits = 32 // the size of one weight before quantization

// calibrate chooses the scale (the real distance between neighbouring codes) and the zero point (the code that
// stands for 0.0) for a set of weights.
//
// The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
// is stretched to include 0.0 first, so that zero keeps an exact code.
func calibrate(weights []float64, bits int) (float64, int) {
	levels := (1 << bits) - 1
	low := 0.0
	high := 0.0
	for _, w := range weights {
		if w < low {
			low = w
		}
		if w > high {
			high = w
		}
	}
	scale := (high - low) / float64(levels)
	if scale == 0.0 {
		scale = 1.0 // every weight is 0: any scale will do
	}
	zeroPoint := int(math.Floor(-low/scale + 0.5))
	return scale, zeroPoint
}

// quantize returns the code nearest to the weight, kept inside the range of codes.
func quantize(w, scale float64, zeroPoint, bits int) int {
	levels := (1 << bits) - 1
	code := int(math.Floor(w/scale+0.5)) + zeroPoint
	return max(0, min(levels, code))
}

// dequantize is the real number a code stands for.
func dequantize(code int, scale float64, zeroPoint int) float64 {
	return float64(code-zeroPoint) * scale
}

// output is a linear model with one output: the weighted sum of the inputs.
func output(weights, x []float64) float64 {
	total := 0.0
	for i := range weights {
		total += weights[i] * x[i]
	}
	return total
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("pivot", "Sign of the output flipped")
	table := t.Grid("weights", input.Get("weights"))
	n := table.Cols()
	weights := make([]float64, n)
	for i := 0; i < n; i++ {
		weights[i] = table.RealValue(0, i)
	}
	var inputs [][]float64
	var rows []string
	for _, row := range input.Get("inputs").Items() {
		inputs = append(inputs, row.Floats())
		rows = append(rows, "x"+strconv.Itoa(len(inputs)))
	}
	widths := input.Get("bits").Ints()
	var names []string
	columns := []string{"float"}
	for _, bits := range widths {
		names = append(names, strconv.Itoa(bits)+"-bit")
		columns = append(columns, strconv.Itoa(bits)+"-bit")
	}
	outputs := t.Table("outputs", rows, columns)
	chart := t.Plot("rounding error", names, "weight", "absolute error")

	t.Set("memory (bits)", floatBits*n)
	exact := make([]float64, len(inputs))
	for j := 0; j < len(inputs); j++ {
		exact[j] = output(weights, inputs[j])
	}
	for j := 0; j < len(inputs); j++ {
		outputs.SetReal(j, 0, exact[j])
	}

	for k := 0; k < len(widths); k++ {
		bits := widths[k]
		scale, zeroPoint := calibrate(weights, bits)
		t.Set("bits", bits)
		t.Set("scale", scale)
		t.Set("zero point", zeroPoint)
		codes := table.AddRow(names[k] + " code")
		values := table.AddRow(names[k] + " value")
		restored := make([]float64, n)
		worst := 0.0
		for i := 0; i < n; i++ {
			code := quantize(weights[i], scale, zeroPoint, bits)
			table.Set(codes, i, code)
			value := dequantize(code, scale, zeroPoint)
			table.SetReal(values, i, value)
			chart.Add(names[k], float64(i+1), math.Abs(value-weights[i]))
			restored[i] = value
			worst = max(worst, math.Abs(value-weights[i]))
		}
		t.Set("memory (bits)", bits*n)
		t.Set("largest error", worst)
		// The same model with the restored weights: how far do its outputs move?
		for j := 0; j < len(inputs); j++ {
			y := output(restored, inputs[j])
			outputs.SetReal(j, k+1, y)
			if (y >= 0.0) != (exact[j] >= 0.0) {
				outputs.Mark(j, k+1, "pivot")
			}
		}
	}
}
