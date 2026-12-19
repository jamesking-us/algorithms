// The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//
// Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
// neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a magnet
// at temperature T visits: pick a random spin and work out the change dE that flipping it would make. Flip it if
// dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large domains that all
// point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
package isingmodel

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// state is the mark of a spin: up or down.
func state(spin int) string {
	if spin == 1 {
		return "frontier"
	}
	return "visited"
}

// neighbourSum is the sum of the four neighbouring spins; the lattice wraps round at the edges.
func neighbourSum(spins [][]int, r, c int) int {
	n := len(spins)
	return spins[(r+n-1)%n][c] + spins[r][(c+1)%n] + spins[(r+1)%n][c] + spins[r][(c+n-1)%n]
}

// energy is -(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below.
func energy(spins [][]int) int {
	n := len(spins)
	total := 0
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			total -= spins[r][c] * (spins[r][(c+1)%n] + spins[(r+1)%n][c])
		}
	}
	return total
}

// attempt makes one Metropolis step. Returns r, c, delta and whether the spin flipped.
func attempt(spins [][]int, temperature float64, prng *algoviz.Prng) (int, int, int, bool) {
	n := len(spins)
	r := prng.NextInt(n)
	c := prng.NextInt(n)
	delta := 2 * spins[r][c] * neighbourSum(spins, r, c)
	flip := delta <= 0 || prng.NextDouble() < fmath.Exp(float64(-delta)/temperature)
	if flip {
		spins[r][c] = -spins[r][c]
	}
	return r, c, delta, flip
}

// metropolis runs sweeps sweeps. The first detailed attempts are shown one by one; after that the lattice is
// redrawn once at the end of every sweep.
func metropolis(lattice *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, spins [][]int, temperature float64,
	sweeps, detailed int, prng *algoviz.Prng) {
	n := len(spins)
	e := energy(spins)
	m := 0
	shown := make([][]int, n) // the lattice as last drawn
	for r := 0; r < n; r++ {
		shown[r] = slices.Clone(spins[r])
		for _, spin := range spins[r] {
			m += spin
		}
	}
	t.Set("energy", e)
	t.Set("magnetisation", m)
	chart.Add("energy", 0, float64(e)/float64(n*n))
	chart.Add("magnetisation", 0, float64(m)/float64(n*n))
	for sweep := 1; sweep <= sweeps; sweep++ {
		for k := 0; k < n*n; k++ {
			step := (sweep-1)*n*n + k
			if step == detailed {
				t.Note("From here on the lattice is redrawn once per sweep of " + strconv.Itoa(n*n) + " attempts.")
			}
			if step >= detailed {
				t.Pause()
			}
			r, c, delta, flipped := attempt(spins, temperature, prng)
			lattice.Mark(r, c, "active")
			if flipped {
				e += delta
				m += 2 * spins[r][c]
				t.Set("energy", e)
			}
			lattice.Mark(r, c, state(spins[r][c]))
			if step < detailed {
				shown[r][c] = spins[r][c]
			}
		}
		t.Resume()
		for r := 0; r < n; r++ {
			for c := 0; c < n; c++ {
				if shown[r][c] != spins[r][c] {
					shown[r][c] = spins[r][c]
					lattice.Mark(r, c, state(spins[r][c]))
				}
			}
		}
		t.Set("sweep", sweep)
		t.Set("energy", e)
		t.Set("magnetisation", m)
		chart.Add("energy", float64(sweep), float64(e)/float64(n*n))
		chart.Add("magnetisation", float64(sweep), float64(m)/float64(n*n))
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Spin up")
	t.Legend("visited", "Spin down")
	t.Legend("active", "Trying to flip")
	n := input.Get("size").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	random := input.Get("start").Str() == "random"
	spins := make([][]int, n)
	for r := 0; r < n; r++ {
		spins[r] = make([]int, n)
		for c := 0; c < n; c++ {
			if random {
				spins[r][c] = 1 - 2*prng.NextInt(2)
			} else {
				spins[r][c] = 1
			}
		}
	}
	row := "\"" + strings.Repeat(".", n) + "\""
	rows := make([]string, n)
	for r := range rows {
		rows[r] = row
	}
	lattice := t.Grid("lattice", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(rows, ", ")+"]}"))
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			lattice.Mark(r, c, state(spins[r][c]))
		}
	}
	chart := t.Plot("measurements", []string{"energy", "magnetisation"}, "sweep", "per spin")
	temperature := input.Get("temperature").Float()
	t.Set("T", temperature)
	metropolis(lattice, chart, t, spins, temperature, input.Get("sweeps").Int(), input.Get("detailed").Int(), prng)
}
