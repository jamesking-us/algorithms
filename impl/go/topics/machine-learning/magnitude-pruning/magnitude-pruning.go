// Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//
// A small network is trained on points of the plane. Each round removes the weights smallest in size until a
// given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
// ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
// before any training ("rewound"), once with fresh random values, and trains each from there.
package magnitudepruning

import (
	"cmp"
	"math"
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// parts: weights per hidden neuron: from x, from y, and to the output.
const parts = 3

// label is the task: which points of the square from -1 to 1 are class 1.
func label(rule string, x, y float64) int {
	switch rule {
	case "band":
		if -0.4 < x && x < 0.4 {
			return 1
		}
		return 0
	case "circle":
		if x*x+y*y < 0.45 {
			return 1
		}
		return 0
	}
	if x > -0.2 && y > -0.2 { // "corner"
		return 1
	}
	return 0
}

// makePoints draws `count` points evenly over the square, each with its class: [x, y, class].
func makePoints(prng *algoviz.Prng, count int, rule string) [][3]float64 {
	var points [][3]float64
	for n := 0; n < count; n++ {
		x := prng.NextDouble()*2.0 - 1.0
		y := prng.NextDouble()*2.0 - 1.0
		points = append(points, [3]float64{x, y, float64(label(rule, x, y))})
	}
	return points
}

// network has two inputs, one hidden layer of tanh neurons, one sigmoid output. Weight k belongs to
// hidden neuron k / 3: part 0 comes from x, part 1 from y, part 2 goes to the output. Biases are never
// pruned.
type network struct {
	hiddenWeights [][]float64
	hiddenBiases  []float64
	outputWeights []float64
	outputBias    float64
}

func newNetwork(hiddenWeights [][]float64, hiddenBiases, outputWeights []float64, outputBias float64) *network {
	n := &network{hiddenWeights: make([][]float64, len(hiddenWeights))}
	for j := range hiddenWeights {
		n.hiddenWeights[j] = []float64{hiddenWeights[j][0], hiddenWeights[j][1]}
	}
	n.hiddenBiases = slices.Clone(hiddenBiases)
	n.outputWeights = slices.Clone(outputWeights)
	n.outputBias = outputBias
	return n
}

func (n *network) copy() *network {
	return newNetwork(n.hiddenWeights, n.hiddenBiases, n.outputWeights, n.outputBias)
}

func (n *network) size() int {
	return parts * len(n.hiddenBiases)
}

func (n *network) weight(k int) float64 {
	j := k / parts
	if k%parts == 2 {
		return n.outputWeights[j]
	}
	return n.hiddenWeights[j][k%parts]
}

func (n *network) setWeight(k int, value float64) {
	j := k / parts
	if k%parts == 2 {
		n.outputWeights[j] = value
	} else {
		n.hiddenWeights[j][k%parts] = value
	}
}

func (n *network) hiddenOutputs(x, y float64) []float64 {
	outputs := make([]float64, len(n.hiddenBiases))
	for j := range n.hiddenBiases {
		outputs[j] = fmath.Tanh(n.hiddenBiases[j] + n.hiddenWeights[j][0]*x + n.hiddenWeights[j][1]*y)
	}
	return outputs
}

// predict is the probability the network gives to class 1.
func (n *network) predict(x, y float64) float64 {
	hidden := n.hiddenOutputs(x, y)
	total := n.outputBias
	for j := range hidden {
		total += n.outputWeights[j] * hidden[j]
	}
	return fmath.Sigmoid(total)
}

// randomNetwork draws weights evenly from -1 to 1, with biases at zero.
func randomNetwork(hidden int, prng *algoviz.Prng) *network {
	hiddenWeights := make([][]float64, hidden)
	for j := 0; j < hidden; j++ {
		fromX := prng.NextDouble()*2.0 - 1.0
		fromY := prng.NextDouble()*2.0 - 1.0
		hiddenWeights[j] = []float64{fromX, fromY}
	}
	outputWeights := make([]float64, hidden)
	for j := 0; j < hidden; j++ {
		outputWeights[j] = prng.NextDouble()*2.0 - 1.0
	}
	return newNetwork(hiddenWeights, make([]float64, hidden), outputWeights, 0.0)
}

// train is full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated.
func train(n *network, alive []bool, points [][3]float64, epochs int, rate float64) {
	hidden := len(n.hiddenBiases)
	for epoch := 0; epoch < epochs; epoch++ {
		slopes := make([]float64, n.size())
		biasSlopes := make([]float64, hidden)
		outputBiasSlope := 0.0
		for _, point := range points {
			x := point[0]
			y := point[1]
			values := n.hiddenOutputs(x, y)
			total := n.outputBias
			for j := 0; j < hidden; j++ {
				total += n.outputWeights[j] * values[j]
			}
			errorTerm := fmath.Sigmoid(total) - point[2]
			outputBiasSlope += errorTerm
			for j := 0; j < hidden; j++ {
				slopes[parts*j+2] += errorTerm * values[j]
				back := errorTerm * n.outputWeights[j] * (1.0 - values[j]*values[j])
				slopes[parts*j] += back * x
				slopes[parts*j+1] += back * y
				biasSlopes[j] += back
			}
		}
		count := float64(len(points))
		for k := 0; k < n.size(); k++ {
			if alive[k] {
				n.setWeight(k, n.weight(k)-rate*slopes[k]/count)
			}
		}
		for j := 0; j < hidden; j++ {
			n.hiddenBiases[j] -= rate * biasSlopes[j] / count
		}
		n.outputBias -= rate * outputBiasSlope / count
	}
}

// accuracy is the percentage of points the network puts in the right class.
func accuracy(n *network, points [][3]float64) int {
	right := 0
	for _, point := range points {
		if (n.predict(point[0], point[1]) >= 0.5) == (point[2] == 1.0) {
			right++
		}
	}
	return 100 * right / len(points)
}

// prune removes the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left.
func prune(n *network, alive []bool, keep int) int {
	var survivors []int
	for k := 0; k < n.size(); k++ {
		if alive[k] {
			survivors = append(survivors, k)
		}
	}
	slices.SortStableFunc(survivors, func(a, b int) int {
		if bySize := cmp.Compare(math.Abs(n.weight(a)), math.Abs(n.weight(b))); bySize != 0 {
			return bySize
		}
		return cmp.Compare(a, b)
	})
	removed := 0
	for i := 0; i < len(survivors)-keep; i++ {
		alive[survivors[i]] = false
		n.setWeight(survivors[i], 0.0)
		removed++
	}
	return removed
}

// masked is a copy of the network with the removed weights set to zero.
func masked(n *network, alive []bool) *network {
	c := n.copy()
	for k := 0; k < c.size(); k++ {
		if !alive[k] {
			c.setWeight(k, 0.0)
		}
	}
	return c
}

func showWeights(n *network, view *algoviz.Net) {
	view.SetWeights(1, n.hiddenWeights, n.hiddenBiases)
	view.SetWeights(2, [][]float64{n.outputWeights}, []float64{n.outputBias})
}

// show draws the weights (a removed one is a faint zero) and the network's output over the plane.
func show(n *network, view *algoviz.Net, plane *algoviz.Plane) {
	showWeights(n, view)
	plane.SetFieldScale(21, 21, n.predict, false, 0.0, 1.0)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	rule := input.Get("rule").Str()
	training := makePoints(prng, input.Get("train").Int(), rule)
	test := makePoints(prng, input.Get("test").Int(), rule)
	hidden := input.Get("hidden").Int()
	epochs := input.Get("epochs").Int()
	rate := input.Get("rate").Float()
	n := randomNetwork(hidden, prng)
	start := n.copy() // the values every weight had before training, kept for rewinding
	alive := make([]bool, n.size())
	for k := range alive {
		alive[k] = true
	}
	total := n.size()

	t.Legend("done", "Rewound beats a fresh start")
	t.Legend("rejected", "No better than the commoner class")
	view := t.Net("network", []int{2, hidden, 1}, []string{"x", "y"}, []string{"class 1"})
	plane := t.Plane("output", input.Get("plane"))
	for _, point := range training {
		dot := plane.Add(point[0], point[1])
		plane.Group(dot, int(point[2]))
	}
	rounds := input.Get("rounds").Ints()
	rows := []string{"dense"}
	for _, share := range rounds {
		rows = append(rows, strconv.Itoa(share)+"% removed")
	}
	table := t.Table("rounds", rows, []string{"weights", "pruned", "retrained", "rewound", "fresh start"})
	chart := t.Plot("test accuracy", []string{"pruned", "retrained", "rewound", "fresh start"},
		"% of weights removed", "test accuracy %", algoviz.YRange(0, 100))
	ones := 0
	for _, point := range test {
		if point[2] == 1.0 {
			ones++
		}
	}
	majority := 100 * max(ones, len(test)-ones) / len(test)
	chart.Reference("always the commoner class", float64(majority))

	train(n, alive, training, epochs, rate)
	dense := accuracy(n, test)
	show(n, view, plane)
	table.Set(0, 0, total)
	table.Set(0, 1, dense)
	chart.Reference("dense", float64(dense))
	t.Note("The dense network after " + strconv.Itoa(epochs) + " epochs: " + strconv.Itoa(total) + " weights, " + strconv.Itoa(dense) + "% right on " +
		strconv.Itoa(len(test)) + " test points")

	bestGap := 0
	bestRound := 0
	keep := total
	for r, share := range rounds {
		row := r + 1
		keep = total - (total*share+50)/100
		removed := prune(n, alive, keep)
		t.Set("weights left", keep)
		show(n, view, plane)
		pruned := accuracy(n, test)
		table.Set(row, 0, keep)
		table.Set(row, 1, pruned)
		chart.Add("pruned", float64(share), float64(pruned))
		t.Note("Remove the " + strconv.Itoa(removed) + " smallest weights: " + strconv.Itoa(keep) + " of " + strconv.Itoa(total) +
			" are left, and without retraining " + strconv.Itoa(pruned) + "% are right")

		train(n, alive, training, input.Get("retrain").Int(), rate)
		show(n, view, plane)
		retrained := accuracy(n, test)
		table.Set(row, 2, retrained)
		chart.Add("retrained", float64(share), float64(retrained))

		// The lottery ticket check: the same mask, trained from the start.
		ticket := masked(start, alive)
		showWeights(ticket, view)
		train(ticket, alive, training, epochs, rate)
		show(ticket, view, plane)
		rewound := accuracy(ticket, test)
		table.Set(row, 3, rewound)
		chart.Add("rewound", float64(share), float64(rewound))

		fresh := masked(randomNetwork(hidden, prng), alive)
		showWeights(fresh, view)
		train(fresh, alive, training, epochs, rate)
		show(fresh, view, plane)
		restarted := accuracy(fresh, test)
		table.Set(row, 4, restarted)
		chart.Add("fresh start", float64(share), float64(restarted))
		if rewound-restarted > bestGap {
			bestGap = rewound - restarted
			bestRound = row
		}
		t.Note("Retrained, the pruned network gets " + strconv.Itoa(retrained) + "%. The same " + strconv.Itoa(keep) +
			" connections trained from the start: " + strconv.Itoa(rewound) + "% with their original starting values, " +
			strconv.Itoa(restarted) + "% with fresh ones")
		show(n, view, plane)
	}

	if bestGap >= 5 {
		table.Mark(bestRound, 3, "done")
		t.Note("At " + rows[bestRound] + " the rewound ticket beats a fresh start by " + strconv.Itoa(bestGap) +
			" points: here the starting values matter, not only which connections survive")
	} else {
		t.Note("Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was learnt")
	}
	last := len(rounds)
	if table.Value(last, 2) <= majority+2 {
		table.Mark(last, 2, "rejected")
		t.Note("With " + strconv.Itoa(keep) + " weights left even retraining does no better than always answering the commoner class (" +
			strconv.Itoa(majority) + "%): too much was removed")
	}
}
