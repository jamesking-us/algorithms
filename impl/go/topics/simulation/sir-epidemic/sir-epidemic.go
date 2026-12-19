// The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//
// Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
// people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
// infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
// are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
// a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
// well-mixed population with the same R0, as fractions of it:
// S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
package sirepidemic

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	susceptible = 0
	infected    = 1
	recovered   = 2
)

var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}} // above, right, below, left

const substeps = 4 // RK4 steps per day

// contacts lists the people (r, c) meets today: its neighbours on the grid, or four people anywhere.
func contacts(n, r, c int, mixing string, prng *algoviz.Prng) [][2]int {
	var met [][2]int
	if mixing == "neighbours" {
		for _, step := range steps {
			nr := r + step[0]
			nc := c + step[1]
			if nr >= 0 && nr < n && nc >= 0 && nc < n {
				met = append(met, [2]int{nr, nc})
			}
		}
		return met
	}
	for k := 0; k < 4; k++ {
		cell := prng.NextInt(n * n)
		met = append(met, [2]int{cell / n, cell % n})
	}
	return met
}

// spread works out one day on the grid. people is the day before and is only read; returns the new day. Infected
// people act in reading order: each meets its contacts and infects them, then may recover.
func spread(grid *algoviz.Grid, people [][]int, mixing string, beta, gamma float64, prng *algoviz.Prng) [][]int {
	n := len(people)
	after := make([][]int, n)
	for r := 0; r < n; r++ {
		after[r] = slices.Clone(people[r])
	}
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			if people[r][c] != infected {
				continue
			}
			for _, met := range contacts(n, r, c, mixing, prng) {
				if after[met[0]][met[1]] == susceptible && prng.NextDouble() < beta {
					after[met[0]][met[1]] = infected
					grid.Mark(met[0], met[1], "path")
				}
			}
			if prng.NextDouble() < gamma {
				after[r][c] = recovered
				grid.Mark(r, c, "done")
			}
		}
	}
	return after
}

// derivative is {S', I', R'} for the well-mixed model.
func derivative(s, i, b, gamma float64) [3]float64 {
	infections := b * s * i
	recoveries := gamma * i
	return [3]float64{-infections, infections - recoveries, recoveries}
}

// rk4 takes one RK4 step of size h from {S, I, R}.
func rk4(y [3]float64, b, gamma, h float64) [3]float64 {
	s := y[0]
	i := y[1]
	r := y[2]
	k1 := derivative(s, i, b, gamma)
	k2 := derivative(s+h/2.0*k1[0], i+h/2.0*k1[1], b, gamma)
	k3 := derivative(s+h/2.0*k2[0], i+h/2.0*k2[1], b, gamma)
	k4 := derivative(s+h*k3[0], i+h*k3[1], b, gamma)
	return [3]float64{s + h/6.0*(k1[0]+2.0*k2[0]+2.0*k3[0]+k4[0]),
		i + h/6.0*(k1[1]+2.0*k2[1]+2.0*k3[1]+k4[1]),
		r + h/6.0*(k1[2]+2.0*k2[2]+2.0*k3[2]+k4[2])}
}

func count(people [][]int, state int) int {
	total := 0
	for _, row := range people {
		for _, person := range row {
			if person == state {
				total++
			}
		}
	}
	return total
}

// plotDay adds one day to the chart: the grid's fractions, then the equations'.
func plotDay(chart *algoviz.Plot, day int, people [][]int, y [3]float64) {
	total := float64(len(people) * len(people))
	d := float64(day)
	chart.Add("S grid", d, float64(count(people, susceptible))/total)
	chart.Add("I grid", d, float64(count(people, infected))/total)
	chart.Add("R grid", d, float64(count(people, recovered))/total)
	chart.Add("S model", d, y[0])
	chart.Add("I model", d, y[1])
	chart.Add("R model", d, y[2])
}

// epidemic runs both models for days days, from the same starting fractions. The grid stops when nobody is infected.
func epidemic(grid *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, people [][]int, mixing string, r0,
	gamma float64, days int, prng *algoviz.Prng) [][]int {
	beta := r0 * gamma / 4.0
	b := r0 * gamma
	total := len(people) * len(people)
	y := [3]float64{float64(count(people, susceptible)) / float64(total), float64(count(people, infected)) / float64(total),
		float64(count(people, recovered)) / float64(total)}
	plotDay(chart, 0, people, y)
	for day := 1; day <= days; day++ {
		people = spread(grid, people, mixing, beta, gamma, prng)
		for k := 0; k < substeps; k++ {
			y = rk4(y, b, gamma, 1.0/float64(substeps))
		}
		t.Set("day", day)
		plotDay(chart, day, people, y)
		if count(people, infected) == 0 {
			t.Note("Nobody on the grid is infected any more: " + strconv.Itoa(count(people, susceptible)) + " of " +
				strconv.Itoa(total) + " never caught it.")
			break
		}
	}
	return people
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("path", "Infected")
	t.Legend("done", "Recovered")
	t.Legend("visited", "Vaccinated")
	n := input.Get("size").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	row := "\"" + strings.Repeat(".", n) + "\""
	lines := make([]string, n)
	for r := range lines {
		lines[r] = row
	}
	grid := t.Grid("people", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(lines, ", ")+"]}"))
	people := make([][]int, n)
	for r := range people {
		people[r] = make([]int, n)
	}
	vaccinated := input.Get("vaccinated").Int()
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			if prng.NextInt(100) < vaccinated {
				people[r][c] = recovered
				grid.Mark(r, c, "visited")
			}
		}
	}
	for _, cell := range input.Get("infected").Items() {
		r := cell.At(0).Int()
		c := cell.At(1).Int()
		people[r][c] = infected
		grid.Mark(r, c, "path")
	}
	chart := t.Plot("epidemic", []string{"S grid", "I grid", "R grid", "S model", "I model", "R model"},
		"day", "fraction of people")
	r0 := input.Get("r0").Float()
	gamma := input.Get("gamma").Float()
	t.Set("R0", r0)
	t.Set("beta", r0*gamma/4.0)
	t.Set("gamma", gamma)
	epidemic(grid, chart, t, people, input.Get("mixing").Str(), r0, gamma, input.Get("days").Int(), prng)
}
