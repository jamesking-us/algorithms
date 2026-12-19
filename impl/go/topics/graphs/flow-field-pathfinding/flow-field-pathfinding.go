// Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//
// When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
// the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
// one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
// arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
// still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
// that stays inside the cells it passes through.
package flowfieldpathfinding

import (
	"strconv"
	"strings"

	"algoviz"
)

var steps = [][2]int{{-1, 0}, {0, 1}, {1, 0}, {0, -1}} // up, right, down, left: the tie order
var arrows = []string{"↑", "→", "↓", "←"}

const sharp = 3 // field samples along each side of a cell, so that cells show as blocks

type point = [2]float64

// distances runs a breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none).
func distances(cells []string, goal [2]int, cost *algoviz.Grid) [][]int {
	rows := len(cells)
	cols := len(cells[0])
	dist := make([][]int, rows)
	for r := range dist {
		dist[r] = make([]int, cols)
		for c := range dist[r] {
			dist[r][c] = -1
		}
	}
	dist[goal[0]][goal[1]] = 0
	cost.Set(goal[0], goal[1], 0)
	queue := [][2]int{goal}
	for len(queue) > 0 {
		at := queue[0]
		queue = queue[1:]
		for _, step := range steps {
			nr := at[0] + step[0]
			nc := at[1] + step[1]
			if 0 <= nr && nr < rows && 0 <= nc && nc < cols && cells[nr][nc] != '#' && dist[nr][nc] < 0 {
				dist[nr][nc] = dist[at[0]][at[1]] + 1
				cost.Set(nr, nc, dist[nr][nc])
				queue = append(queue, [2]int{nr, nc})
			}
		}
	}
	return dist
}

// flow points every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none).
func flow(dist [][]int, cost *algoviz.Grid) [][]int {
	rows := len(dist)
	cols := len(dist[0])
	arrow := make([][]int, rows)
	for r := 0; r < rows; r++ {
		arrow[r] = make([]int, cols)
		for c := 0; c < cols; c++ {
			arrow[r][c] = -1
			if dist[r][c] <= 0 {
				continue // a wall, an unreachable cell or the goal itself
			}
			for k := range steps { // the first neighbour one step nearer the goal
				nr := r + steps[k][0]
				nc := c + steps[k][1]
				if 0 <= nr && nr < rows && 0 <= nc && nc < cols && dist[nr][nc] == dist[r][c]-1 {
					arrow[r][c] = k
					break
				}
			}
			cost.SetText(r, c, arrows[arrow[r][c]])
		}
	}
	return arrow
}

func abs(x int) int {
	if x < 0 {
		return -x
	}
	return x
}

// aStar runs A* from start to goal with the Manhattan distance as the estimate. Returns how many
// cells it expanded. The open cell with the least f = g + h goes next; ties go to the smaller h,
// then to the earlier cell.
func aStar(cells []string, start, goal [2]int) int {
	rows := len(cells)
	cols := len(cells[0])
	g := make([][]int, rows)
	closed := make([][]bool, rows)
	for r := range g {
		g[r] = make([]int, cols)
		closed[r] = make([]bool, cols)
		for c := range g[r] {
			g[r][c] = -1
		}
	}
	g[start[0]][start[1]] = 0
	frontier := [][2]int{start}
	expanded := 0
	for len(frontier) > 0 {
		pick := 0
		for i := 1; i < len(frontier); i++ {
			if better(frontier[i], frontier[pick], g, goal) {
				pick = i
			}
		}
		at := frontier[pick]
		frontier = append(frontier[:pick], frontier[pick+1:]...)
		r := at[0]
		c := at[1]
		if closed[r][c] {
			continue
		}
		closed[r][c] = true
		expanded++
		if r == goal[0] && c == goal[1] {
			break
		}
		for _, step := range steps {
			nr := r + step[0]
			nc := c + step[1]
			if 0 <= nr && nr < rows && 0 <= nc && nc < cols && cells[nr][nc] != '#' && !closed[nr][nc] {
				if g[nr][nc] < 0 || g[r][c]+1 < g[nr][nc] {
					g[nr][nc] = g[r][c] + 1
					frontier = append(frontier, [2]int{nr, nc})
				}
			}
		}
	}
	return expanded
}

// better is whether open cell a goes before open cell b in A*.
func better(a, b [2]int, g [][]int, goal [2]int) bool {
	ha := abs(a[0]-goal[0]) + abs(a[1]-goal[1])
	hb := abs(b[0]-goal[0]) + abs(b[1]-goal[1])
	fa := g[a[0]][a[1]] + ha
	fb := g[b[0]][b[1]] + hb
	if fa != fb {
		return fa < fb
	}
	if ha != hb {
		return ha < hb
	}
	if a[0] != b[0] {
		return a[0] < b[0]
	}
	return a[1] < b[1]
}

