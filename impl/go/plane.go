package algoviz

import (
	"fmt"
	"slices"
)

// Plane holds points in two dimensions, optionally over a scalar field such as a fitness
// landscape. Points are numbered from 0 in the order they are added.
type Plane struct {
	t                      *Tracer
	id                     string
	xMin, xMax, yMin, yMax float64
	x, y                   []float64
}

// Plane makes an empty plane from the standard shape {"x_min": 0, "x_max": 1, "y_min": 0,
// "y_max": 1}, with optional "x_label" and "y_label".
func (t *Tracer) Plane(id string, spec JSON) *Plane {
	t.claim(id, "plane")
	p := &Plane{t: t, id: id, xMin: spec.Get("x_min").Float(), xMax: spec.Get("x_max").Float(),
		yMin: spec.Get("y_min").Float(), yMax: spec.Get("y_max").Float()}
	t.emit("plane.new", "id", id, "x_min", p.xMin, "x_max", p.xMax, "y_min", p.yMin, "y_max", p.yMax,
		"x_label", spec.Get("x_label"), "y_label", spec.Get("y_label"))
	return p
}

// XMin returns the left edge of the plane.
func (p *Plane) XMin() float64 { return p.xMin }

// XMax returns the right edge of the plane.
func (p *Plane) XMax() float64 { return p.xMax }

// YMin returns the bottom edge of the plane.
func (p *Plane) YMin() float64 { return p.yMin }

// YMax returns the top edge of the plane.
func (p *Plane) YMax() float64 { return p.yMax }

func (p *Plane) sample(cols, rows int, f func(x, y float64) float64) []float64 {
	values := make([]float64, 0, cols*rows)
	for r := 0; r < rows; r++ {
		y := p.yMin + (p.yMax-p.yMin)*float64(r)/float64(rows-1)
		for c := 0; c < cols; c++ {
			x := p.xMin + (p.xMax-p.xMin)*float64(c)/float64(cols-1)
			values = append(values, f(x, y))
		}
	}
	return values
}

// SetField shows the function f(x, y) over the plane, sampled on a cols-by-rows lattice that
// includes the edges. With relief the field is drawn as a landscape and points sit on its
// surface; otherwise it colours a flat chart, fitted to the field's own range.
func (p *Plane) SetField(cols, rows int, f func(x, y float64) float64, relief bool) {
	values := p.sample(cols, rows, f)
	p.t.emit("plane.field", "id", p.id, "cols", cols, "rows", rows, "values", values, "relief", relief)
}

// SetFieldScale is SetField with colours (and heights) on the fixed scale lo..hi, so that they
// mean the same in every field drawn.
func (p *Plane) SetFieldScale(cols, rows int, f func(x, y float64) float64, relief bool, lo, hi float64) {
	values := p.sample(cols, rows, f)
	p.t.emit("plane.field", "id", p.id, "cols", cols, "rows", rows, "values", values, "relief", relief,
		"lo", lo, "hi", hi)
}

// Add adds a dot with no label and returns its number.
func (p *Plane) Add(x, y float64) int { return p.AddPoint(x, y, nil, "dot") }

// AddPoint adds a point with a label (a string, or nil for none) and a shape, "dot" or
// "diamond" (for a point that stands for something computed, such as a cluster centre), and
// returns its number.
func (p *Plane) AddPoint(x, y float64, label any, shape string) int {
	p.x = append(p.x, x)
	p.y = append(p.y, y)
	point := len(p.x) - 1
	p.t.emit("plane.add", "id", p.id, "point", point, "x", x, "y", y,
		"label", nullableString("a point's label", label), "shape", shape)
	return point
}

// X returns where the point is across.
func (p *Plane) X(point int) float64 { return p.x[point] }

// Y returns where the point is up.
func (p *Plane) Y(point int) float64 { return p.y[point] }

// Move moves a point.
func (p *Plane) Move(point int, x, y float64) {
	p.x[point] = x
	p.y[point] = y
	p.t.emit("plane.move", "id", p.id, "point", point, "x", x, "y", y)
}

// Remove removes a point.
func (p *Plane) Remove(point int) { p.RemoveAll([]int{point}) }

// RemoveAll removes several points in one step.
func (p *Plane) RemoveAll(points []int) {
	p.t.emit("plane.remove", "id", p.id, "points", points)
}

// Mark gives a point a state until it is marked again.
func (p *Plane) Mark(point int, state string) { p.MarkAll([]int{point}, state) }

// MarkAll gives several points the same state in one step.
func (p *Plane) MarkAll(points []int, state string) {
	p.t.emit("plane.mark", "id", p.id, "points", points, "state", state)
}

// Group puts a point in a numbered group, drawn as a colour.
func (p *Plane) Group(point, group int) {
	p.t.emit("plane.group", "id", p.id, "point", point, "group", group)
}

// Ungroup takes a point out of its group.
func (p *Plane) Ungroup(point int) {
	p.t.emit("plane.group", "id", p.id, "point", point, "group", nil)
}

// Probe records that the function being optimised was evaluated at the point.
func (p *Plane) Probe(point int) { p.t.emit("plane.probe", "id", p.id, "point", point) }

// Pair records that two points are being compared, measured or combined.
func (p *Plane) Pair(a, b int) { p.t.emit("plane.pair", "id", p.id, "a", a, "b", b) }

