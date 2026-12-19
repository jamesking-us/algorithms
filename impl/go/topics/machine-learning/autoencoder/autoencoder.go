// Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.
package autoencoder

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// network is an encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code
// back to n sigmoid outputs.
type network struct {
	encoder       [][]float64 // [j][i] connects input i to code neuron j
	encoderBiases []float64
	decoder       [][]float64 // [k][j] connects code neuron j to output k
	decoderBiases []float64
}

func newNetwork(size, code int, prng *algoviz.Prng) *network {
	// Small random weights between -1 and 1: equal weights would stay equal for ever.
	n := &network{}
	n.encoder = make([][]float64, code)
	n.encoderBiases = make([]float64, code)
	for j := 0; j < code; j++ {
		n.encoder[j] = make([]float64, size)
		for i := 0; i < size; i++ {
			n.encoder[j][i] = prng.NextDouble()*2.0 - 1.0
		}
		n.encoderBiases[j] = prng.NextDouble()*2.0 - 1.0
	}
	n.decoder = make([][]float64, size)
	n.decoderBiases = make([]float64, size)
	for k := 0; k < size; k++ {
		n.decoder[k] = make([]float64, code)
		for j := 0; j < code; j++ {
			n.decoder[k][j] = prng.NextDouble()*2.0 - 1.0
		}
		n.decoderBiases[k] = prng.NextDouble()*2.0 - 1.0
	}
	return n
}

// encode is the code: each middle neuron outputs the sigmoid of its weighted sum.
func (n *network) encode(pattern []float64) []float64 {
	code := make([]float64, len(n.encoder))
	for j := range n.encoder {
		total := n.encoderBiases[j]
		for i := range pattern {
			total += n.encoder[j][i] * pattern[i]
		}
		code[j] = fmath.Sigmoid(total)
	}
	return code
}

// decode is the reconstruction: each output neuron's guess, between 0 and 1, that its bit is on.
func (n *network) decode(code []float64) []float64 {
	output := make([]float64, len(n.decoder))
	for k := range n.decoder {
		total := n.decoderBiases[k]
		for j := range code {
			total += n.decoder[k][j] * code[j]
		}
		output[k] = fmath.Sigmoid(total)
	}
	return output
}

// train takes one step of gradient descent on one pattern: the pattern is both the input and the target.
func (n *network) train(pattern []float64, rate float64, view *algoviz.Net) {
	view.Clear()
	view.Activate(0, pattern)
	code := n.encode(pattern)
	view.Activate(1, code)
	output := n.decode(code)
	view.Activate(2, output)

	// With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
	outputErrors := make([]float64, len(pattern))
	for k := range pattern {
		outputErrors[k] = output[k] - pattern[k]
	}
	view.Error(2, outputErrors)
	// Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
	codeErrors := make([]float64, len(code))
	for j := range code {
		blame := 0.0
		for k := range output {
			blame += outputErrors[k] * n.decoder[k][j]
		}
		codeErrors[j] = blame * code[j] * (1.0 - code[j])
	}
	view.Error(1, codeErrors)

	// Update: move every weight against its share of the error.
	for k := range output {
		for j := range code {
			n.decoder[k][j] -= rate * outputErrors[k] * code[j]
		}
		n.decoderBiases[k] -= rate * outputErrors[k]
	}
	for j := range code {
		for i := range pattern {
			n.encoder[j][i] -= rate * codeErrors[j] * pattern[i]
		}
		n.encoderBiases[j] -= rate * codeErrors[j]
	}
	view.SetWeights(2, n.decoder, n.decoderBiases)
	view.SetWeights(1, n.encoder, n.encoderBiases)
}

// loss is the mean cross-entropy per bit between each pattern and its reconstruction.
func loss(n *network, patterns [][]float64) float64 {
	total := 0.0
	for _, pattern := range patterns {
		output := n.decode(n.encode(pattern))
		for k := range pattern {
			guess := min(max(output[k], 1e-12), 1.0-1e-12) // keep the logarithm finite when the network is certain
			if pattern[k] == 1.0 {
				total -= fmath.Log(guess)
			} else {
				total -= fmath.Log(1.0 - guess)
			}
		}
	}
	return total / float64(len(patterns)*len(patterns[0]))
}

// showCodes moves each pattern's point to its code: where the two middle neurons put it.
func showCodes(n *network, patterns [][]float64, codes *algoviz.Plane, points []int) {
	for p := range patterns {
		code := n.encode(patterns[p])
		codes.Move(points[p], code[0], code[1])
	}
}

func bitsOf(pattern []float64) string {
	text := make([]byte, 0, len(pattern))
	for _, bit := range pattern {
		if bit == 1.0 {
			text = append(text, '1')
		} else {
			text = append(text, '0')
		}
	}
	return string(text)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Reconstructed")
	t.Legend("rejected", "Not reconstructed")
	var patterns [][]float64
	for _, row := range input.Get("patterns").Items() {
		patterns = append(patterns, row.Floats())
	}
	size := len(patterns[0])
	n := newNetwork(size, 2, algoviz.NewPrng(uint64(input.Get("seed").Int())))
	var bits []string
	for i := 0; i < size; i++ {
		bits = append(bits, "bit "+strconv.Itoa(i+1))
	}
	view := t.Net("network", []int{size, 2, size}, bits, bits)
	view.SetWeights(1, n.encoder, n.encoderBiases)
	view.SetWeights(2, n.decoder, n.decoderBiases)

	// The code space: one point per pattern, at the outputs of the two middle neurons.
	codes := t.Plane("codes", algoviz.MustParseJSON(
		`{"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1, "x_label": "code 1", "y_label": "code 2"}`))
	var points []int
	for p := range patterns {
		code := n.encode(patterns[p])
		point := codes.AddPoint(code[0], code[1], bitsOf(patterns[p]), "dot")
		codes.Group(point, p)
		points = append(points, point)
	}
	chart := t.Plot("loss", []string{"loss"}, "epoch", "cross-entropy per bit")
	chart.Add("loss", 0, loss(n, patterns))

	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	rate := input.Get("rate").Float()
	for epoch := 1; epoch <= epochs; epoch++ {
		for _, pattern := range patterns {
			n.train(pattern, rate, view)
		}
		if epoch == 1 {
			t.Note("Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown")
			view.Clear()
			t.Pause() // training goes on, but its steps are no longer recorded
		}
		if epoch%every == 0 || epoch == epochs {
			t.Resume()
			t.Set("epoch", epoch)
			view.SetWeights(1, n.encoder, n.encoderBiases)
			view.SetWeights(2, n.decoder, n.decoderBiases)
			showCodes(n, patterns, codes, points)
			chart.Add("loss", float64(epoch), loss(n, patterns))
			t.Pause()
		}
	}
	t.Resume()

	// Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
	var names []string
	for _, pattern := range patterns {
		names = append(names, bitsOf(pattern))
	}
	reconstruction := t.Table("reconstruction", names, bits)
	for p := range patterns {
		view.Clear()
		view.Activate(0, patterns[p])
		code := n.encode(patterns[p])
		view.Activate(1, code)
		output := n.decode(code)
		view.Activate(2, output)
		right := true
		for k := 0; k < size; k++ {
			reconstruction.SetReal(p, k, output[k])
			if (output[k] >= 0.5) != (patterns[p][k] == 1.0) {
				right = false
			}
		}
		if right {
			codes.Mark(points[p], "done")
		} else {
			codes.Mark(points[p], "rejected")
		}
	}
}
