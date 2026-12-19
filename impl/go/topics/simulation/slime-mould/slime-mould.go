// Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
// model of Physarum polycephalum.
//
// Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
// either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
// Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
// and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
// trail of their own, which pulls the network towards them.
package slimemould

import (
	"slices"
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

var tau = 6.283185307179586

const (
	headings = 16                                      // an agent faces one of sixteen directions, 22.5 degrees apart
	tracked  = 8                                       // how many of the agents are drawn as points
	near     = 4.0                                     // an agent this many cells from a food cell, or closer, counts as near it
	topTenth = "trail in the strongest tenth of cells" // the chart's series
	nearFood = "agents near food"
)

// slimeMould holds the agents and the trail they share, in a square dish of size by size cells.
type slimeMould struct {
	size    int
	reach   float64 // how far ahead the sensors are, in cells
	spread  int     // how many headings the side sensors are from straight ahead
	turn    int     // how many headings an agent turns at a time
	deposit float64
	decay   float64
	sensing bool
	prng    *algoviz.Prng
	dx, dy  [headings]float64
	x, y    []float64
	heading []int
	trail   [][]float64 // trail[row][column]; row 0 is the bottom of the dish
}

func newSlimeMould(size, agents int, reach float64, spread, turn int, deposit, decay float64,
	sensing bool, prng *algoviz.Prng) *slimeMould {
	m := &slimeMould{size: size, reach: reach, spread: spread, turn: turn, deposit: deposit, decay: decay,
		sensing: sensing, prng: prng}
	for h := 0; h < headings; h++ {
		m.dx[h] = fmath.Cos(tau * float64(h) / headings)
		m.dy[h] = fmath.Sin(tau * float64(h) / headings)
	}
	m.x = make([]float64, agents)
	m.y = make([]float64, agents)
	m.heading = make([]int, agents)
	for i := 0; i < agents; i++ {
		m.x[i] = prng.NextDouble() * float64(size)
		m.y[i] = prng.NextDouble() * float64(size)
		m.heading[i] = prng.NextInt(headings)
	}
	m.trail = newTrail(size)
	return m
}

func newTrail(n int) [][]float64 {
	trail := make([][]float64, n)
	for r := range trail {
		trail[r] = make([]float64, n)
	}
	return trail
}

func (m *slimeMould) inside(px, py float64) bool {
	return 0.0 <= px && px < float64(m.size) && 0.0 <= py && py < float64(m.size)
}

// sensed is the trail under agent i's sensor in the given direction; -1 where the sensor is over the edge.
func (m *slimeMould) sensed(i, towards int) float64 {
	px := m.x[i] + m.reach*m.dx[towards]
	py := m.y[i] + m.reach*m.dy[towards]
	if !m.inside(px, py) {
		return -1.0
	}
	return m.trail[int(py)][int(px)]
}

// steer is the heading agent i takes this step.
func (m *slimeMould) steer(i int) int {
	now := m.heading[i]
	left := (now + m.turn) % headings
	right := (now + headings - m.turn) % headings
	if !m.sensing { // a blind agent wanders: straight on, left or right at random
		switch m.prng.NextInt(3) {
		case 0:
			return now
		case 1:
			return left
		default:
			return right
		}
	}
	ahead := m.sensed(i, now)
	toLeft := m.sensed(i, (now+m.spread)%headings)
	toRight := m.sensed(i, (now+headings-m.spread)%headings)
	if ahead > toLeft && ahead > toRight {
		return now
	}
	if ahead < toLeft && ahead < toRight { // stronger on both sides: pick one at random
		if m.prng.NextInt(2) == 0 {
			return left
		}
		return right
	}
	if toLeft > toRight {
		return left
	}
	if toRight > toLeft {
		return right
	}
	return now
}

// step: every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades.
func (m *slimeMould) step(food [][]int, foodAmount float64) {
	for i := 0; i < len(m.x); i++ {
		towards := m.steer(i)
		px := m.x[i] + m.dx[towards]
		py := m.y[i] + m.dy[towards]
		if !m.inside(px, py) { // at the wall: stay put and face a random way
			m.heading[i] = m.prng.NextInt(headings)
			continue
		}
		m.heading[i] = towards
		m.x[i] = px
		m.y[i] = py
		m.trail[int(py)][int(px)] += m.deposit
	}
	for _, cell := range food {
		m.trail[cell[1]][cell[0]] += foodAmount
	}
	m.trail = m.blurred()
}

// blurred makes each cell the average of the nine cells around it (cells beyond the edge count as empty), times
// the decay factor.
func (m *slimeMould) blurred() [][]float64 {
	n := m.size
	fresh := newTrail(n)
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			total := 0.0
			for rr := r - 1; rr < r+2; rr++ {
				for cc := c - 1; cc < c+2; cc++ {
					if 0 <= rr && rr < n && 0 <= cc && cc < n {
						total += m.trail[rr][cc]
					}
				}
			}
			fresh[r][c] = m.decay * total / 9.0
		}
	}
	return fresh
}

