// Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//
// The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
// together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
// has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
// minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
// column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
package sparseautoencoder

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// radius: a unit's dot is drawn this far along its direction, inside the ring of feature labels.
const radius = 0.6

// match: a unit within about 8 degrees of a feature's direction (cosine 0.99) has found it.
const match = 0.99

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

// featureDirections gives a unit vector for each angle, given in degrees.
func featureDirections(angles algoviz.JSON) [][]float64 {
	directions := make([][]float64, angles.Len())
	for i := range directions {
		turn := angles.At(i).Float() * fmath.Pi / 180.0
		directions[i] = []float64{fmath.Cos(turn), fmath.Sin(turn)}
	}
	return directions
}

// makeActivations: each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the
// point is their weighted sum.
func makeActivations(prng *algoviz.Prng, count int, directions [][]float64, sparsity float64) [][]float64 {
	points := make([][]float64, count)
	for n := 0; n < count; n++ {
		x := 0.0
		y := 0.0
		for _, direction := range directions {
			value := prng.NextDouble()
			keep := prng.NextDouble()
			if keep >= sparsity {
				x += value * direction[0]
				y += value * direction[1]
			}
		}
		points[n] = []float64{x, y}
	}
	return points
}

// autoencoder has `units` hidden ReLU units between two numbers in and two numbers out.
type autoencoder struct {
	decoder [][]float64 // one direction per unit, kept one unit long
	encoder [][]float64
	bias    []float64
}

func newAutoencoder(units int, prng *algoviz.Prng) *autoencoder {
	m := &autoencoder{decoder: make([][]float64, units), encoder: make([][]float64, units)}
	for j := 0; j < units; j++ {
		x := prng.NextGaussian()
		y := prng.NextGaussian()
		length := squareRoot(x*x + y*y)
		if length > 0.0 {
			m.decoder[j] = []float64{x / length, y / length}
		} else {
			m.decoder[j] = []float64{1.0, 0.0}
		}
		// Each unit starts by reading along the direction it writes.
		m.encoder[j] = slices.Clone(m.decoder[j])
	}
	m.bias = make([]float64, units)
	return m
}

// encode is f = ReLU(E·x + b): how strongly each unit fires on this point.
func (m *autoencoder) encode(point []float64) []float64 {
	code := make([]float64, len(m.bias))
	for j := range m.bias {
		total := m.bias[j] + m.encoder[j][0]*point[0] + m.encoder[j][1]*point[1]
		if total > 0.0 {
			code[j] = total
		}
	}
	return code
}

// decode is x' = D·f: every firing unit adds its direction, scaled by how strongly it fires.
func (m *autoencoder) decode(code []float64) []float64 {
	x := 0.0
	y := 0.0
	for j := range code {
		x += code[j] * m.decoder[j][0]
		y += code[j] * m.decoder[j][1]
	}
	return []float64{x, y}
}

// step takes one step of gradient descent on squared error + penalty · (sum of the code), over all the points.
func (m *autoencoder) step(points [][]float64, penalty, rate float64) {
	units := len(m.bias)
	encoderSlope := make([][2]float64, units)
	decoderSlope := make([][2]float64, units)
	biasSlope := make([]float64, units)
	for _, point := range points {
		code := m.encode(point)
		rebuilt := m.decode(code)
		errorX := 2.0 * (rebuilt[0] - point[0])
		errorY := 2.0 * (rebuilt[1] - point[1])
		for j := 0; j < units; j++ {
			if code[j] > 0.0 {
				decoderSlope[j][0] += errorX * code[j]
				decoderSlope[j][1] += errorY * code[j]
				// The penalty pulls every firing unit down by the same amount, however strongly it fires.
				back := errorX*m.decoder[j][0] + errorY*m.decoder[j][1] + penalty
				encoderSlope[j][0] += back * point[0]
				encoderSlope[j][1] += back * point[1]
				biasSlope[j] += back
			}
		}
	}
	count := float64(len(points))
	for j := 0; j < units; j++ {
		m.encoder[j][0] -= rate * encoderSlope[j][0] / count
		m.encoder[j][1] -= rate * encoderSlope[j][1] / count
		m.bias[j] -= rate * biasSlope[j] / count
		x := m.decoder[j][0] - rate*decoderSlope[j][0]/count
		y := m.decoder[j][1] - rate*decoderSlope[j][1]/count
		// Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
		length := squareRoot(x*x + y*y)
		if length > 0.0 {
			m.decoder[j] = []float64{x / length, y / length}
		}
	}
}

// measures is what the autoencoder does on the points: how well it rebuilds them and how many units it uses.
type measures struct {
	fired  []int   // the number of points each unit fires on
	error  float64 // mean squared distance between a point and its rebuilt copy
	active float64 // mean number of units firing on a point
}

func measure(m *autoencoder, points [][]float64) measures {
	units := len(m.bias)
	fired := make([]int, units)
	total := 0.0
	firing := 0
	for _, point := range points {
		code := m.encode(point)
		rebuilt := m.decode(code)
		total += (rebuilt[0]-point[0])*(rebuilt[0]-point[0]) +
			(rebuilt[1]-point[1])*(rebuilt[1]-point[1])
		for j := 0; j < units; j++ {
			if code[j] > 0.0 {
				fired[j]++
				firing++
			}
		}
	}
	return measures{fired, total / float64(len(points)), float64(firing) / float64(len(points))}
}

