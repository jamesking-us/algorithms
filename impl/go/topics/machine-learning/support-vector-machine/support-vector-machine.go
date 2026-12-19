// Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.
package supportvectormachine

import (
	"math"
	"strconv"

	"algoviz"
)

const tolerance = 0.001 // stop when no pair of points breaks the optimality conditions by more than this

// pair is the maximal violating pair: i and j, and the b that each of them asks for.
type pair struct {
	i, j      int
	high, low float64
}

// machine is a linear support vector machine trained in its dual form.
//
// Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
// multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
// w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
type machine struct {
	plane   *algoviz.Plane
	alphas  *algoviz.Grid
	t       *algoviz.Tracer
	points  []int
	signs   []int
	c       float64
	alpha   []float64
	markers []int // the diamond over each support vector, or -1
	w1      float64
	w2      float64
	b       float64
}

func newMachine(plane *algoviz.Plane, alphas *algoviz.Grid, t *algoviz.Tracer, points, signs []int, c float64) *machine {
	m := &machine{plane: plane, alphas: alphas, t: t, points: points, signs: signs, c: c,
		alpha: make([]float64, len(points)), markers: make([]int, len(points))}
	for i := range m.markers {
		m.markers[i] = -1
	}
	return m
}

// line returns two points on the line w1·x + w2·y + b = level, on opposite edges of the plane.
// None if there is no line.
func line(plane *algoviz.Plane, w1, w2, b, level float64) [][2]float64 {
	if w1 == 0.0 && w2 == 0.0 {
		return nil
	}
	if math.Abs(w2) >= math.Abs(w1) { // closer to horizontal: one end on the left edge, one on the right
		return [][2]float64{
			{plane.XMin(), (level - b - w1*plane.XMin()) / w2},
			{plane.XMax(), (level - b - w1*plane.XMax()) / w2}}
	}
	return [][2]float64{
		{(level - b - w2*plane.YMin()) / w1, plane.YMin()},
		{(level - b - w2*plane.YMax()) / w1, plane.YMax()}}
}

// dot is the kernel: here the plain dot product of two points.
func (m *machine) dot(i, j int) float64 {
	p := m.plane
	return p.X(m.points[i])*p.X(m.points[j]) + p.Y(m.points[i])*p.Y(m.points[j])
}

// offset is the b that would put point k exactly on its own margin line: y_k - w·p_k.
func (m *machine) offset(k int) float64 {
	return float64(m.signs[k]) - (m.w1*m.plane.X(m.points[k]) + m.w2*m.plane.Y(m.points[k]))
}

// score is w·p + b for point k: positive on the +1 side of the line.
func (m *machine) score(k int) float64 {
	return m.w1*m.plane.X(m.points[k]) + m.w2*m.plane.Y(m.points[k]) + m.b
}

// canRaise reports whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a
// -1 point.
func (m *machine) canRaise(k int) bool {
	if m.signs[k] > 0 {
		return m.alpha[k] < m.c
	}
	return m.alpha[k] > 0.0
}

// canLower reports whether alpha_k·y_k may shrink.
func (m *machine) canLower(k int) bool {
	if m.signs[k] > 0 {
		return m.alpha[k] > 0.0
	}
	return m.alpha[k] < m.c
}

// worstPair finds the maximal violating pair: of the points free to move, i asks for the largest b
// and j for the smallest.
//
// At the optimum no point that may be raised asks for more than any point that may be
// lowered, and b sits between the two. i or j is -1 if there is none.
func (m *machine) worstPair() pair {
	i := -1
	j := -1
	high := 0.0
	low := 0.0
	for k := range m.points {
		value := m.offset(k)
		if m.canRaise(k) && (i < 0 || value > high) {
			i = k
			high = value
		}
		if m.canLower(k) && (j < 0 || value < low) {
			j = k
			low = value
		}
	}
	return pair{i, j, high, low}
}

// show draws the line and the two margin lines, where the score is +1 and -1.
func (m *machine) show() {
	m.plane.Path("boundary", line(m.plane, m.w1, m.w2, m.b, 0.0), false, "path")
	m.plane.Path("margin +1", line(m.plane, m.w1, m.w2, m.b, 1.0), false, nil)
	m.plane.Path("margin -1", line(m.plane, m.w1, m.w2, m.b, -1.0), false, nil)
}