// area2 is twice the signed area of triangle a, b, c: positive when c is to the left of a -> b.
func area2(a, b, c point) float64 {
	return (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0])
}

func same(a, b point) bool {
	return a[0] == b[0] && a[1] == b[1]
}

// portals is the edge shared by each pair of neighbouring cells on the route, as (left, right)
// seen walking forward. A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's
// ends are portals of one point.
func portals(route [][2]int, rows int) [][2]point {
	first := point{float64(route[0][1]), float64(rows - 1 - route[0][0])}
	edges := [][2]point{{first, first}}
	for k := 0; k+1 < len(route); k++ {
		r := route[k][0]
		c := route[k][1]
		nr := route[k+1][0]
		nc := route[k+1][1]
		x := float64(c)
		y := float64(rows - 1 - r)
		dx := float64(nc - c)
		dy := float64(r - nr) // the step, with y pointing up
		mx := x + dx*0.5
		my := y + dy*0.5 // the middle of the shared edge
		// The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
		edges = append(edges, [2]point{{mx - dy*0.5, my + dx*0.5}, {mx + dy*0.5, my - dx*0.5}})
	}
	end := route[len(route)-1]
	last := point{float64(end[1]), float64(rows - 1 - end[0])}
	edges = append(edges, [2]point{last, last})
	return edges
}

// funnel is the simple stupid funnel algorithm: keep a funnel from the apex to the left and right
// sides of the gates passed so far; narrow it gate by gate; when one side crosses the other, its
// end is a corner of the path.
func funnel(gates [][2]point, crowd *algoviz.Plane) []point {
	apex := gates[0][0]
	left := apex
	right := apex
	apexAt := 0
	leftAt := 0
	rightAt := 0
	corners := []point{apex}
	crowd.Path("taut path", corners, false, "path")
	i := 1
	for i < len(gates) {
		newLeft := gates[i][0]
		newRight := gates[i][1]
		if area2(apex, right, newRight) >= 0.0 { // the right side can swing in (or stay)
			if same(apex, right) || area2(apex, left, newRight) < 0.0 {
				right = newRight
				rightAt = i
			} else { // it would cross the left side: the left end is a corner
				corners = turn(corners, left, crowd)
				apex = left
				right = left
				apexAt = leftAt
				rightAt = leftAt
				i = apexAt + 1
				continue
			}
		}
		if area2(apex, left, newLeft) <= 0.0 { // the left side can swing in (or stay)
			if same(apex, left) || area2(apex, right, newLeft) > 0.0 {
				left = newLeft
				leftAt = i
			} else { // it would cross the right side: the right end is a corner
				corners = turn(corners, right, crowd)
				apex = right
				left = right
				apexAt = rightAt
				leftAt = rightAt
				i = apexAt + 1
				continue
			}
		}
		crowd.Path("funnel", []point{left, apex, right}, false, "frontier")
		i++
	}
	crowd.Path("funnel", nil, false, nil)
	corners = turn(corners, gates[len(gates)-1][0], crowd)
	return corners
}

// turn adds a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last.
func turn(corners []point, p point, crowd *algoviz.Plane) []point {
	if same(p, corners[len(corners)-1]) {
		return corners
	}
	if len(corners) >= 2 && area2(corners[len(corners)-2], corners[len(corners)-1], p) == 0.0 {
		corners[len(corners)-1] = p
		crowd.Path("taut path", corners, false, "path")
	} else {
		corners = append(corners, p)
		crowd.Extend("taut path", p[0], p[1])
	}
	return corners
}

// length of a path, with square roots by Newton's method.
func length(points []point) float64 {
	total := 0.0
	for k := 0; k+1 < len(points); k++ {
		a := points[k]
		b := points[k+1]
		total += squareRoot((b[0]-a[0])*(b[0]-a[0]) + (b[1]-a[1])*(b[1]-a[1]))
	}
	return total
}

// squareRoot is Newton's method from above: each step lands nearer the root, until it stops getting smaller.
func squareRoot(x float64) float64 {
	if x <= 0.0 {
		return 0.0
	}
	r := max(x, 1.0)
	for {
		next := 0.5 * (r + x/r)
		if next >= r {
			return r
		}
		r = next
	}
}

// decimal writes the number to one decimal place, the same way in every language.
func decimal(value float64) string {
	tenths := int(value*10.0 + 0.5)
	return strconv.Itoa(tenths/10) + "." + strconv.Itoa(tenths%10)
}

func pt(x, y float64) point {
	return point{x, y}
}

func realText(x float64) string {
	return strconv.FormatFloat(x, 'g', -1, 64)
}

