// Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.
package recurrentnetwork

import (
	"math"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// network is an Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
//
// h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
// The same weights are used at every step: the hidden state is what carries the past.
type network struct {
	inputWeights     []float64
	recurrentWeights [][]float64 // [j][i] connects neuron i at the step before to neuron j now
	hiddenBiases     []float64
	outputWeights    []float64
	outputBias       float64
}

func newNetwork(hidden int, prng *algoviz.Prng) *network {
	// Small random weights between -1 and 1: equal weights would stay equal for ever.
	n := &network{inputWeights: make([]float64, hidden), recurrentWeights: make([][]float64, hidden),
		hiddenBiases: make([]float64, hidden)}
	for j := 0; j < hidden; j++ {
		n.inputWeights[j] = prng.NextDouble()*2.0 - 1.0
		n.recurrentWeights[j] = make([]float64, hidden)
		for i := 0; i < hidden; i++ {
			n.recurrentWeights[j][i] = prng.NextDouble()*2.0 - 1.0
		}
		n.hiddenBiases[j] = prng.NextDouble()*2.0 - 1.0
	}
	n.outputWeights = make([]float64, hidden)
	for j := 0; j < hidden; j++ {
		n.outputWeights[j] = prng.NextDouble()*2.0 - 1.0
	}
	n.outputBias = prng.NextDouble()*2.0 - 1.0
	return n
}

func (n *network) hidden() int {
	return len(n.hiddenBiases)
}

// step returns the new hidden state from the input and the state one step before.
func (n *network) step(x float64, before []float64) []float64 {
	state := make([]float64, n.hidden())
	for j := 0; j < n.hidden(); j++ {
		total := n.hiddenBiases[j] + n.inputWeights[j]*x
		for i := range before {
			total += n.recurrentWeights[j][i] * before[i]
		}
		state[j] = fmath.Tanh(total)
	}
	return state
}

func (n *network) output(state []float64) float64 {
	total := n.outputBias
	for j := range state {
		total += n.outputWeights[j] * state[j]
	}
	return total
}

// cellWeights returns the weights into the hidden layer as the picture draws them: from x first,
// then from each earlier state.
func (n *network) cellWeights() [][]float64 {
	rows := make([][]float64, n.hidden())
	for j := 0; j < n.hidden(); j++ {
		rows[j] = prepend(n.inputWeights[j], n.recurrentWeights[j])
	}
	return rows
}

func prepend(first float64, rest []float64) []float64 {
	return append([]float64{first}, rest...)
}

// loss is half the mean squared difference between output and target over the sequence.
func loss(n *network, xs, targets []float64) float64 {
	state := make([]float64, n.hidden())
	total := 0.0
	for t := range xs {
		state = n.step(xs[t], state)
		difference := n.output(state) - targets[t]
		total += 0.5 * difference * difference
	}
	return total / float64(len(xs))
}

// trainer runs the network over the sequence and back again, showing each step on the picture and
// the tables.
type trainer struct {
	network  *network
	view     *algoviz.Net
	sequence *algoviz.Grid // rows: input, target, output, error; one column per step
	states   *algoviz.Grid // one row per hidden neuron; column 0 is the starting state
	history  [][]float64
	outputs  []float64
}

// forward unrolls the network over the sequence. Keeps the hidden states, h(0) first, and the outputs.
func (tr *trainer) forward() {
	hidden := tr.network.hidden()
	tr.history = tr.history[:0]
	tr.outputs = tr.outputs[:0]
	tr.history = append(tr.history, make([]float64, hidden))
	for t := 0; t < tr.sequence.Cols(); t++ {
		x := tr.sequence.GetReal(0, t)
		tr.view.Activate(0, prepend(x, tr.history[t]))
		state := tr.network.step(x, tr.history[t])
		tr.view.Activate(1, state)
		for j := 0; j < hidden; j++ {
			tr.states.SetReal(j, t+1, state[j])
		}
		y := tr.network.output(state)
		tr.view.Activate(2, []float64{y})
		tr.sequence.SetReal(2, t, y)
		tr.history = append(tr.history, state)
		tr.outputs = append(tr.outputs, y)
	}
}

// backward is backpropagation through time: walk the steps in reverse, passing blame from each
// state to the one before.
//
// The blame stops at the start of every chunk of `chunk` steps (truncated backpropagation),
// so no weight is ever changed to help an output more than chunk - 1 steps later.
func (tr *trainer) backward(targets []float64, rate float64, chunk int) {
	n := tr.network
	hidden := n.hidden()
	steps := tr.sequence.Cols()
	inputSlope := make([]float64, hidden)
	recurrentSlope := make([][]float64, hidden)
	for j := range recurrentSlope {
		recurrentSlope[j] = make([]float64, hidden)
	}
	biasSlope := make([]float64, hidden)
	outputSlope := make([]float64, hidden)
	outputBiasSlope := 0.0
	carried := make([]float64, hidden) // the blame passed back to h(t) from step t + 1
	for t := steps - 1; t >= 0; t-- {
		e := tr.outputs[t] - targets[t]
		tr.sequence.SetReal(3, t, e)
		tr.view.Error(2, []float64{e})
		state := tr.history[t+1]
		before := tr.history[t]
		// Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
		blame := make([]float64, hidden)
		for j := 0; j < hidden; j++ {
			blame[j] = (n.outputWeights[j]*e + carried[j]) * (1.0 - state[j]*state[j])
		}
		tr.view.Error(1, blame)
		for j := 0; j < hidden; j++ {
			outputSlope[j] += e * state[j]
			inputSlope[j] += blame[j] * tr.sequence.RealValue(0, t)
			for i := 0; i < hidden; i++ {
				recurrentSlope[j][i] += blame[j] * before[i]
			}
			biasSlope[j] += blame[j]
		}
		outputBiasSlope += e
		// Pass the blame back to the state one step earlier, unless this step starts a chunk.
		carried = make([]float64, hidden)
		if t%chunk != 0 {
			for i := 0; i < hidden; i++ {
				total := 0.0
				for j := 0; j < hidden; j++ {
					total += n.recurrentWeights[j][i] * blame[j]
				}
				carried[i] = total
			}
		}
		xBlame := 0.0
		for j := 0; j < hidden; j++ {
			xBlame += n.inputWeights[j] * blame[j]
		}
		tr.view.Error(0, prepend(xBlame, carried))
	}

	// Update: every weight moves against the average of its slopes over the sequence.
	scale := rate / float64(steps)
	for j := 0; j < hidden; j++ {
		n.outputWeights[j] -= scale * outputSlope[j]
		n.inputWeights[j] -= scale * inputSlope[j]
		for i := 0; i < hidden; i++ {
			n.recurrentWeights[j][i] -= scale * recurrentSlope[j][i]
		}
		n.hiddenBiases[j] -= scale * biasSlope[j]
	}
	n.outputBias -= scale * outputBiasSlope
	tr.view.SetWeights(1, n.cellWeights(), n.hiddenBiases)
	tr.view.SetWeights(2, [][]float64{n.outputWeights}, []float64{n.outputBias})
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	// The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
	sequence := t.Grid("sequence", input.Get("sequence"))
	xs := make([]float64, sequence.Cols())
	targets := make([]float64, sequence.Cols())
	for k := range xs {
		xs[k] = sequence.RealValue(0, k)
		targets[k] = sequence.RealValue(1, k)
	}
	hidden := input.Get("hidden").Int()
	chunk := input.Get("chunk").Int()
	n := newNetwork(hidden, algoviz.NewPrng(uint64(input.Get("seed").Int())))

	var neurons []string
	inputs := []string{"x"}
	for j := 0; j < hidden; j++ {
		neurons = append(neurons, "h"+strconv.Itoa(j+1))
		inputs = append(inputs, "h"+strconv.Itoa(j+1)+" before")
	}
	var steps []string
	for k := 0; k <= len(xs); k++ {
		steps = append(steps, strconv.Itoa(k))
	}
	states := t.Table("hidden state", neurons, steps)
	for j := 0; j < hidden; j++ {
		states.SetReal(j, 0, 0.0)
	}
	view := t.Net("network", []int{1 + hidden, hidden, 1}, inputs, []string{"y"})
	view.SetWeights(1, n.cellWeights(), n.hiddenBiases)
	view.SetWeights(2, [][]float64{n.outputWeights}, []float64{n.outputBias})
	chart := t.Plot("loss", []string{"loss"}, "epoch", "loss")
	t.Set("chunk", chunk)
	tr := &trainer{network: n, view: view, sequence: sequence, states: states}

	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	rate := input.Get("rate").Float()
	chart.Add("loss", 0, loss(n, xs, targets))
	for epoch := 1; epoch <= epochs; epoch++ {
		t.Set("epoch", epoch)
		tr.forward()
		tr.backward(targets, rate, chunk)
		if epoch == 1 {
			t.Note("Later epochs repeat exactly these steps. From here on only the loss and the weights are shown")
			view.Clear()
			t.Pause() // training goes on, but its steps are no longer recorded
		}
		if epoch%every == 0 || epoch == epochs {
			t.Resume()
			t.Set("epoch", epoch)
			view.SetWeights(1, n.cellWeights(), n.hiddenBiases)
			view.SetWeights(2, [][]float64{n.outputWeights}, []float64{n.outputBias})
			chart.Add("loss", float64(epoch), loss(n, xs, targets))
			t.Pause()
		}
	}
	t.Resume()

	// Run the trained network over the sequence once more and compare its outputs with the targets.
	view.Clear()
	tr.forward()
	for k := range xs {
		e := tr.outputs[k] - targets[k]
		sequence.SetReal(3, k, e)
		if math.Abs(e) < 0.25 {
			sequence.Mark(2, k, "done")
		} else {
			sequence.Mark(2, k, "rejected")
		}
	}
}
