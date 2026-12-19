// Residual connections and normalisation: what lets a deep, narrow network train at all.
//
// One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
// h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
// the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
// momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
package residualconnections

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// limit: a loss above this (or not a number) means training has blown up.
const limit = 10000.0

// fitted: a loss below this counts as having fitted the curve.
const fitted = 0.02

// starved: a first layer whose bar is this low (percent of the largest) gets next to no error signal.
const starved = 5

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

// pass is what one forward pass leaves behind: the signal after each layer, and each layer's input and output.
type pass struct {
	streams  [][]float64 // streams[k] is the signal entering layer k; the last one feeds the output
	sizes    []float64   // the size each layer divided its input by (1 unless normalising)
	reads    [][]float64 // what each layer read
	branches [][]float64 // what each layer computed
	output   float64
}

func matrix(rows, cols int) [][]float64 {
	m := make([][]float64, rows)
	for r := range m {
		m[r] = make([]float64, cols)
	}
	return m
}

func cube(depth, width int) [][][]float64 {
	c := make([][][]float64, depth)
	for layer := range c {
		c[layer] = matrix(width, width)
	}
	return c
}

// deepNetwork has one number in, `depth` layers of `width` units, one number out.
type deepNetwork struct {
	depth   int
	width   int
	wiring  string
	wIn     []float64
	bIn     []float64
	weights [][][]float64
	biases  [][]float64
	wOut    []float64
	bOut    float64
	// One velocity per parameter, for momentum.
	vWIn     []float64
	vBIn     []float64
	vWeights [][][]float64
	vBiases  [][]float64
	vWOut    []float64
	vBOut    float64
}

func newDeepNetwork(depth, width int, wiring string, prng *algoviz.Prng, scale float64) *deepNetwork {
	n := &deepNetwork{depth: depth, width: width, wiring: wiring}
	n.wIn = make([]float64, width)
	for i := 0; i < width; i++ {
		n.wIn[i] = prng.NextGaussian()
	}
	n.bIn = make([]float64, width)
	n.weights = cube(depth, width)
	for layer := 0; layer < depth; layer++ {
		for j := 0; j < width; j++ {
			for i := 0; i < width; i++ {
				n.weights[layer][j][i] = prng.NextGaussian() * scale
			}
		}
	}
	n.biases = matrix(depth, width)
	n.wOut = make([]float64, width)
	for i := 0; i < width; i++ {
		n.wOut[i] = prng.NextGaussian() * 0.5
	}
	n.vWIn = make([]float64, width)
	n.vBIn = make([]float64, width)
	n.vWeights = cube(depth, width)
	n.vBiases = matrix(depth, width)
	n.vWOut = make([]float64, width)
	return n
}

// forward runs one input through the network, keeping what the backward pass will need.
func (n *deepNetwork) forward(x float64) *pass {
	run := &pass{}
	h := make([]float64, n.width)
	for i := 0; i < n.width; i++ {
		h[i] = n.wIn[i]*x + n.bIn[i]
	}
	run.streams = append(run.streams, h)
	for layer := 0; layer < n.depth; layer++ {
		size := 1.0
		read := h
		if n.wiring == "residual+norm" {
			total := 0.0
			for i := 0; i < n.width; i++ {
				total += h[i] * h[i]
			}
			size = squareRoot(total/float64(n.width) + 1e-6)
			read = make([]float64, n.width)
			for i := 0; i < n.width; i++ {
				read[i] = h[i] / size
			}
		}
		branch := make([]float64, n.width)
		for j := 0; j < n.width; j++ {
			total := n.biases[layer][j]
			for i := 0; i < n.width; i++ {
				total += n.weights[layer][j][i] * read[i]
			}
			if total > 0.0 {
				branch[j] = total
			}
		}
		run.sizes = append(run.sizes, size)
		run.reads = append(run.reads, read)
		run.branches = append(run.branches, branch)
		if n.wiring == "plain" {
			h = branch
		} else {
			next := make([]float64, n.width)
			for i := 0; i < n.width; i++ {
				next[i] = h[i] + branch[i]
			}
			h = next
		}
		run.streams = append(run.streams, h)
	}
	total := n.bOut
	for i := 0; i < n.width; i++ {
		total += n.wOut[i] * h[i]
	}
	run.output = total
	return run
}

func (n *deepNetwork) predict(x float64) float64 {
	return n.forward(x).output
}

