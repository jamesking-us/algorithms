// Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//
// The network is small and fixed: its weights are the input. Random points are run through it, the activations
// of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
// predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
// trained on shuffled labels: whatever it scores there, it scores by memorising.
package linearprobe

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// readable is the held-out accuracy, in percent, from which a property counts as read by the probe.
const readable = 90

// network has fully connected layers: each hidden layer is a ReLU of weights · (the layer before) +
// biases, and the output layer is the same sum without the ReLU.
type network struct {
	weights [][][]float64
	biases  [][]float64
}

func newNetwork(layers algoviz.JSON) *network {
	n := &network{}
	for _, layer := range layers.Items() {
		var rows [][]float64
		for _, row := range layer.Get("weights").Items() {
			rows = append(rows, row.Floats())
		}
		n.weights = append(n.weights, rows)
		n.biases = append(n.biases, layer.Get("biases").Floats())
	}
	return n
}

// activations are the values of every layer for one input point: the hidden layers in order, then the output.
func (n *network) activations(point []float64) [][]float64 {
	result := make([][]float64, len(n.weights))
	values := point
	last := len(n.weights) - 1
	for k := range n.weights {
		layer := make([]float64, len(n.weights[k]))
		for j := range layer {
			total := n.biases[k][j]
			for i := range values {
				total += n.weights[k][j][i] * values[i]
			}
			if k == last || total > 0.0 {
				layer[j] = total
			}
		}
		result[k] = layer
		values = layer
	}
	return result
}

// hasProperty is the property the probe is asked to predict. Each is a fact about the input point alone.
func hasProperty(kind string, point []float64) bool {
	x := point[0]
	y := point[1]
	switch kind {
	case "same sign":
		return x*y > 0.0
	case "right half":
		return x > 0.0
	case "checkerboard":
		// Squares half a unit wide, alternately in and out.
		column := int((x + 1.0) * 2.0)
		row := int((y + 1.0) * 2.0)
		return (column+row)%2 == 0
	default:
		return x+y > 0.0 // "upper right"
	}
}

// logSigmoid is log(sigmoid(x)), arranged so that neither tail overflows.
func logSigmoid(x float64) float64 {
	if x >= 0.0 {
		return -fmath.Log(1.0 + fmath.Exp(-x))
	}
	return x - fmath.Log(1.0+fmath.Exp(x))
}

// probe is logistic regression: a weight for each unit of the layer, and a bias.
type probe struct {
	weights []float64
	bias    float64
}

func newProbe(width int) *probe {
	return &probe{weights: make([]float64, width)}
}

func (p *probe) score(activation []float64) float64 {
	total := p.bias
	for i := range p.weights {
		total += p.weights[i] * activation[i]
	}
	return total
}

func (p *probe) predicts(activation []float64) bool {
	return p.score(activation) > 0.0
}

// loss is the mean of -log(probability given to the true label).
func (p *probe) loss(activations [][]float64, labels []bool) float64 {
	total := 0.0
	for k := range labels {
		score := p.score(activations[k])
		if labels[k] {
			total -= logSigmoid(score)
		} else {
			total -= logSigmoid(-score)
		}
	}
	return total / float64(len(labels))
}

// step takes one step of gradient descent on the loss over all the training points.
func (p *probe) step(activations [][]float64, labels []bool, rate float64) {
	slope := make([]float64, len(p.weights))
	biasSlope := 0.0
	for k := range labels {
		target := 0.0
		if labels[k] {
			target = 1.0
		}
		errorTerm := fmath.Sigmoid(p.score(activations[k])) - target
		for i := range slope {
			slope[i] += errorTerm * activations[k][i]
		}
		biasSlope += errorTerm
	}
	count := float64(len(labels))
	for i := range slope {
		p.weights[i] -= rate * slope[i] / count
	}
	p.bias -= rate * biasSlope / count
}

func (p *probe) accuracy(activations [][]float64, labels []bool) float64 {
	right := 0
	for k := range labels {
		if p.predicts(activations[k]) == labels[k] {
			right++
		}
	}
	return float64(right) / float64(len(labels))
}

