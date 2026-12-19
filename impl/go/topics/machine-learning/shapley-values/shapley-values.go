// Shapley values: sharing out one prediction among the features that produced it.
//
// The features are added to a baseline one at a time, in some order, and each is credited with the amount the
// model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
// (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
// the model is given its baseline value instead of its real one.
package shapleyvalues

import (
	"math"
	"strconv"
	"strings"

	"algoviz"
)

// same: two contributions closer than this are treated as equal.
const same = 1e-9

// model is a sum of products: output = bias + Σ weight·(the product of the inputs the term names).
type model struct {
	bias    float64
	weights []float64
	members [][]int
}

func newModel(spec algoviz.JSON) *model {
	m := &model{bias: spec.Get("bias").Float()}
	for _, term := range spec.Get("terms").Items() {
		m.weights = append(m.weights, term.Get("weight").Float())
		m.members = append(m.members, term.Get("of").Ints())
	}
	return m
}

func (m *model) output(x []float64) float64 {
	total := m.bias
	for k := range m.weights {
		product := m.weights[k]
		for _, i := range m.members[k] {
			product *= x[i]
		}
		total += product
	}
	return total
}

func holds(coalition, feature int) bool {
	return (coalition>>feature)&1 == 1
}

// coalitionOutput is the model's output with the coalition's features at their real values and the rest at the baseline.
//
// A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined.
func coalitionOutput(m *model, point, baseline []float64, coalition int) float64 {
	mixed := make([]float64, len(point))
	for i := range point {
		if holds(coalition, i) {
			mixed[i] = point[i]
		} else {
			mixed[i] = baseline[i]
		}
	}
	return m.output(mixed)
}

func coalitionName(names []string, coalition int) string {
	var present []string
	for i := range names {
		if holds(coalition, i) {
			present = append(present, names[i])
		}
	}
	if len(present) == 0 {
		return "none"
	}
	return strings.Join(present, "+")
}

func orderingName(names []string, order []int) string {
	var parts []string
	for _, i := range order {
		parts = append(parts, names[i])
	}
	return strings.Join(parts, ", ")
}

func firstOrdering(count int) []int {
	order := make([]int, count)
	for i := range order {
		order[i] = i
	}
	return order
}

// nextOrdering rearranges `order` into the next ordering in dictionary order; false if it was the last one.
func nextOrdering(order []int) bool {
	i := len(order) - 2
	for i >= 0 && order[i] > order[i+1] {
		i--
	}
	if i < 0 {
		return false
	}
	j := len(order) - 1
	for order[j] < order[i] {
		j--
	}
	order[i], order[j] = order[j], order[i]
	lo := i + 1
	hi := len(order) - 1
	for lo < hi {
		order[lo], order[hi] = order[hi], order[lo]
		lo++
		hi--
	}
	return true
}

// contributions is what each feature adds when the features join in this order, indexed by feature.
func contributions(outputs []float64, order []int) []float64 {
	gains := make([]float64, len(order))
	coalition := 0
	for _, feature := range order {
		joined := coalition | (1 << feature)
		gains[feature] = outputs[joined] - outputs[coalition]
		coalition = joined
	}
	return gains
}

// exactValues are the Shapley values: each feature's contribution averaged over every ordering.
func exactValues(outputs []float64, count int) []float64 {
	totals := make([]float64, count)
	order := firstOrdering(count)
	orderings := 0
	for {
		gains := contributions(outputs, order)
		for i := 0; i < count; i++ {
			totals[i] += gains[i]
		}
		orderings++
		if !nextOrdering(order) {
			break
		}
	}
	for i := 0; i < count; i++ {
		totals[i] /= float64(orderings)
	}
	return totals
}

// interchangeable reports whether a and b always add the same amount to any coalition that holds neither of them.
func interchangeable(outputs []float64, count, a, b int) bool {
	for coalition := 0; coalition < (1 << count); coalition++ {
		if holds(coalition, a) || holds(coalition, b) {
			continue
		}
		if math.Abs(outputs[coalition|(1<<a)]-outputs[coalition|(1<<b)]) > same {
			return false
		}
	}
	return true
}

// walk is the traced part: orderings are walked one at a time and the running averages kept.
type walk struct {
	t            *algoviz.Tracer
	names        []string
	outputs      []float64
	coalitions   *algoviz.Grid
	orderings    *algoviz.Grid
	chart        *algoviz.Plot
	totals       []float64
	first        []float64
	seen         int
	orderMatters bool
}

func newWalk(t *algoviz.Tracer, names []string, outputs []float64, coalitions *algoviz.Grid) *walk {
	w := &walk{t: t, names: names, outputs: outputs, coalitions: coalitions}
	w.orderings = t.Table("orderings", []string{}, names)
	w.chart = t.Plot("running average", names, "orderings so far", "average contribution")
	w.totals = make([]float64, len(names))
	return w
}