// slopes holds the slope of the loss for every parameter, summed over the examples, and the error signal per layer.
type slopes struct {
	wIn     []float64
	bIn     []float64
	weights [][][]float64
	biases  [][]float64
	wOut    []float64
	bOut    float64
	signal  []float64 // the mean size of the error arriving at each layer's units
	loss    float64
}

func newSlopes(depth, width int) *slopes {
	return &slopes{
		wIn:     make([]float64, width),
		bIn:     make([]float64, width),
		weights: cube(depth, width),
		biases:  matrix(depth, width),
		wOut:    make([]float64, width),
		signal:  make([]float64, depth),
	}
}

// backward is backpropagation over all the examples: the mean squared error and its slope for every parameter.
func backward(net *deepNetwork, xs, ys []float64) *slopes {
	s := newSlopes(net.depth, net.width)
	count := float64(len(xs))
	width := net.width
	for k := range xs {
		run := net.forward(xs[k])
		errorTerm := run.output - ys[k]
		s.loss += errorTerm * errorTerm / count
		dOut := 2.0 * errorTerm / count
		s.bOut += dOut
		last := run.streams[net.depth]
		dStream := make([]float64, width) // the slope of the loss for the signal leaving the current layer
		for i := 0; i < width; i++ {
			s.wOut[i] += dOut * last[i]
			dStream[i] = dOut * net.wOut[i]
		}
		for layer := net.depth - 1; layer >= 0; layer-- {
			// Through the ReLU: a unit that is switched off passes nothing back.
			branch := run.branches[layer]
			dBranch := make([]float64, width)
			for j := 0; j < width; j++ {
				if branch[j] > 0.0 {
					dBranch[j] = dStream[j]
				}
			}
			read := run.reads[layer]
			dRead := make([]float64, width)
			for j := 0; j < width; j++ {
				s.signal[layer] += math.Abs(dBranch[j]) / float64(width)
				s.biases[layer][j] += dBranch[j]
				for i := 0; i < width; i++ {
					s.weights[layer][j][i] += dBranch[j] * read[i]
					dRead[i] += dBranch[j] * net.weights[layer][j][i]
				}
			}
			if net.wiring == "residual+norm" {
				// Through h / rms(h): the part of the slope along h itself is removed.
				h := run.streams[layer]
				size := run.sizes[layer]
				along := 0.0
				for i := 0; i < width; i++ {
					along += dRead[i] * h[i]
				}
				for i := 0; i < width; i++ {
					dRead[i] = dRead[i]/size - h[i]*along/(float64(width)*size*size*size)
				}
			}
			if net.wiring == "plain" {
				dStream = dRead
			} else {
				// The skip connection: the slope passes straight through, and the layer's own share is added.
				for i := 0; i < width; i++ {
					dStream[i] = dStream[i] + dRead[i]
				}
			}
		}
		for i := 0; i < width; i++ {
			s.wIn[i] += dStream[i] * xs[k]
			s.bIn[i] += dStream[i]
		}
	}
	return s
}

// update takes one step of gradient descent with momentum on every parameter.
func update(net *deepNetwork, s *slopes, rate, momentum float64) {
	width := net.width
	for i := 0; i < width; i++ {
		net.vWIn[i] = momentum*net.vWIn[i] - rate*s.wIn[i]
		net.wIn[i] += net.vWIn[i]
		net.vBIn[i] = momentum*net.vBIn[i] - rate*s.bIn[i]
		net.bIn[i] += net.vBIn[i]
		net.vWOut[i] = momentum*net.vWOut[i] - rate*s.wOut[i]
		net.wOut[i] += net.vWOut[i]
	}
	net.vBOut = momentum*net.vBOut - rate*s.bOut
	net.bOut += net.vBOut
	for layer := 0; layer < net.depth; layer++ {
		for j := 0; j < width; j++ {
			net.vBiases[layer][j] = momentum*net.vBiases[layer][j] - rate*s.biases[layer][j]
			net.biases[layer][j] += net.vBiases[layer][j]
			for i := 0; i < width; i++ {
				net.vWeights[layer][j][i] =
					momentum*net.vWeights[layer][j][i] - rate*s.weights[layer][j][i]
				net.weights[layer][j][i] += net.vWeights[layer][j][i]
			}
		}
	}
}

// forwardGrowth is the mean size of the signal leaving the last layer, as a percentage of its size entering the first.
func forwardGrowth(net *deepNetwork, xs []float64) int {
	first := 0.0
	last := 0.0
	for _, x := range xs {
		run := net.forward(x)
		for i := 0; i < net.width; i++ {
			first += math.Abs(run.streams[0][i])
			last += math.Abs(run.streams[net.depth][i])
		}
	}
	if first == 0.0 {
		return 0
	}
	return int(last/first*100.0 + 0.5)
}

