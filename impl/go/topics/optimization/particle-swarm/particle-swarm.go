// Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.
package particleswarm

import (
	"algoviz"
	"algoviz/fmath"
)

// hill is one hill of the landscape: its centre, its height and how wide it spreads.
type hill struct {
	cx, cy, tall, wide float64
}

// height is the landscape: a sum of smooth hills. This is what the swarm tries to raise.
func height(hills []hill, x, y float64) float64 {
	total := 0.0
	for _, h := range hills {
		dx := x - h.cx
		dy := y - h.cy
		total += h.tall * fmath.Exp(-(dx*dx+dy*dy)/(2.0*h.wide*h.wide))
	}
	return total
}

// particleSwarm returns the best position any particle visited.
func particleSwarm(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, hills []hill,
	size, iterations int, inertia, cognitive, social float64, prng *algoviz.Prng) (float64, float64) {
	particles := make([]int, size)
	vx := make([]float64, size)
	vy := make([]float64, size)
	// Each particle remembers the best place it has been. The leader is the particle whose
	// memory is the highest of all, so its memory is the swarm's best.
	bestX := make([]float64, size)
	bestY := make([]float64, size)
	bestHeight := make([]float64, size)
	leader := 0
	total := 0.0
	for i := 0; i < size; i++ {
		x := plane.XMin() + prng.NextDouble()*(plane.XMax()-plane.XMin())
		y := plane.YMin() + prng.NextDouble()*(plane.YMax()-plane.YMin())
		particles[i] = plane.Add(x, y)
		plane.Probe(particles[i])
		bestX[i] = x
		bestY[i] = y
		bestHeight[i] = height(hills, x, y)
		total += bestHeight[i]
		if bestHeight[i] > bestHeight[leader] {
			leader = i
		}
	}
	plane.Mark(particles[leader], "active")
	best := plane.AddPoint(bestX[leader], bestY[leader], "best", "diamond")
	chart.Add("best", 0, bestHeight[leader])
	chart.Add("mean", 0, total/float64(size))

	for iteration := 1; iteration <= iterations; iteration++ {
		t.Set("iteration", iteration)
		total = 0.0
		for i := 0; i < size; i++ {
			x := plane.X(particles[i])
			y := plane.Y(particles[i])
			// New velocity: some of the old one, plus a random pull towards the particle's
			// own best place, plus a random pull towards the swarm's best place.
			own := prng.NextDouble()
			swarm := prng.NextDouble()
			vx[i] = inertia*vx[i] + cognitive*own*(bestX[i]-x) + social*swarm*(bestX[leader]-x)
			own = prng.NextDouble()
			swarm = prng.NextDouble()
			vy[i] = inertia*vy[i] + cognitive*own*(bestY[i]-y) + social*swarm*(bestY[leader]-y)
			// Move, staying on the map.
			x = min(max(x+vx[i], plane.XMin()), plane.XMax())
			y = min(max(y+vy[i], plane.YMin()), plane.YMax())
			plane.Move(particles[i], x, y)
			plane.Probe(particles[i])
			here := height(hills, x, y)
			total += here

			if here > bestHeight[i] {
				bestX[i] = x
				bestY[i] = y
				bestHeight[i] = here
				if here > bestHeight[leader] {
					// Another particle has beaten the swarm's best: it becomes the leader.
					plane.Mark(particles[leader], "idle")
					leader = i
					plane.Mark(particles[leader], "active")
				}
				if i == leader {
					plane.Move(best, x, y)
				}
			}
		}
		chart.Add("best", float64(iteration), bestHeight[leader])
		chart.Add("mean", float64(iteration), total/float64(size))
	}

	plane.Mark(best, "path")
	return bestX[leader], bestY[leader]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var hills []hill
	for _, h := range input.Get("hills").Items() {
		hills = append(hills, hill{h.At(0).Float(), h.At(1).Float(), h.At(2).Float(), h.At(3).Float()})
	}
	plane := t.Plane("landscape", input.Get("plane"))
	plane.SetField(33, 33, func(x, y float64) float64 { return height(hills, x, y) }, true)
	chart := t.Plot("height", []string{"best", "mean"}, "iteration", "height")
	particleSwarm(plane, chart, t, hills, input.Get("particles").Int(), input.Get("iterations").Int(),
		input.Get("inertia").Float(), input.Get("cognitive").Float(), input.Get("social").Float(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())))
}