// take adds the features in this order, crediting each with the change in output as it joins.
func (w *walk) take(order []int) {
	row := w.orderings.AddRow(orderingName(w.names, order))
	gains := contributions(w.outputs, order)
	coalition := 0
	for _, feature := range order {
		coalition |= 1 << feature
		w.coalitions.Mark(coalition, 0, "active")
		w.orderings.SetReal(row, feature, gains[feature])
	}
	coalition = 0
	for _, feature := range order {
		coalition |= 1 << feature
		w.coalitions.Mark(coalition, 0, "idle")
	}
	if w.seen == 0 {
		w.first = gains
	}
	w.seen++
	for i := range w.names {
		if math.Abs(gains[i]-w.first[i]) > same {
			w.orderMatters = true
		}
		w.totals[i] += gains[i]
		w.chart.Add(w.names[i], float64(w.seen), w.totals[i]/float64(w.seen))
	}
	w.t.Set("orderings", w.seen)
}

func (w *walk) averages() []float64 {
	values := make([]float64, len(w.totals))
	for i := range w.totals {
		values[i] = w.totals[i] / float64(w.seen)
	}
	return values
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("features").Strs()
	count := len(names)
	point := input.Get("point").Floats()
	baseline := input.Get("baseline").Floats()
	m := newModel(input.Get("model"))
	samples := input.Get("samples").Int()
	t.Legend("active", "Coalitions this ordering passes through")
	t.Legend("done", "Interchangeable features")
	t.Legend("target", "Furthest from the exact value")

	columns := []string{"value here", "baseline", "Shapley value"}
	if samples > 0 {
		columns = []string{"value here", "baseline", "estimate", "exact"}
	}
	features := t.Table("features", names, columns)
	for i := 0; i < count; i++ {
		features.SetReal(i, 0, point[i])
		features.SetReal(i, 1, baseline[i])
	}

	// The model is run once for every coalition: members at their real values, the rest at the baseline.
	var coalitionNames []string
	for coalition := 0; coalition < (1 << count); coalition++ {
		coalitionNames = append(coalitionNames, coalitionName(names, coalition))
	}
	coalitions := t.Table("coalitions", coalitionNames, []string{"model output"})
	outputs := make([]float64, 1<<count)
	for coalition := range outputs {
		outputs[coalition] = coalitionOutput(m, point, baseline, coalition)
		coalitions.SetReal(coalition, 0, outputs[coalition])
	}
	prediction := outputs[len(outputs)-1]
	gap := prediction - outputs[0]
	t.Set("baseline output", outputs[0])
	t.Set("prediction", prediction)
	t.Set("prediction - baseline output", gap)
	t.Note("Each ordering adds the features to the baseline one at a time; a feature is credited with the change in output when it joins")

	w := newWalk(t, names, outputs, coalitions)
	if samples > 0 {
		prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
		for n := 0; n < samples; n++ {
			order := firstOrdering(count)
			algoviz.Shuffle(prng, order)
			w.take(order)
		}
	} else {
		order := firstOrdering(count)
		for {
			w.take(order)
			if !nextOrdering(order) {
				break
			}
		}
	}

	values := w.averages()
	total := 0.0
	for i := 0; i < count; i++ {
		features.SetReal(i, 2, values[i])
		total += values[i]
	}
	t.Set("sum of values", total)

	if samples > 0 {
		exact := exactValues(outputs, count)
		worst := 0
		for i := 0; i < count; i++ {
			features.SetReal(i, 3, exact[i])
			if math.Abs(values[i]-exact[i]) > math.Abs(values[worst]-exact[worst]) {
				worst = i
			}
		}
		errorTerm := math.Abs(values[worst] - exact[worst])
		t.Set("largest error", errorTerm)
		if errorTerm > same {
			features.Mark(worst, 2, "target")
			t.Note(strconv.Itoa(samples) + " sampled orderings still add up to the gap exactly, because every single ordering does; the split between features is what is off, most for " + names[worst])
		} else {
			t.Note(strconv.Itoa(samples) + " sampled orderings happen to give the exact values here")
		}
		return
	}

	twins := false
	for a := 0; a < count; a++ {
		for b := a + 1; b < count; b++ {
			if interchangeable(outputs, count, a, b) && math.Abs(values[a]) > same {
				features.Mark(a, 2, "done")
				features.Mark(b, 2, "done")
				twins = true
				t.Note(names[a] + " and " + names[b] + " add the same amount to every coalition that has neither, so they get equal credit")
			}
		}
	}
	if !w.orderMatters {
		t.Note("Every ordering gives each feature the same contribution: with no interactions in the model, order does not matter")
	} else if !twins {
		t.Note("What a feature adds depends on who joined before it; its Shapley value is the average over all " + strconv.Itoa(w.seen) + " orderings")
	}
	if math.Abs(total-gap) <= same {
		t.Note("The values add up to the prediction minus the baseline output: nothing is left over and nothing is counted twice")
	}
}
