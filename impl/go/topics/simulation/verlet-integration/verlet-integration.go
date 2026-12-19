// Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//
// Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the current
// one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they are wanted,
// they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps the energy of a
// spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy every step. Because it
// works on positions, constraints are easy: move the particles back to where they should be, and the velocities
// follow.
package verletintegration

import (
	"slices"

	"algoviz"
)

func zip(xs, ys []float64) [][2]float64 {
	var points [][2]float64
	for i := range xs {
		points = append(points, [2]float64{xs[i], ys[i]})
	}
	return points
}

// oscillator steps a particle on a spring to the origin (acceleration -x) by forward Euler and by Verlet side by side.
// The energy is half the speed squared plus half the distance squared.
func oscillator(plane *algoviz.Plane, chart *algoviz.Plot, x0, y0, vx0, vy0, dt float64, steps int) {
	ex := x0 // Euler keeps position and velocity
	ey := y0
	evx := vx0
	evy := vy0
	euler := plane.AddPoint(ex, ey, "Euler", "dot")
	plane.Mark(euler, "active")
	plane.Path("Euler path", [][2]float64{{ex, ey}}, false, "active")
	chart.Add("Euler", 0, 0.5*(evx*evx+evy*evy)+0.5*(ex*ex+ey*ey))
	x := x0 // Verlet keeps this position and the one before, found by a Taylor step back in time
	y := y0
	px := x - vx0*dt + 0.5*-x*dt*dt
	py := y - vy0*dt + 0.5*-y*dt*dt
	verlet := plane.AddPoint(x, y, "Verlet", "dot")
	plane.Mark(verlet, "tree")
	plane.Path("Verlet path", [][2]float64{{x, y}}, false, "tree")
	for step := 1; step <= steps; step++ {
		ax := -ex // forward Euler: move with the old velocity, then update it with the old force
		ay := -ey
		ex = ex + evx*dt
		ey = ey + evy*dt
		evx = evx + ax*dt
		evy = evy + ay*dt
		plane.Move(euler, ex, ey)
		plane.Extend("Euler path", ex, ey)
		chart.Add("Euler", float64(step), 0.5*(evx*evx+evy*evy)+0.5*(ex*ex+ey*ey))
		ax = -x // Verlet
		ay = -y
		nx := 2.0*x - px + ax*dt*dt
		ny := 2.0*y - py + ay*dt*dt
		vx := (nx - px) / (2.0 * dt) // the velocity at the current position, from its neighbours in time
		vy := (ny - py) / (2.0 * dt)
		chart.Add("Verlet", float64(step-1), 0.5*(vx*vx+vy*vy)+0.5*(x*x+y*y))
		px = x
		py = y
		x = nx
		y = ny
		plane.Move(verlet, x, y)
		plane.Extend("Verlet path", x, y)
	}
}

// chainForces returns the acceleration of every particle, ax and ay: springs of rest length 0 to each neighbour, and gravity.
func chainForces(xs, ys []float64, stiffness, gravity float64) ([]float64, []float64) {
	n := len(xs)
	ax := make([]float64, n)
	ay := make([]float64, n)
	for i := range ay {
		ay[i] = -gravity
	}
	for i := 0; i < n-1; i++ {
		fx := stiffness * (xs[i+1] - xs[i])
		fy := stiffness * (ys[i+1] - ys[i])
		ax[i] += fx
		ay[i] += fy
		ax[i+1] -= fx
		ay[i+1] -= fy
	}
	return ax, ay
}

// chainPotential is the energy stored in the springs plus height energy of every particle.
func chainPotential(xs, ys []float64, stiffness, gravity float64) float64 {
	total := 0.0
	for i := 0; i < len(xs)-1; i++ {
		dx := xs[i+1] - xs[i]
		dy := ys[i+1] - ys[i]
		total += 0.5 * stiffness * (dx*dx + dy*dy)
	}
	for _, y := range ys {
		total += gravity * y
	}
	return total
}

// chain releases a chain of springs pinned at both ends, straight and level. Energy is measured with central
// differences, so it is the energy at the step before the newest positions.
func chain(plane *algoviz.Plane, chart *algoviz.Plot, n int, spacing, stiffness, gravity, dt float64, steps, showEvery int) {
	xs := make([]float64, n)
	ys := make([]float64, n)
	var points []int
	for i := 0; i < n; i++ {
		xs[i] = float64(i) * spacing
		points = append(points, plane.Add(xs[i], ys[i]))
	}
	plane.MarkAll([]int{points[0], points[n-1]}, "pivot")
	plane.MarkAll(points[1:n-1], "done")
	plane.Path("chain", zip(xs, ys), false, nil)
	ax, ay := chainForces(xs, ys, stiffness, gravity)
	pxs := slices.Clone(xs) // released at rest: the previous positions are a Taylor step back in time
	pys := slices.Clone(ys)
	for i := 1; i < n-1; i++ {
		pxs[i] = xs[i] - 0.5*ax[i]*dt*dt
		pys[i] = ys[i] - 0.5*ay[i]*dt*dt
	}
	for step := 1; step <= steps; step++ {
		ax, ay = chainForces(xs, ys, stiffness, gravity)
		nxs := slices.Clone(xs)
		nys := slices.Clone(ys)
		kinetic := 0.0
		for i := 1; i < n-1; i++ { // the ends are pinned
			nxs[i] = 2.0*xs[i] - pxs[i] + ax[i]*dt*dt
			nys[i] = 2.0*ys[i] - pys[i] + ay[i]*dt*dt
			vx := (nxs[i] - pxs[i]) / (2.0 * dt)
			vy := (nys[i] - pys[i]) / (2.0 * dt)
			kinetic += 0.5 * (vx*vx + vy*vy)
		}
		if (step-1)%showEvery == 0 {
			potential := chainPotential(xs, ys, stiffness, gravity)
			chart.Add("kinetic", float64(step-1), kinetic)
			chart.Add("potential", float64(step-1), potential)
			chart.Add("total", float64(step-1), kinetic+potential)
		}
		pxs = xs
		pys = ys
		xs = nxs
		ys = nys
		if step%showEvery == 0 || step == steps {
			for i := 1; i < n-1; i++ {
				plane.Move(points[i], xs[i], ys[i])
			}
			plane.Path("chain", zip(xs, ys), false, nil)
		}
	}
}

