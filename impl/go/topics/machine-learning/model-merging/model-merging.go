// Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//
// A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
// is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
// what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
// by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
// vectors, and the plain average of two separately trained networks is tried instead.
package modelmerging

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

func yes(condition bool) int {
	if condition {
		return 1
	}
	return 0
}

// label gives the tasks: which points of the square from -1 to 1 are class 1.
func label(rule string, x, y float64) int {
	switch rule {
	case "band":
		return yes(-0.4 < x && x < 0.4)
	case "stripe":
		return yes(-0.4 < y && y < 0.4)
	case "circle":
		return yes(x*x+y*y < 0.45)
	case "cross":
		return yes(x*y > 0.0)
	default:
		return yes(x > -0.2 && y > -0.2) // "corner"
	}
}

func makePoints(prng *algoviz.Prng, count int) [][2]float64 {
	var points [][2]float64
	for n := 0; n < count; n++ {
		x := prng.NextDouble()*2.0 - 1.0
		y := prng.NextDouble()*2.0 - 1.0
		points = append(points, [2]float64{x, y})
	}
	return points
}

// model has two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one
// flat list, in order: the hidden weights (from x, from y) for each neuron, the hidden biases, head
// 0's weights, head 1's weights, and the two head biases. Merging is arithmetic on such lists.
type model struct {
	hidden  int
	weights []float64
}

// headWeight is where the weight from hidden neuron j to a head is kept.
func (m *model) headWeight(head, j int) int {
	return 3*m.hidden + head*m.hidden + j
}

func (m *model) headBias(head int) int {
	return 5*m.hidden + head
}

func (m *model) hiddenOutputs(x, y float64) []float64 {
	values := make([]float64, m.hidden)
	for j := 0; j < m.hidden; j++ {
		values[j] = fmath.Tanh(m.weights[2*m.hidden+j] + m.weights[2*j]*x + m.weights[2*j+1]*y)
	}
	return values
}

// output is the probability a head gives to class 1.
func (m *model) output(head int, x, y float64) float64 {
	values := m.hiddenOutputs(x, y)
	total := m.weights[m.headBias(head)]
	for j := 0; j < m.hidden; j++ {
		total += m.weights[m.headWeight(head, j)] * values[j]
	}
	return fmath.Sigmoid(total)
}

// randomModel draws weights evenly from -scale to scale, with biases at zero.
func randomModel(hidden int, scale float64, prng *algoviz.Prng) *model {
	weights := make([]float64, 5*hidden+2)
	for k := 0; k < 2*hidden; k++ {
		weights[k] = (prng.NextDouble()*2.0 - 1.0) * scale
	}
	for k := 3 * hidden; k < 5*hidden; k++ {
		weights[k] = (prng.NextDouble()*2.0 - 1.0) * scale
	}
	return &model{hidden, weights}
}

// trained is a copy trained by full-batch gradient descent on the cross-entropy of the heads listed.
// A head not listed is not trained, but it still sees the hidden layer change under it.
func trained(m *model, points [][2]float64, rules []string, heads []int, epochs int, rate float64) *model {
	c := &model{m.hidden, slices.Clone(m.weights)}
	h := c.hidden
	w := c.weights
	for epoch := 0; epoch < epochs; epoch++ {
		slopes := make([]float64, len(w))
		for _, point := range points {
			x := point[0]
			y := point[1]
			values := c.hiddenOutputs(x, y)
			back := make([]float64, h)
			for _, head := range heads {
				total := w[c.headBias(head)]
				for j := 0; j < h; j++ {
					total += w[c.headWeight(head, j)] * values[j]
				}
				errorTerm := fmath.Sigmoid(total) - float64(label(rules[head], x, y))
				slopes[c.headBias(head)] += errorTerm
				for j := 0; j < h; j++ {
					slopes[c.headWeight(head, j)] += errorTerm * values[j]
					back[j] += errorTerm * w[c.headWeight(head, j)]
				}
			}
			for j := 0; j < h; j++ {
				signal := back[j] * (1.0 - values[j]*values[j])
				slopes[2*j] += signal * x
				slopes[2*j+1] += signal * y
				slopes[2*h+j] += signal
			}
		}
		for k := range w {
			w[k] -= rate * slopes[k] / float64(len(points))
		}
	}
	return c
}