// markSupport puts a diamond over point k while it is a support vector, and takes it away when it
// stops being one.
func (m *machine) markSupport(k int) {
	if m.alpha[k] > 0.0 && m.markers[k] < 0 {
		m.markers[k] = m.plane.AddPoint(m.plane.X(m.points[k]), m.plane.Y(m.points[k]), nil, "diamond")
		m.plane.Group(m.markers[k], (m.signs[k]+1)/2)
	} else if m.alpha[k] == 0.0 && m.markers[k] >= 0 {
		m.plane.Remove(m.markers[k])
		m.markers[k] = -1
	}
}

// step moves alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits
// 0 and C allow.
func (m *machine) step(i, j int, high, low float64) {
	// Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
	curvature := m.dot(i, i) + m.dot(j, j) - 2.0*m.dot(i, j)
	if curvature <= 0.0 {
		curvature = 1e-12 // two points in the same place: the objective is a straight line, so go to a limit
	}
	d := (high - low) / curvature
	roomI := m.alpha[i]
	if m.signs[i] > 0 {
		roomI = m.c - m.alpha[i]
	}
	roomJ := m.c - m.alpha[j]
	if m.signs[j] > 0 {
		roomJ = m.alpha[j]
	}
	d = min(d, min(roomI, roomJ))

	m.alpha[i] = m.alpha[i] + float64(m.signs[i])*d
	m.alpha[j] = m.alpha[j] - float64(m.signs[j])*d
	if d == roomI {
		// land exactly on the limit
		if m.signs[i] > 0 {
			m.alpha[i] = m.c
		} else {
			m.alpha[i] = 0.0
		}
	}
	if d == roomJ {
		if m.signs[j] > 0 {
			m.alpha[j] = 0.0
		} else {
			m.alpha[j] = m.c
		}
	}
	m.alphas.SetReal(0, i, m.alpha[i])
	m.alphas.SetReal(0, j, m.alpha[j])
	m.w1 += d * (m.plane.X(m.points[i]) - m.plane.X(m.points[j]))
	m.w2 += d * (m.plane.Y(m.points[i]) - m.plane.Y(m.points[j]))
}

// train improves the worst pair until no pair breaks the conditions by more than the tolerance.
// Returns whether that happened.
func (m *machine) train(maxSteps int) bool {
	for steps := 0; steps <= maxSteps; steps++ {
		worst := m.worstPair()
		if worst.i >= 0 && worst.j >= 0 {
			m.b = (worst.high + worst.low) / 2.0 // b halfway between what the two sides ask for
		}
		if steps > 0 {
			m.show()
		}
		if worst.i < 0 || worst.j < 0 || worst.high-worst.low < tolerance {
			return true
		}
		if steps == maxSteps {
			return false
		}
		m.t.Set("violation", worst.high-worst.low)
		m.plane.Pair(m.points[worst.i], m.points[worst.j])
		m.step(worst.i, worst.j, worst.high, worst.low)
		m.markSupport(worst.i)
		m.markSupport(worst.j)
	}
	return false
}

func (m *machine) supportVectors() int {
	count := 0
	for _, a := range m.alpha {
		if a > 0.0 {
			count++
		}
	}
	return count
}

// trainingErrors counts the points on the wrong side of the line, or on it.
func (m *machine) trainingErrors() int {
	wrong := 0
	for k := range m.points {
		if float64(m.signs[k])*m.score(k) <= 0.0 {
			wrong++
		}
	}
	return wrong
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points, signs []int
	var columns []string
	for _, item := range input.Get("points").Items() {
		label := item.At(2).Int()
		point := plane.AddPoint(item.At(0).Float(), item.At(1).Float(), strconv.Itoa(len(points)+1), "dot")
		plane.Group(point, label)
		points = append(points, point)
		if label == 1 {
			signs = append(signs, 1)
		} else {
			signs = append(signs, -1)
		}
		columns = append(columns, strconv.Itoa(len(points)))
	}
	alphas := t.Table("alpha", []string{"alpha"}, columns)
	t.Set("C", input.Get("c"))

	maxSteps := input.Get("max_steps").Int()
	m := newMachine(plane, alphas, t, points, signs, input.Get("c").Float())
	if !m.train(maxSteps) {
		t.Note("Stopped at the limit of " + strconv.Itoa(maxSteps) + " steps: some pair still breaks the conditions")
	}
	t.Set("violation", nil)
	t.Set("support vectors", m.supportVectors())
	t.Set("training errors", m.trainingErrors())
}