// train fits the probe, adding its loss to the chart every `every` epochs.
func train(p *probe, activations [][]float64, labels []bool, rate float64, epochs,
	every int, chart *algoviz.Plot, name string) {
	chart.Add(name, 0, p.loss(activations, labels))
	for epoch := 1; epoch <= epochs; epoch++ {
		p.step(activations, labels, rate)
		if epoch%every == 0 || epoch == epochs {
			chart.Add(name, float64(epoch), p.loss(activations, labels))
		}
	}
}

// percent writes a share as a whole percentage, rounded half away from zero.
func percent(share float64) int {
	scaled := share * 100.0
	if scaled >= 0.0 {
		return int(scaled + 0.5)
	}
	return -int(-scaled + 0.5)
}

// squareRoot is Newton's method for the square root: the same steps in every language.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	guess := 1.0
	if x > 1.0 {
		guess = x
	}
	for k := 0; k < 80; k++ {
		better := 0.5 * (guess + x/guess)
		if better >= guess {
			break
		}
		guess = better
	}
	return guess
}

// cosine is the cosine of the angle between two directions; 0 if either has no length.
func cosine(a, b []float64) float64 {
	dot := 0.0
	aSquare := 0.0
	bSquare := 0.0
	for i := range a {
		dot += a[i] * b[i]
		aSquare += a[i] * a[i]
		bSquare += b[i] * b[i]
	}
	length := squareRoot(aSquare) * squareRoot(bSquare)
	if length > 0.0 {
		return dot / length
	}
	return 0.0
}

// makePoints spreads points evenly over the square from -1 to 1.
func makePoints(prng *algoviz.Prng, count int) [][]float64 {
	points := make([][]float64, count)
	for n := 0; n < count; n++ {
		x := 2.0*prng.NextDouble() - 1.0
		y := 2.0*prng.NextDouble() - 1.0
		points[n] = []float64{x, y}
	}
	return points
}

func labelsOf(kind string, points [][]float64) []bool {
	var labels []bool
	for _, point := range points {
		labels = append(labels, hasProperty(kind, point))
	}
	return labels
}

// shuffled deals the same labels out to the points at random: the control task.
func shuffled(labels []bool, prng *algoviz.Prng) []bool {
	c := slices.Clone(labels)
	algoviz.Shuffle(prng, c)
	return c
}

// showMistakes marks the held-out points this probe gets wrong, and clears the marks of the probe before.
func showMistakes(p *probe, activations [][]float64, labels []bool, plane *algoviz.Plane, dots []int) {
	var wrong []int
	for k := range dots {
		if p.predicts(activations[k]) != labels[k] {
			wrong = append(wrong, dots[k])
		}
	}
	plane.MarkAll(dots, "idle")
	if len(wrong) > 0 {
		plane.MarkAll(wrong, "target")
	}
}

