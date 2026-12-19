// Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//
// After n steps a walker is typically about the square root of n from where it started, not n:
// the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
// it has already visited, and so can walk itself into a dead end.
package randomwalk

import (
	"math"
	"strconv"

	"algoviz"
)

var dx = []int{0, 1, 0, -1} // up, right, down, left
var dy = []int{1, 0, -1, 0}
var trails = []string{"tree", "active", "done", "pivot"} // a colour for each walker's trail

// site is a lattice site.
type site struct{ x, y int }

// randomWalks moves several independent walkers, all starting at the origin and stepping together. Returns where they end.
func randomWalks(plane *algoviz.Plane, chart *algoviz.Plot, walkers, steps int, prng *algoviz.Prng) []site {
	x := make([]int, walkers)
	y := make([]int, walkers)
	var points []int
	for k := 0; k < walkers; k++ {
		points = append(points, plane.Add(0, 0))
		plane.Group(points[k], k)
		plane.Path("walker "+strconv.Itoa(k+1), [][2]float64{{0, 0}}, false, trails[k%len(trails)])
	}
	for n := 1; n <= steps; n++ {
		total := 0 // the sum of the squared distances from the origin
		for k := 0; k < walkers; k++ {
			d := prng.NextInt(4)
			x[k] += dx[d]
			y[k] += dy[d]
			plane.Move(points[k], float64(x[k]), float64(y[k]))
			plane.Extend("walker "+strconv.Itoa(k+1), float64(x[k]), float64(y[k]))
			total += x[k]*x[k] + y[k]*y[k]
		}
		chart.Add("distance", float64(n), math.Sqrt(float64(total)/float64(walkers)))
		chart.Add("√n", float64(n), math.Sqrt(float64(n)))
	}
	var ends []site
	for k := 0; k < walkers; k++ {
		ends = append(ends, site{x[k], y[k]})
	}
	return ends
}

// selfAvoidingWalk moves one walker that only steps onto sites it has not visited. Stops after steps or
// when it is trapped. Returns the sites it visited, in order.
func selfAvoidingWalk(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, steps int, prng *algoviz.Prng) []site {
	x := 0
	y := 0
	visited := map[site]bool{{0, 0}: true}
	sites := []site{{0, 0}}
	walker := plane.Add(0, 0)
	plane.Group(walker, 0)
	plane.Path("walker 1", [][2]float64{{0, 0}}, false, trails[0])
	for n := 1; n <= steps; n++ {
		var free []int
		for d := 0; d < 4; d++ {
			if !visited[site{x + dx[d], y + dy[d]}] {
				free = append(free, d)
			}
		}
		if len(free) == 0 {
			plane.Mark(walker, "rejected")
			t.Note("Trapped after " + strconv.Itoa(n-1) + " steps: every neighbouring site has been visited already.")
			break
		}
		d := free[prng.NextInt(len(free))]
		x += dx[d]
		y += dy[d]
		visited[site{x, y}] = true
		sites = append(sites, site{x, y})
		plane.Move(walker, float64(x), float64(y))
		plane.Extend("walker 1", float64(x), float64(y))
		t.Set("choices", len(free))
		chart.Add("distance", float64(n), math.Sqrt(float64(x*x+y*y)))
		chart.Add("√n", float64(n), math.Sqrt(float64(n)))
	}
	return sites
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("lattice", input.Get("plane"))
	chart := t.Plot("distance", []string{"distance", "√n"}, "steps", "distance from the start")
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	if input.Get("self_avoiding").Bool() {
		selfAvoidingWalk(plane, chart, t, input.Get("steps").Int(), prng)
	} else {
		randomWalks(plane, chart, input.Get("walkers").Int(), input.Get("steps").Int(), prng)
	}
}