// concentration is the percentage of all the trail that lies in the strongest tenth of the cells.
func (m *slimeMould) concentration() float64 {
	values := make([]float64, m.size*m.size)
	for r := 0; r < m.size; r++ {
		for c := 0; c < m.size; c++ {
			values[r*m.size+c] = m.trail[r][c]
		}
	}
	slices.Sort(values)
	total := 0.0
	for _, value := range values {
		total += value
	}
	if total <= 0.0 {
		return 0.0
	}
	top := 0.0
	for k := 0; k < len(values)/10; k++ {
		top += values[len(values)-1-k]
	}
	return 100.0 * top / total
}

// nearFood is the percentage of the agents that are within near cells of the centre of a food cell.
func (m *slimeMould) nearFood(food [][]int) float64 {
	count := 0
	for i := 0; i < len(m.x); i++ {
		isClose := false
		for _, cell := range food {
			gapX := m.x[i] - (float64(cell[0]) + 0.5)
			gapY := m.y[i] - (float64(cell[1]) + 0.5)
			if gapX*gapX+gapY*gapY <= near*near {
				isClose = true
			}
		}
		if isClose {
			count++
		}
	}
	return 100.0 * float64(count) / float64(len(m.x))
}

// show colours the plane by the trail, clipped at bright so that food does not outshine the paths.
func (m *slimeMould) show(plane *algoviz.Plane, chart *algoviz.Plot, points []int, food [][]int, bright float64,
	steps int, t *algoviz.Tracer) {
	t.Set("step", steps)
	plane.SetField(m.size, m.size, func(px, py float64) float64 {
		value := m.trail[int(py)][int(px)]
		if value > bright {
			value = bright
		}
		return float64(int(value*1000.0+0.5)) / 1000.0
	}, false)
	for k := 0; k < len(points); k++ {
		plane.Move(points[k], float64(int(m.x[k])), float64(int(m.y[k])))
	}
	chart.Add(topTenth, float64(steps), m.concentration())
	if len(food) > 0 {
		chart.Add(nearFood, float64(steps), m.nearFood(food))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	size := input.Get("size").Int()
	agents := input.Get("agents").Int()
	colony := newSlimeMould(size, agents, input.Get("reach").Float(), input.Get("spread").Int(),
		input.Get("turn").Int(), input.Get("deposit").Float(), input.Get("decay").Float(),
		input.Get("sensing").Bool(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
	plane := t.Plane("dish", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(size-1)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(size-1)+"}"))
	var food [][]int
	for _, cell := range input.Get("food").Items() {
		food = append(food, cell.Ints())
	}
	series := []string{topTenth}
	if len(food) > 0 {
		series = append(series, nearFood)
	}
	chart := t.Plot("gathering", series, "step", "percent")
	t.Set("agents", agents)
	for _, cell := range food {
		plane.AddPoint(float64(cell[0]), float64(cell[1]), "food", "diamond")
	}
	var points []int
	for k := 0; k < min(tracked, agents); k++ {
		points = append(points, plane.Add(float64(int(colony.x[k])), float64(int(colony.y[k]))))
	}
	bright := input.Get("bright").Float()
	foodAmount := input.Get("food_amount").Float()
	total := input.Get("steps").Int()
	showEvery := input.Get("show_every").Int()
	colony.show(plane, chart, points, food, bright, 0, t)
	for steps := 1; steps <= total; steps++ {
		colony.step(food, foodAmount)
		if steps%showEvery == 0 || steps == total {
			colony.show(plane, chart, points, food, bright, steps, t)
		}
	}
}
