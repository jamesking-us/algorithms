// Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.
package hillclimbing

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// hill is one hill of the landscape: its centre, its height and how wide it spreads.
type hill struct {
	cx, cy, tall, wide float64
}

// directions says where the neighbours of a position lie, in steps: north, east, south and west, then the
// four diagonals.
var directions = [8][2]float64{{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {1, -1}, {-1, -1}, {-1, 1}}

// height is the landscape: a sum of smooth hills. This is what the climber tries to raise.
func height(hills []hill, x, y float64) float64 {
	total := 0.0
	for _, h := range hills {
		dx := x - h.cx
		dy := y - h.cy
		total += h.tall * fmath.Exp(-(dx*dx+dy*dy)/(2.0*h.wide*h.wide))
	}
	return total
}

// climb moves the climber uphill until it stands on a local maximum. Returns the height it reaches.
func climb(plane *algoviz.Plane, t *algoviz.Tracer, hills []hill, climber int, trail string,
	step float64, count int) float64 {
	here := height(hills, plane.X(climber), plane.Y(climber))
	for {
		t.Set("height", here)
		// Look one step away in each direction and remember the highest neighbour that beats this position.
		best := -1
		bestHeight := here
		var neighbours []int
		for d := 0; d < count; d++ {
			x := plane.X(climber) + directions[d][0]*step
			y := plane.Y(climber) + directions[d][1]*step
			if x < plane.XMin() || x > plane.XMax() || y < plane.YMin() || y > plane.YMax() {
				continue // there is no ground beyond the edge
			}
			neighbour := plane.Add(x, y)
			plane.Probe(neighbour)
			neighbours = append(neighbours, neighbour)
			there := height(hills, x, y)
			if there > bestHeight {
				best = neighbour
				bestHeight = there
			}
		}

		if best == -1 {
			t.Note("No neighbour is higher: this is a local maximum")
			plane.RemoveAll(neighbours)
			return here
		}
		plane.Mark(best, "active")
		plane.Move(climber, plane.X(best), plane.Y(best))
		plane.Extend(trail, plane.X(best), plane.Y(best))
		plane.RemoveAll(neighbours)
		here = bestHeight
	}
}

// hillClimbing climbs from the start, then from restarts random places. Returns the highest position reached.
func hillClimbing(plane *algoviz.Plane, t *algoviz.Tracer, hills []hill, start [2]float64,
	step float64, count, restarts int, prng *algoviz.Prng) (float64, float64) {
	x := start[0]
	y := start[1]
	best := -1
	bestHeight := 0.0
	for attempt := 0; attempt <= restarts; attempt++ {
		if attempt > 0 {
			// A restart: begin again somewhere chosen at random.
			t.Set("climb", attempt+1)
			x = plane.XMin() + prng.NextDouble()*(plane.XMax()-plane.XMin())
			y = plane.YMin() + prng.NextDouble()*(plane.YMax()-plane.YMin())
		}
		climber := plane.AddPoint(x, y, "climber", "dot")
		plane.Probe(climber)
		trail := "trail"
		if attempt > 0 {
			trail = "trail " + strconv.Itoa(attempt+1)
		}
		plane.Path(trail, [][2]float64{{x, y}}, false, nil)
		reached := climb(plane, t, hills, climber, trail, step, count)

		// Keep whichever climber stands higher: the best so far, or this one.
		if best == -1 || reached > bestHeight {
			if best != -1 {
				plane.Remove(best)
			}
			best = climber
			bestHeight = reached
			plane.Mark(best, "done")
		} else {
			plane.Remove(climber)
		}
		t.Set("best height", bestHeight)
	}

	plane.Mark(best, "path")
	return plane.X(best), plane.Y(best)
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var hills []hill
	for _, h := range input.Get("hills").Items() {
		hills = append(hills, hill{h.At(0).Float(), h.At(1).Float(), h.At(2).Float(), h.At(3).Float()})
	}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return height(hills, x, y) }, true)
	start := [2]float64{input.Get("start").At(0).Float(), input.Get("start").At(1).Float()}
	hillClimbing(plane, t, hills, start, input.Get("step").Float(), input.Get("directions").Int(),
		input.Get("restarts").Int(), algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