func accuracy(m *model, head int, rule string, points [][2]float64) int {
	right := 0
	for _, point := range points {
		if (m.output(head, point[0], point[1]) >= 0.5) == (label(rule, point[0], point[1]) == 1) {
			right++
		}
	}
	return 100 * right / len(points)
}

// combined is base + scale · ((a - base) + (b - base)): both task vectors added to the base.
func combined(base, a, b *model, scale float64) *model {
	weights := make([]float64, len(base.weights))
	for k := range weights {
		weights[k] = base.weights[k] +
			scale*((a.weights[k]-base.weights[k])+(b.weights[k]-base.weights[k]))
	}
	return &model{base.hidden, weights}
}

func averaged(a, b *model) *model {
	weights := make([]float64, len(a.weights))
	for k := range weights {
		weights[k] = (a.weights[k] + b.weights[k]) / 2.0
	}
	return &model{a.hidden, weights}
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
	for n := 0; n < 80; n++ {
		better := 0.5 * (guess + x/guess)
		if better >= guess {
			break
		}
		guess = better
	}
	return guess
}

// twoPlaces writes a non-negative number as text with two decimals, the same in every language.
func twoPlaces(x float64) string {
	hundredths := int(x*100.0 + 0.5)
	return strconv.Itoa(hundredths/100) + "." + strconv.Itoa(hundredths/10%10) + strconv.Itoa(hundredths%10)
}

// cosine is the cosine of the angle between the two task vectors: 0 when they change unrelated weights.
func cosine(base, a, b *model) float64 {
	dot := 0.0
	lengthA := 0.0
	lengthB := 0.0
	for k := range base.weights {
		da := a.weights[k] - base.weights[k]
		db := b.weights[k] - base.weights[k]
		dot += da * db
		lengthA += da * da
		lengthB += db * db
	}
	if lengthA == 0.0 || lengthB == 0.0 {
		return 0.0
	}
	return dot / (squareRoot(lengthA) * squareRoot(lengthB))
}

// board is the table of models and the two planes, each showing one head's output over the square.
type board struct {
	tasks  []string
	test   [][2]float64
	planes []*algoviz.Plane
	table  *algoviz.Grid
}

func newBoard(t *algoviz.Tracer, rows, tasks []string, training, test [][2]float64, spec algoviz.JSON) *board {
	b := &board{tasks: tasks, test: test}
	b.table = t.Table("models", rows, []string{"task A (" + tasks[0] + ") %", "task B (" + tasks[1] + ") %"})
	for head := 0; head < 2; head++ {
		plane := t.Plane("task "+"AB"[head:head+1]+": "+tasks[head], spec)
		for _, point := range training {
			dot := plane.Add(point[0], point[1])
			plane.Group(dot, label(tasks[head], point[0], point[1]))
		}
		b.planes = append(b.planes, plane)
	}
	return b
}