// layerOf is one layer's activations for every point.
func layerOf(activations [][][]float64, layer int) [][]float64 {
	values := make([][]float64, len(activations))
	for k := range activations {
		values[k] = activations[k][layer]
	}
	return values
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	n := newNetwork(input.Get("layers"))
	kind := input.Get("property").Str()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	trainPoints := makePoints(prng, input.Get("train").Int())
	testPoints := makePoints(prng, input.Get("held_out").Int())
	trainLabels := labelsOf(kind, trainPoints)
	testLabels := labelsOf(kind, testPoints)
	controlTrain := shuffled(trainLabels, prng)
	controlTest := shuffled(testLabels, prng)
	trainActivations := make([][][]float64, len(trainPoints))
	for k := range trainPoints {
		trainActivations[k] = n.activations(trainPoints[k])
	}
	testActivations := make([][][]float64, len(testPoints))
	for k := range testPoints {
		testActivations[k] = n.activations(testPoints[k])
	}
	t.Legend("target", "Probe wrong")
	t.Legend("done", "Read by the probe")

	depth := len(n.weights)
	sizes := make([]int, depth+1)
	sizes[0] = 2
	for k := 0; k < depth; k++ {
		sizes[k+1] = len(n.biases[k])
	}
	outputs := input.Get("outputs").Strs()
	net := t.Net("network", sizes, []string{"x", "y"}, outputs)
	for k := 0; k < depth; k++ {
		net.SetWeights(k+1, n.weights[k], n.biases[k])
	}
	net.Activate(0, testPoints[0])
	for k := 0; k < depth; k++ {
		net.Activate(k+1, testActivations[0][k])
	}
	plane := t.Plane("held-out points", input.Get("plane"))
	var dots []int
	for k := range testPoints {
		shape := "dot"
		if testLabels[k] {
			shape = "diamond"
		}
		dots = append(dots, plane.AddPoint(testPoints[k][0], testPoints[k][1], nil, shape))
	}
	t.Set("property", kind)
	t.Note("Diamonds have the property '" + kind + "', dots do not; the probes never train on these points")

	probed := input.Get("probed").Ints()
	var names []string
	for _, layer := range probed {
		names = append(names, "layer "+strconv.Itoa(layer))
	}
	series := slices.Clone(names)
	for _, name := range names {
		series = append(series, name+" shuffled")
	}
	chart := t.Plot("probe loss", series, "epoch", "loss on the training points")
	table := t.Table("accuracy", names,
		[]string{"train %", "held-out %", "shuffled train %", "shuffled held-out %"})
	rate := input.Get("rate").Float()
	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	heldOut := make([]int, len(probed))
	memorised := make([]int, len(probed))
	overlap := 0
	compared := false // whether the last probe could be compared with the output weights
	for row := range probed {
		layer := probed[row] - 1
		inputs := layerOf(trainActivations, layer)
		tests := layerOf(testActivations, layer)

		p := newProbe(len(inputs[0]))
		train(p, inputs, trainLabels, rate, epochs, every, chart, names[row])
		table.Set(row, 0, percent(p.accuracy(inputs, trainLabels)))
		accuracy := percent(p.accuracy(tests, testLabels))
		table.Set(row, 1, accuracy)
		showMistakes(p, tests, testLabels, plane, dots)
		heldOut[row] = accuracy
		if accuracy >= readable {
			table.Mark(row, 1, "done")
		}

		// The control: the same activations, the same number of each label, but no rule joining them.
		control := newProbe(len(inputs[0]))
		train(control, inputs, controlTrain, rate, epochs, every, chart, names[row]+" shuffled")
		fitted := percent(control.accuracy(inputs, controlTrain))
		table.Set(row, 2, fitted)
		table.Set(row, 3, percent(control.accuracy(tests, controlTest)))
		memorised[row] = fitted

		if probed[row] == depth-1 && len(n.weights[depth-1]) == 1 && accuracy >= readable {
			// The output is a weighted sum of this layer: does it read along the direction the probe found?
			overlap = percent(cosine(p.weights, n.weights[depth-1][0]))
			compared = true
		}
	}

	best := 0
	worst := heldOut[0]
	for row := range probed {
		if heldOut[row] > heldOut[best] {
			best = row
		}
		if heldOut[row] < worst {
			worst = heldOut[row]
		}
	}
	switch {
	case memorised[best] >= readable:
		t.Note("The same probe fits " + strconv.Itoa(memorised[best]) +
			"% of shuffled labels on its training points: a high training accuracy proves nothing here")
	case heldOut[best] < readable:
		t.Note("No probe here reads '" + kind + "' (" + strconv.Itoa(heldOut[best]) +
			"% held out at best): a probe finds only what is laid out along a line")
	case worst >= readable:
		t.Note("'" + kind + "' can be read with a straight cut at every layer probed")
	default:
		t.Note("'" + kind + "' can be read with a straight cut at " + names[best] + " (" + strconv.Itoa(heldOut[best]) +
			"%); the other probes fall short")
	}
	if compared {
		t.Set("probe along output weights %", overlap)
		if -50 < overlap && overlap < 50 {
			t.Note("The output's weights are almost at right angles to the probe's (" + strconv.Itoa(overlap) +
				"%): readable here, but the output does not read along this direction")
		} else {
			t.Note("The output's weights run along the probe's direction (" + strconv.Itoa(overlap) +
				"%): the network computes its answer along it")
		}
	}
}