// cosine is the cosine of the angle between two unit vectors.
func cosine(a, b []float64) float64 {
	return a[0]*b[0] + a[1]*b[1]
}

// nearestFeature is the feature whose direction is closest to this unit's (the largest cosine; the first one on a tie).
func nearestFeature(direction []float64, features [][]float64) int {
	best := 0
	for i := 1; i < len(features); i++ {
		if cosine(direction, features[i]) > cosine(direction, features[best]) {
			best = i
		}
	}
	return best
}

// percent writes a share as a whole percentage, rounded half away from zero.
func percent(share float64) int {
	scaled := share * 100.0
	if scaled >= 0.0 {
		return int(scaled + 0.5)
	}
	return -int(-scaled + 0.5)
}

// isShown: most of the movement is early, so show every `every` epochs for the first ten times, then a tenth as often.
func isShown(epoch, every, epochs int) bool {
	if epoch == epochs {
		return true
	}
	if epoch <= 10*every {
		return epoch%every == 0
	}
	return epoch%(10*every) == 0
}

// draw moves each unit's dot to where its direction points now.
func draw(m *autoencoder, plane *algoviz.Plane, dots []int) {
	for j := range dots {
		plane.Move(dots[j], radius*m.decoder[j][0], radius*m.decoder[j][1])
	}
}

// report fills the table of units; returns how many features some living unit points along, and how many units never fire.
func report(m *autoencoder, ms measures, features [][]float64, names []string,
	count int, table *algoviz.Grid, plane *algoviz.Plane, dots []int) (int, int) {
	found := make([]bool, len(features))
	dead := 0
	for j := range dots {
		nearest := nearestFeature(m.decoder[j], features)
		closeness := cosine(m.decoder[j], features[nearest])
		table.SetText(j, 0, names[nearest])
		table.Set(j, 1, percent(closeness))
		table.Set(j, 2, percent(float64(ms.fired[j])/float64(count)))
		if ms.fired[j] == 0 {
			dead++
			table.Mark(j, 2, "target")
			plane.Mark(dots[j], "target")
		} else if closeness >= match {
			found[nearest] = true
			table.Mark(j, 0, "done")
			plane.Mark(dots[j], "done")
		}
	}
	hits := 0
	for _, hit := range found {
		if hit {
			hits++
		}
	}
	return hits, dead
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("names").Strs()
	features := featureDirections(input.Get("angles"))
	units := input.Get("units").Int()
	penalty := input.Get("penalty").Float()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	points := makeActivations(prng, input.Get("examples").Int(), features, input.Get("sparsity").Float())
	m := newAutoencoder(units, prng)
	t.Legend("done", "On a feature's direction")
	t.Legend("target", "Dead unit")

	plane := t.Plane("directions", input.Get("plane"))
	for i := range features {
		plane.AddPoint(features[i][0], features[i][1], names[i], "diamond")
		plane.Path(names[i], [][2]float64{{0.0, 0.0}, {features[i][0], features[i][1]}}, false, nil)
	}
	var dots []int
	var unitNames []string
	for j := 0; j < units; j++ {
		unitNames = append(unitNames, "u"+strconv.Itoa(j+1))
		dots = append(dots, plane.AddPoint(radius*m.decoder[j][0], radius*m.decoder[j][1], unitNames[j], "dot"))
	}
	errorChart := t.Plot("error", []string{"error"}, "epoch", "reconstruction error")
	activeChart := t.Plot("active", []string{"active"}, "epoch", "units firing per point")
	t.Set("penalty", penalty)
	t.Set("epoch", 0)
	ms := measure(m, points)
	errorChart.Add("error", 0, ms.error)
	activeChart.Add("active", 0, ms.active)

	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	rate := input.Get("rate").Float()
	for epoch := 1; epoch <= epochs; epoch++ {
		m.step(points, penalty, rate)
		if isShown(epoch, every, epochs) {
			t.Set("epoch", epoch)
			draw(m, plane, dots)
			ms = measure(m, points)
			errorChart.Add("error", float64(epoch), ms.error)
			activeChart.Add("active", float64(epoch), ms.active)
		}
	}

	table := t.Table("units", unitNames, []string{"nearest", "cosine %", "fires %"})
	found, dead := report(m, ms, features, names, len(points), table, plane, dots)
	t.Set("features found", found)
	t.Set("dead units", dead)
	switch {
	case dead == units:
		t.Note("Every unit is dead: none fires on any point, so every point is rebuilt as the origin")
	case penalty == 0.0:
		t.Note("With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature")
	case found == len(features):
		t.Note("All " + strconv.Itoa(found) + " hidden directions are found, each by a unit of its own")
	case units < len(features):
		t.Note(strconv.Itoa(units) + " units cannot give " + strconv.Itoa(len(features)) + " features a direction each. Features found: " +
			strconv.Itoa(found) + "; the other units sit between features or never fire")
	default:
		t.Note(strconv.Itoa(found) + " of " + strconv.Itoa(len(features)) + " hidden directions are found; " + strconv.Itoa(dead) + " of " + strconv.Itoa(units) +
			" units are dead")
	}
}