// rope releases a rope of n particles pinned at its left end, level. Each link should keep its length; after every
// Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
// square-root-free approximation of the correction).
func rope(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, n int, length, gravity, dt float64,
	steps, iterations, showEvery int) {
	xs := make([]float64, n)
	ys := make([]float64, n)
	var points []int
	for i := 0; i < n; i++ {
		xs[i] = float64(i) * length
		points = append(points, plane.Add(xs[i], ys[i]))
	}
	pxs := slices.Clone(xs) // released at rest
	pys := slices.Clone(ys)
	plane.Mark(points[0], "pivot")
	plane.MarkAll(points[1:n], "done")
	plane.Path("rope", zip(xs, ys), false, nil)
	worst := 0.0
	for step := 1; step <= steps; step++ {
		for i := 1; i < n; i++ {
			nx := 2.0*xs[i] - pxs[i]
			ny := 2.0*ys[i] - pys[i] - gravity*dt*dt
			pxs[i] = xs[i]
			pys[i] = ys[i]
			xs[i] = nx
			ys[i] = ny
		}
		for k := 0; k < iterations; k++ {
			for i := 0; i < n-1; i++ {
				dx := xs[i+1] - xs[i]
				dy := ys[i+1] - ys[i]
				// (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
				f := length*length/(dx*dx+dy*dy+length*length) - 0.5
				if i == 0 { // the pinned end does not move; the other end takes the whole correction
					xs[i+1] += 2.0 * f * dx
					ys[i+1] += 2.0 * f * dy
				} else {
					xs[i] -= f * dx
					ys[i] -= f * dy
					xs[i+1] += f * dx
					ys[i+1] += f * dy
				}
			}
		}
		stretch := 0.0 // the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
		for i := 0; i < n-1; i++ {
			dx := xs[i+1] - xs[i]
			dy := ys[i+1] - ys[i]
			s := (dx*dx + dy*dy - length*length) / (length * length)
			stretch = max(stretch, max(s, -s))
		}
		worst = max(worst, stretch)
		if step%showEvery == 0 || step == steps {
			kinetic := 0.0
			potential := 0.0
			for i := 1; i < n; i++ {
				vx := (xs[i] - pxs[i]) / dt // Verlet's velocity: the last move over the time step
				vy := (ys[i] - pys[i]) / dt
				kinetic += 0.5 * (vx*vx + vy*vy)
				potential += gravity * ys[i]
			}
			for i := 1; i < n; i++ {
				plane.Move(points[i], xs[i], ys[i])
			}
			plane.Path("rope", zip(xs, ys), false, nil)
			chart.Add("kinetic", float64(step), kinetic)
			chart.Add("potential", float64(step), potential)
			chart.Add("total", float64(step), kinetic+potential)
			t.Set("worst stretch", worst)
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	system := input.Get("system").Str()
	dt := input.Get("dt").Float()
	t.Set("dt", dt)
	if system == "oscillator" {
		t.Legend("active", "Forward Euler")
		t.Legend("tree", "Verlet")
		plane.AddPoint(0.0, 0.0, "anchor", "diamond")
		orbit := t.Plot("energy", []string{"Verlet", "Euler"}, "step", "energy")
		oscillator(plane, orbit, input.Get("x").Float(), input.Get("y").Float(), input.Get("vx").Float(),
			input.Get("vy").Float(), dt, input.Get("steps").Int())
		return
	}
	t.Legend("pivot", "Pinned")
	t.Legend("done", "Particle")
	chart := t.Plot("energy", []string{"kinetic", "potential", "total"}, "step", "energy")
	particles := input.Get("particles").Int()
	steps := input.Get("steps").Int()
	showEvery := input.Get("show_every").Int()
	if system == "chain" {
		chain(plane, chart, particles, input.Get("spacing").Float(), input.Get("stiffness").Float(),
			input.Get("gravity").Float(), dt, steps, showEvery)
	} else {
		rope(plane, chart, t, particles, input.Get("length").Float(), input.Get("gravity").Float(), dt,
			steps, input.Get("iterations").Int(), showEvery)
	}
}