// Path draws a named line through the positions, replacing any earlier one of that name; an
// empty list removes it. state colours it: a state name, or nil for none.
func (p *Plane) Path(name string, points [][2]float64, closed bool, state any) {
	p.t.emit("plane.path", "id", p.id, "name", name, "points", positions(points), "closed", closed,
		"state", nullableString("a path's state", state))
}

// FilledPath is a closed Path whose enclosed region, such as a circle, a bounding box or a
// feasible region, is shaded faintly in its colour under the points.
func (p *Plane) FilledPath(name string, points [][2]float64, state any) {
	p.t.emit("plane.path", "id", p.id, "name", name, "points", positions(points), "closed", true,
		"state", nullableString("a path's state", state), "fill", true)
}

func positions(points [][2]float64) [][]float64 {
	out := make([][]float64, len(points))
	for i, point := range points {
		out[i] = []float64{point[0], point[1]}
	}
	return out
}

// Extend adds one more position to the end of a named line, creating it if need be.
func (p *Plane) Extend(name string, x, y float64) {
	p.t.emit("plane.extend", "id", p.id, "name", name, "x", x, "y", y)
}

// Plot is a line chart of numbers the algorithm produces as it runs.
type Plot struct {
	t  *Tracer
	id string
}

// PlotOption changes how a Plot draws its vertical axis or its series.
type PlotOption func(*plotOptions)

type plotOptions struct {
	logY       bool
	yRange     bool
	yMin, yMax float64
	steps      []string
}

// LogY draws the vertical axis on a logarithmic scale.
func LogY() PlotOption { return func(o *plotOptions) { o.logY = true } }

// YRange fixes the ends of the vertical axis instead of fitting them to the data.
func YRange(lo, hi float64) PlotOption {
	return func(o *plotOptions) { o.yRange, o.yMin, o.yMax = true, lo, hi }
}

// Steps draws the named series as step functions, level until the next point.
func Steps(series ...string) PlotOption {
	return func(o *plotOptions) { o.steps = append(o.steps, series...) }
}

// Plot makes a line chart with the named series. The axis labels are strings, or nil for none.
// Options follow: t.Plot("cost", []string{"total"}, "step", "cost", algoviz.LogY()).
func (t *Tracer) Plot(id string, series []string, xLabel, yLabel any, options ...PlotOption) *Plot {
	t.claim(id, "plot")
	var o plotOptions
	for _, option := range options {
		option(&o)
	}
	fields := []any{"id", id, "series", series, "x_label", nullableString("x_label", xLabel),
		"y_label", nullableString("y_label", yLabel)}
	if o.logY {
		fields = append(fields, "y_scale", "log")
	}
	if o.yRange {
		fields = append(fields, "y_min", o.yMin, "y_max", o.yMax)
	}
	if len(o.steps) > 0 {
		for _, name := range o.steps {
			if !slices.Contains(series, name) {
				panic(fmt.Sprintf("no series named %q", name))
			}
		}
		styles := make([]string, len(series))
		for i, name := range series {
			styles[i] = "line"
			if slices.Contains(o.steps, name) {
				styles[i] = "step"
			}
		}
		fields = append(fields, "styles", styles)
	}
	t.emit("plot.new", fields...)
	return &Plot{t: t, id: id}
}

// Add adds a point to the end of a series.
func (p *Plot) Add(series string, x, y float64) {
	p.t.emit("plot.add", "id", p.id, "series", series, "x", x, "y", y)
}

// Reference draws a named horizontal line at height y, such as a threshold or a target,
// replacing any earlier one of that name.
func (p *Plot) Reference(name string, y float64) {
	p.t.emit("plot.reference", "id", p.id, "name", name, "y", y)
}

// ClearReference removes the named horizontal line.
func (p *Plot) ClearReference(name string) {
	p.t.emit("plot.reference", "id", p.id, "name", name, "y", nil)
}

// Net is a picture of a layered, fully connected neural network. It holds nothing: the
// network's numbers live in the topic's own slices, and the Net shows them. Layer 0 is the inputs.
type Net struct {
	t  *Tracer
	id string
}

// Net makes a network with layers[k] neurons in layer k. inputs and outputs name the neurons
// of the first and last layers; nil for no names.
func (t *Tracer) Net(id string, layers []int, inputs, outputs []string) *Net {
	t.claim(id, "net")
	t.emit("net.new", "id", id, "layers", layers, "inputs", nilOrList(inputs), "outputs", nilOrList(outputs))
	return &Net{t: t, id: id}
}

func nilOrList(items []string) any {
	if items == nil {
		return nil
	}
	return items
}

// SetWeights shows the connections into layer (1 or more): weights[j][i] is the weight from
// neuron i of the layer before to neuron j, and biases[j] the bias of neuron j.
func (n *Net) SetWeights(layer int, weights [][]float64, biases []float64) {
	n.t.emit("net.weights", "id", n.id, "layer", layer, "weights", weights, "biases", biases)
}

// Activate shows the outputs of the neurons in layer. For layer 0 these are the inputs.
func (n *Net) Activate(layer int, values []float64) {
	n.t.emit("net.activate", "id", n.id, "layer", layer, "values", values)
}

// Error shows the error signal at the neurons in layer, as backpropagation computes it.
func (n *Net) Error(layer int, values []float64) {
	n.t.emit("net.error", "id", n.id, "layer", layer, "values", values)
}

// Clear stops showing outputs and error signals. Weights stay.
func (n *Net) Clear() { n.t.emit("net.clear", "id", n.id) }
