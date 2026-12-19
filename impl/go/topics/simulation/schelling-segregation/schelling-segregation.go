// Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//
// Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
// occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
// content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
// everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
// single-group neighbourhoods.
package schellingsegregation

import (
	"strings"

	"algoviz"
)

const empty = 0

var around = [][2]int{{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}}

// state is the mark of each group.
func state(group int) string {
	if group == 1 {
		return "visited"
	}
	return "active"
}

// neighbours counts how many of the occupied cells around (r, c) hold the same group, and how many are occupied.
func neighbours(town [][]int, r, c int) (int, int) {
	n := len(town)
	same := 0
	occupied := 0
	for _, step := range around {
		nr := r + step[0]
		nc := c + step[1]
		if nr >= 0 && nr < n && nc >= 0 && nc < n && town[nr][nc] != empty {
			occupied++
			if town[nr][nc] == town[r][c] {
				same++
			}
		}
	}
	return same, occupied
}

// content: at least similar percent of the agent's neighbours are like it (in whole numbers: no rounding).
func content(town [][]int, r, c, similar int) bool {
	same, occupied := neighbours(town, r, c)
	return same*100 >= similar*occupied
}

// similarity is the percentage of all agents' neighbours that belong to the agent's own group.
func similarity(town [][]int) float64 {
	n := len(town)
	sameTotal := 0
	occupiedTotal := 0
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			if town[r][c] != empty {
				same, occupied := neighbours(town, r, c)
				sameTotal += same
				occupiedTotal += occupied
			}
		}
	}
	if occupiedTotal > 0 {
		return 100.0 * float64(sameTotal) / float64(occupiedTotal)
	}
	return 100.0
}

// oneRound visits the agents in reading order, as they stood when the round began; moves each one that is not
// content to a random empty cell. Returns the number of moves.
func oneRound(grid *algoviz.Grid, town [][]int, similar int, prng *algoviz.Prng) int {
	n := len(town)
	var agents [][2]int
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			if town[r][c] != empty {
				agents = append(agents, [2]int{r, c})
			}
		}
	}
	moves := 0
	for _, agent := range agents {
		r := agent[0]
		c := agent[1]
		if content(town, r, c, similar) {
			continue
		}
		var empties [][2]int
		for er := 0; er < n; er++ {
			for ec := 0; ec < n; ec++ {
				if town[er][ec] == empty {
					empties = append(empties, [2]int{er, ec})
				}
			}
		}
		to := empties[prng.NextInt(len(empties))]
		group := town[r][c]
		grid.Mark(r, c, "target")
		town[to[0]][to[1]] = group
		town[r][c] = empty
		grid.Mark(r, c, "idle")
		grid.Mark(to[0], to[1], state(group))
		moves++
	}
	return moves
}

// schelling runs rounds until nobody moves or rounds have passed. Returns the number of rounds that had moves.
func schelling(grid *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer, town [][]int, similar, rounds int,
	prng *algoviz.Prng) int {
	agents := 0
	for _, row := range town {
		for _, cell := range row {
			if cell != empty {
				agents++
			}
		}
	}
	chart.Add("similar neighbours", 0, similarity(town))
	for number := 1; number <= rounds; number++ {
		t.Set("round", number)
		moves := oneRound(grid, town, similar, prng)
		chart.Add("similar neighbours", float64(number), similarity(town))
		moving := 0.0
		if agents > 0 {
			moving = 100.0 * float64(moves) / float64(agents)
		}
		chart.Add("agents moving", float64(number), moving)
		if moves == 0 {
			t.Note("Every agent is content: nobody moves any more.")
			return number - 1
		}
	}
	return rounds
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Blue group")
	t.Legend("active", "Orange group")
	t.Legend("target", "Not content: moving")
	n := input.Get("size").Int()
	blue := input.Get("blue").Int()
	orange := input.Get("orange").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	var cells []int
	for k := 0; k < blue; k++ {
		cells = append(cells, 1)
	}
	for k := 0; k < orange; k++ {
		cells = append(cells, 2)
	}
	for k := 0; k < n*n-blue-orange; k++ {
		cells = append(cells, empty)
	}
	algoviz.Shuffle(prng, cells)
	town := make([][]int, n)
	for r := 0; r < n; r++ {
		town[r] = make([]int, n)
		for c := 0; c < n; c++ {
			town[r][c] = cells[r*n+c]
		}
	}
	row := "\"" + strings.Repeat(".", n) + "\""
	lines := make([]string, n)
	for r := range lines {
		lines[r] = row
	}
	grid := t.Grid("town", algoviz.MustParseJSON("{\"cells\": ["+strings.Join(lines, ", ")+"]}"))
	for r := 0; r < n; r++ {
		for c := 0; c < n; c++ {
			if town[r][c] != empty {
				grid.Mark(r, c, state(town[r][c]))
			}
		}
	}
	chart := t.Plot("segregation", []string{"similar neighbours", "agents moving"}, "round", "percent")
	similar := input.Get("similar").Int()
	t.Set("wants alike (%)", similar)
	schelling(grid, chart, t, town, similar, input.Get("rounds").Int(), prng)
}