func quoted(rows []string) string {
	var out []string
	for _, row := range rows {
		out = append(out, "\""+row+"\"")
	}
	return "[" + strings.Join(out, ",") + "]"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Goal")
	t.Legend("frontier", "Funnel")
	t.Legend("path", "Taut path")
	t.Legend("visited", "Cells walked")
	t.Legend("rejected", "Wall")
	cells := input.Get("map").Strs()
	rows := len(cells)
	cols := len(cells[0])
	goal := [2]int{0, 0}
	for r := rows - 1; r >= 0; r-- {
		for c := cols - 1; c >= 0; c-- {
			if cells[r][c] == 'G' {
				goal = [2]int{r, c}
			}
		}
	}
	var names []string
	var agents [][2]int
	for _, name := range []byte("ABCDEF") {
		for r := 0; r < rows; r++ {
			for c := 0; c < cols; c++ {
				if cells[r][c] == name {
					names = append(names, string(rune(name)))
					agents = append(agents, [2]int{r, c})
				}
			}
		}
	}
	cost := t.Grid("cost", algoviz.MustParseJSON("{\"cells\":"+quoted(cells)+"}"))
	crowd := t.Plane("crowd", algoviz.MustParseJSON("{\"x_min\":-0.5,\"x_max\":"+realText(float64(cols)-0.5)+
		",\"y_min\":-0.5,\"y_max\":"+realText(float64(rows)-0.5)+"}"))
	for r := 0; r < rows; r++ { // each run of wall cells along a row is one shaded rectangle
		c := 0
		for c < cols {
			if cells[r][c] != '#' {
				c++
				continue
			}
			end := c
			for end+1 < cols && cells[r][end+1] == '#' {
				end++
			}
			y := float64(rows - 1 - r)
			crowd.FilledPath("wall "+strconv.Itoa(r+1)+"."+strconv.Itoa(c+1), []point{pt(float64(c)-0.5, y-0.5), pt(float64(end)+0.5, y-0.5),
				pt(float64(end)+0.5, y+0.5), pt(float64(c)-0.5, y+0.5)}, "rejected")
			c = end + 1
		}
	}
	goalDot := crowd.AddPoint(float64(goal[1]), float64(rows-1-goal[0]), "goal", "diamond")
	crowd.Mark(goalDot, "target")
	var dots []int
	for k := range agents {
		dots = append(dots, crowd.AddPoint(float64(agents[k][1]), float64(rows-1-agents[k][0]), names[k], "dot"))
	}
	cost.Mark(goal[0], goal[1], "target")

	t.Note("One breadth-first search, outwards from the goal, gives every cell its distance to the goal")
	dist := distances(cells, goal, cost)
	searched := 0
	for _, row := range dist {
		for _, d := range row {
			if d >= 0 {
				searched++
			}
		}
	}
	crowd.SetField(sharp*cols, sharp*rows,
		func(x, y float64) float64 {
			return float64(dist[rows-1-min(rows-1, int(y+0.5))][min(cols-1, int(x+0.5))])
		}, false)
	t.Note("Each cell points to its nearest neighbour: the flow field")
	arrow := flow(dist, cost)

	t.Note("Every agent follows the arrow under it, all at once")
	where := make([][2]int, len(agents))
	copy(where, agents)
	route := [][2]int{where[0]}
	moving := true
	tick := 0
	for moving {
		moving = false
		tick++
		for k := range agents {
			r := where[k][0]
			c := where[k][1]
			if dist[r][c] > 0 {
				dr := steps[arrow[r][c]][0]
				dc := steps[arrow[r][c]][1]
				where[k] = [2]int{r + dr, c + dc}
				crowd.Move(dots[k], float64(c+dc), float64(rows-1-(r+dr)))
				moving = true
				if k == 0 {
					route = append(route, where[k])
				}
			}
		}
		t.Set("tick", tick)
	}

	chart := t.Plot("cells searched", []string{"A* for each agent"}, "agents", "cells",
		algoviz.Steps("A* for each agent"))
	chart.Reference("one flow field", float64(searched))
	total := 0
	chart.Add("A* for each agent", 0, 0)
	for k := range agents {
		total += aStar(cells, agents[k], goal)
		chart.Add("A* for each agent", float64(k+1), float64(total))
	}
	t.Set("flow field cells", searched)
	t.Set("A* cells", total)

	t.Note("Agent " + names[0] + " walked " + strconv.Itoa(len(route)-1) + " steps along cell centres; pull that path tight")
	var centres []point
	for _, cell := range route {
		centres = append(centres, pt(float64(cell[1]), float64(rows-1-cell[0])))
	}
	crowd.Path("cells walked", centres, false, "visited")
	corners := funnel(portals(route, rows), crowd)
	bends := len(corners) - 2
	word := " corners, "
	if bends == 1 {
		word = " corner, "
	}
	t.Note("Taut path: " + strconv.Itoa(bends) + word + decimal(length(corners)) +
		" long instead of " + strconv.Itoa(len(route)-1))
}