// show draws both heads' outputs and fills the model's row with its test accuracy on each task.
func (b *board) show(m *model, row int) [2]int {
	var scores [2]int
	for head := 0; head < 2; head++ {
		b.planes[head].SetFieldScale(21, 21, func(x, y float64) float64 { return m.output(head, x, y) }, false, 0.0, 1.0)
		score := accuracy(m, head, b.tasks[head], b.test)
		b.table.Set(row, head, score)
		scores[head] = score
	}
	return scores
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	training := makePoints(prng, input.Get("train").Int())
	test := makePoints(prng, input.Get("test").Int())
	hidden := input.Get("hidden").Int()
	scale := input.Get("scale").Float()
	rate := input.Get("rate").Float()
	general := input.Get("pretrain").Strs()
	tasks := input.Get("tasks").Strs()
	shared := input.Get("shared_base").Bool()
	pretrainEpochs := input.Get("pretrain_epochs").Int()
	tuneEpochs := input.Get("tune_epochs").Int()
	t.Legend("done", "Merged model")
	t.Legend("rejected", "Merge failed")

	if !shared {
		b := newBoard(t, []string{"start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"},
			tasks, training, test, input.Get("plane"))
		first := trained(randomModel(hidden, scale, prng), training, general, []int{0, 1}, pretrainEpochs, rate)
		b.show(first, 0)
		second := trained(randomModel(hidden, scale, prng), training, general, []int{0, 1}, pretrainEpochs, rate)
		b.show(second, 1)
		t.Note("Two networks trained on the same general task (" + general[0] + " and " + general[1] +
			") from different random starts")
		tunedA := trained(first, training, tasks, []int{0}, tuneEpochs, rate)
		bestA := b.show(tunedA, 2)[0]
		tunedB := trained(second, training, tasks, []int{1}, tuneEpochs, rate)
		bestB := b.show(tunedB, 3)[1]
		merged := b.show(averaged(tunedA, tunedB), 4)
		if merged[0] < bestA-10 {
			b.table.Mark(4, 0, "rejected")
		}
		if merged[1] < bestB-10 {
			b.table.Mark(4, 1, "rejected")
		}
		t.Note("Averaging their weights gives " + strconv.Itoa(merged[0]) + "% on task A and " + strconv.Itoa(merged[1]) + "% on task B, against " +
			strconv.Itoa(bestA) + "% and " + strconv.Itoa(bestB) + "% for the two tuned networks: hidden neuron 3 of one network has nothing" +
			" to do with neuron 3 of the other, so their average is neither")
		return
	}

	b := newBoard(t, []string{"base", "tuned on A", "tuned on B", "average", "task arithmetic"}, tasks,
		training, test, input.Get("plane"))
	base := trained(randomModel(hidden, scale, prng), training, general, []int{0, 1}, pretrainEpochs, rate)
	b.show(base, 0)
	t.Note("The base: both heads trained on a general task (" + general[0] + " and " + general[1] + ") for " +
		strconv.Itoa(pretrainEpochs) + " epochs")
	tunedA := trained(base, training, tasks, []int{0}, tuneEpochs, rate)
	bestA := b.show(tunedA, 1)[0]
	t.Note("A copy fine-tuned on task A only (" + tasks[0] + "): " + strconv.Itoa(bestA) + "% on it")
	tunedB := trained(base, training, tasks, []int{1}, tuneEpochs, rate)
	bestB := b.show(tunedB, 2)[1]
	t.Note("Another copy fine-tuned on task B only (" + tasks[1] + "): " + strconv.Itoa(bestB) + "% on it")
	t.Set("cosine of task vectors", cosine(base, tunedA, tunedB))

	chart := t.Plot("scaled task vectors", []string{"task A", "task B"}, "scale", "test accuracy %",
		algoviz.YRange(0, 100))
	chart.Reference("tuned on A", float64(bestA))
	chart.Reference("tuned on B", float64(bestB))
	// The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
	chosen := 0.0
	chosenFit := -1
	for _, scaling := range input.Get("scales").Floats() {
		m := combined(base, tunedA, tunedB, scaling)
		chart.Add("task A", scaling, float64(accuracy(m, 0, tasks[0], test)))
		chart.Add("task B", scaling, float64(accuracy(m, 1, tasks[1], test)))
		fit := accuracy(m, 0, tasks[0], training) + accuracy(m, 1, tasks[1], training)
		if fit > chosenFit {
			chosenFit = fit
			chosen = scaling
		}
	}
	average := b.show(combined(base, tunedA, tunedB, 0.5), 3)
	t.Note("The average of the two copies is the base plus half of each task vector: " + strconv.Itoa(average[0]) + "% and " +
		strconv.Itoa(average[1]) + "%")
	t.Set("chosen scale", chosen)
	merged := b.show(combined(base, tunedA, tunedB, chosen), 4)
	worst := min(merged[0]-bestA, merged[1]-bestB)
	for head := 0; head < 2; head++ {
		if worst >= -5 {
			b.table.Mark(4, head, "done")
		} else {
			b.table.Mark(4, head, "rejected")
		}
	}
	if worst >= -5 {
		t.Note("Base + " + twoPlaces(chosen) + " x (both task vectors), the scale picked on the training points: " +
			strconv.Itoa(merged[0]) + "% and " + strconv.Itoa(merged[1]) + "%, within 5 points of each fine-tuned copy on its own task, in" +
			" one set of weights")
	} else {
		t.Note("Base + " + twoPlaces(chosen) + " x (both task vectors): " + strconv.Itoa(merged[0]) + "% and " + strconv.Itoa(merged[1]) +
			"%. Both tasks pull on the same hidden neurons, and the merge costs up to " + strconv.Itoa(-worst) +
			" points against the fine-tuned copies")
	}
}
