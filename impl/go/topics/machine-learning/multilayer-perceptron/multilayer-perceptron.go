// A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.
package multilayerperceptron

import (
	"algoviz"
	"algoviz/fmath"
)

type example struct {
	x, y, target float64
}

// network has two inputs, one hidden layer of tanh neurons and a single sigmoid output.
type network struct {
	hiddenWeights [][]float64 // hiddenWeights[j][i] connects input i to hidden neuron j
	hiddenBiases  []float64
	outputWeights []float64
	outputBias    float64
}

// newNetwork starts from random weights between -2 and 2: equal weights would stay equal for ever.
func newNetwork(hidden int, prng *algoviz.Prng) *network {
	n := &network{}
	for j := 0; j < hidden; j++ {
		first := prng.NextDouble()*4.0 - 2.0
		second := prng.NextDouble()*4.0 - 2.0
		n.hiddenWeights = append(n.hiddenWeights, []float64{first, second})
		n.hiddenBiases = append(n.hiddenBiases, prng.NextDouble()*4.0-2.0)
	}
	for j := 0; j < hidden; j++ {
		n.outputWeights = append(n.outputWeights, prng.NextDouble()*4.0-2.0)
	}
	n.outputBias = prng.NextDouble()*4.0 - 2.0
	return n
}

// hiddenOutputs is what each hidden neuron outputs for one input: tanh of its weighted sum.
func (n *network) hiddenOutputs(x, y float64) []float64 {
	var outputs []float64
	for j := range n.hiddenWeights {
		outputs = append(outputs, fmath.Tanh(n.hiddenBiases[j]+n.hiddenWeights[j][0]*x+n.hiddenWeights[j][1]*y))
	}
	return outputs
}

// output is the network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum.
func (n *network) output(hidden []float64) float64 {
	total := n.outputBias
	for j := range hidden {
		total += n.outputWeights[j] * hidden[j]
	}
	return fmath.Sigmoid(total)
}

func (n *network) predict(x, y float64) float64 { return n.output(n.hiddenOutputs(x, y)) }

// train takes one step of gradient descent on one example.
func (n *network) train(x, y, target, rate float64, view *algoviz.Net) {
	// Forward pass: compute the output, layer by layer.
	view.Clear()
	view.Activate(0, []float64{x, y})
	hidden := n.hiddenOutputs(x, y)
	view.Activate(1, hidden)
	out := n.output(hidden)
	view.Activate(2, []float64{out})

	// Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
	outputError := out - target
	view.Error(2, []float64{outputError})
	// Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
	var hiddenErrors []float64
	for j := range hidden {
		hiddenErrors = append(hiddenErrors, outputError*n.outputWeights[j]*(1.0-hidden[j]*hidden[j]))
	}
	view.Error(1, hiddenErrors)

	// Update: move every weight against its share of the error.
	for j := range hidden {
		n.outputWeights[j] -= rate * outputError * hidden[j]
	}
	n.outputBias -= rate * outputError
	view.SetWeights(2, [][]float64{n.outputWeights}, []float64{n.outputBias})
	for j := range hidden {
		n.hiddenWeights[j][0] -= rate * hiddenErrors[j] * x
		n.hiddenWeights[j][1] -= rate * hiddenErrors[j] * y
		n.hiddenBiases[j] -= rate * hiddenErrors[j]
	}
	view.SetWeights(1, n.hiddenWeights, n.hiddenBiases)
}

// loss is the mean cross-entropy: small when confident and right, large when confident and wrong.
func loss(n *network, examples []example) float64 {
	total := 0.0
	for _, e := range examples {
		output := n.predict(e.x, e.y)
		output = min(max(output, 1e-12), 1.0-1e-12) // keep the logarithm finite when the network is certain
		if e.target == 1 {
			total -= fmath.Log(output)
		} else {
			total -= fmath.Log(1.0 - output)
		}
	}
	return total / float64(len(examples))
}

// report shows where training has got to: the weights, the loss, and the output for every
// possible input.
func report(n *network, examples []example, epoch int, t *algoviz.Tracer, view *algoviz.Net,
	surface *algoviz.Plane, chart *algoviz.Plot) {
	t.Set("epoch", epoch)
	view.SetWeights(1, n.hiddenWeights, n.hiddenBiases)
	view.SetWeights(2, [][]float64{n.outputWeights}, []float64{n.outputBias})
	surface.SetField(25, 25, n.predict, false)
	chart.Add("loss", float64(epoch), loss(n, examples))
}

// train trains for a number of epochs. Every step of the first is shown, then a report every
// few epochs.
func train(n *network, examples []example, epochs int, rate float64, every int, t *algoviz.Tracer,
	view *algoviz.Net, surface *algoviz.Plane, chart *algoviz.Plot) {
	report(n, examples, 0, t, view, surface, chart)
	for epoch := 1; epoch <= epochs; epoch++ {
		for _, e := range examples {
			n.train(e.x, e.y, e.target, rate, view)
		}
		if epoch == 1 {
			t.Note("Later epochs repeat exactly these steps. From here on only the results are shown")
			view.Clear()
			t.Pause() // training goes on, but its steps are no longer recorded
		}
		if epoch%every == 0 || epoch == epochs {
			t.Resume()
			report(n, examples, epoch, t, view, surface, chart)
			t.Pause()
		}
	}
	t.Resume()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var examples []example
	for _, e := range input.Get("examples").Items() {
		examples = append(examples, example{e.At(0).Float(), e.At(1).Float(), e.At(2).Float()})
	}
	hidden := input.Get("hidden").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	n := newNetwork(hidden, prng)
	view := t.Net("network", []int{2, hidden, 1}, []string{"x", "y"}, []string{"class"})
	surface := t.Plane("output", input.Get("plane"))
	var points []int
	for _, e := range examples {
		point := surface.Add(e.x, e.y)
		surface.Group(point, int(e.target))
		points = append(points, point)
	}
	chart := t.Plot("loss", []string{"loss"}, "epoch", "loss")
	train(n, examples, input.Get("epochs").Int(), input.Get("rate").Float(), input.Get("every").Int(), t, view, surface, chart)

	// Ask the trained network about each example in turn.
	for k, e := range examples {
		view.Clear()
		view.Activate(0, []float64{e.x, e.y})
		hiddenValues := n.hiddenOutputs(e.x, e.y)
		view.Activate(1, hiddenValues)
		output := n.output(hiddenValues)
		view.Activate(2, []float64{output})
		if (output >= 0.5) == (e.target == 1) {
			surface.Mark(points[k], "done")
		} else {
			surface.Mark(points[k], "rejected")
		}
	}
}