// showSignal shows each layer's error signal as a percentage of the largest; only the bars that change are rewritten.
func showSignal(signal []float64, bars *algoviz.Array) {
	largest := 0.0
	for _, value := range signal {
		if value > largest {
			largest = value
		}
	}
	for layer := range signal {
		share := 0
		if largest > 0.0 {
			share = int(signal[layer]/largest*100.0 + 0.5)
		}
		if bars.Peek(layer) != share {
			bars.Set(layer, share)
		}
	}
}

func clamp(value, low, high float64) float64 {
	if value < low {
		return low
	}
	if value > high {
		return high
	}
	return value
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	depth := input.Get("depth").Int()
	wiring := input.Get("wiring").Str()
	count := input.Get("points").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	net := newDeepNetwork(depth, input.Get("width").Int(), wiring, prng, input.Get("start").Float())
	xs := make([]float64, count)
	ys := make([]float64, count)
	for k := 0; k < count; k++ {
		xs[k] = -1.0 + 2.0*float64(k)/float64(count-1)
		ys[k] = fmath.Sin(fmath.Pi * xs[k])
	}

	t.Legend("target", "The network's curve")
	plane := t.Plane("fit", input.Get("plane"))
	low := plane.YMin()
	high := plane.YMax()
	for k := 0; k < count; k++ {
		plane.Add(xs[k], ys[k])
	}
	bars := t.Array("error signal per layer", make([]int, depth))
	bars.Pointer("nearest the input", 0)
	bars.Pointer("nearest the output", depth-1)
	epochs := input.Get("epochs").Int()
	chart := t.Plot("loss", []string{"loss", "fitted below this"}, "epoch", "mean squared error")
	chart.Add("fitted below this", 0, fitted)
	chart.Add("fitted below this", float64(epochs), fitted)
	rate := input.Get("rate").Float()
	momentum := input.Get("momentum").Float()
	t.Set("wiring", wiring)
	t.Set("rate", rate)
	growth := forwardGrowth(net, xs)
	t.Set("signal after the last layer, % of the first", growth)
	if growth <= 2 && wiring == "plain" {
		t.Note("The signal has all but faded out by the last layer; the error signal fades the same way on its way back")
	} else if growth >= 300 && wiring == "residual" {
		t.Note("Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error coming back")
	} else if wiring == "residual+norm" {
		t.Note("Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal")
	}

	every := input.Get("every").Int()
	firstLoss := 0.0
	lastLoss := 0.0
	silent := 0 // layers that no error signal entered at all in the last pass
	for epoch := 0; epoch <= epochs; epoch++ {
		s := backward(net, xs, ys)
		if !(s.loss <= limit) {
			t.Set("epoch", epoch)
			t.Note("The loss has passed " + strconv.Itoa(int(limit)) + " at epoch " + strconv.Itoa(epoch) +
				": the steps are throwing the weights further out each time")
			return
		}
		if epoch == 0 {
			firstLoss = s.loss
		}
		lastLoss = s.loss
		silent = 0
		for _, value := range s.signal {
			if value == 0.0 {
				silent++
			}
		}
		if epoch%every == 0 || epoch == epochs {
			t.Set("epoch", epoch)
			t.Set("loss x 1000", int(s.loss*1000.0+0.5))
			chart.Add("loss", float64(epoch), s.loss)
			showSignal(s.signal, bars)
			var curve [][2]float64
			for _, x := range xs {
				curve = append(curve, [2]float64{x, clamp(net.predict(x), low, high)})
			}
			plane.Path("curve", curve, false, "target")
		}
		if epoch < epochs {
			update(net, s, rate, momentum)
		}
	}

	switch {
	case lastLoss > 0.5*firstLoss && bars.Peek(0) <= starved:
		t.Note("The loss has hardly moved: almost no error signal reaches the early layers, so they never learn")
	case lastLoss > 0.5*firstLoss:
		t.Note("The loss has hardly moved in these epochs")
	case lastLoss < fitted && silent > 0 && wiring != "plain":
		t.Note("The curve is fitted. Layers with every unit switched off (the empty bars): " + strconv.Itoa(silent) + " of " +
			strconv.Itoa(depth) + ". The skip connection carries the signal past them")
	case lastLoss < fitted:
		t.Note("The curve is fitted")
	default:
		t.Note("The loss has fallen, but the curve is not fitted yet")
	}
}
