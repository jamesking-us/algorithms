// The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.
//
// Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
// turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
// fast as V. With dt = 1, each step computes, from the old grid,
//
//	u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
//	v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)
//
// where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
// minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
// or nothing at all.
package grayscott

import (
	"strconv"

	"algoviz"
)

var (
	side   = 0.2
	corner = 0.05
	dead   = 0.01 // below this everywhere, v has died out
)

// laplacian is how much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted.
func laplacian(a [][]float64, r, c int) float64 {
	n := len(a)
	up := (r + n - 1) % n
	down := (r + 1) % n
	left := (c + n - 1) % n
	right := (c + 1) % n
	sides := a[up][c] + a[r][right] + a[down][c] + a[r][left]
	corners := a[up][left] + a[up][right] + a[down][right] + a[down][left]
	return side*sides + corner*corners - a[r][c]
}

// step makes one time step for every cell at once. Returns the new u and v.
func step(u, v [][]float64, feed, kill, du, dv float64) ([][]float64, [][]float64) {
	n := len(u)
	newU := make([][]float64, n)
	newV := make([][]float64, n)
	for r := 0; r < n; r++ {
		newU[r] = make([]float64, n)
		newV[r] = make([]float64, n)
		for c := 0; c < n; c++ {
			a := u[r][c]
			b := v[r][c]
			reaction := a * b * b
			newU[r][c] = a + (du*laplacian(u, r, c) - reaction + feed*(1.0-a))
			newV[r][c] = b + (dv*laplacian(v, r, c) + reaction - (feed+kill)*b)
		}
	}
	return newU, newV
}

// total is the sum over all cells, in reading order.
func total(a [][]float64) float64 {
	s := 0.0
	for _, row := range a {
		for _, x := range row {
			s += x
		}
	}
	return s
}

// largest is the largest value in any cell.
func largest(a [][]float64) float64 {
	m := a[0][0]
	for _, row := range a {
		for _, x := range row {
			if x > m {
				m = x
			}
		}
	}
	return m
}

// show colours the plane with v (row 0 of the grid along the top) and charts its average.
func show(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, v [][]float64, steps int) {
	n := len(v)
	t.Set("step", steps)
	plane.SetField(n, n, func(x, y float64) float64 { return v[n-1-int(y)][int(x)] }, false)
	chart.Add("average v", float64(steps), total(v)/float64(n*n))
}

// simulate runs steps steps, showing the grid every showEvery of them, and stops early if v dies out. Returns v.
func simulate(plane *algoviz.Plane, chart *algoviz.Plot, t *algoviz.Tracer, u, v [][]float64,
	feed, kill, du, dv float64, steps, showEvery int) [][]float64 {
	show(plane, chart, t, v, 0)
	for s := 1; s <= steps; s++ {
		u, v = step(u, v, feed, kill, du, dv)
		if s%showEvery == 0 || s == steps {
			show(plane, chart, t, v, s)
			if largest(v) < dead {
				t.Note("v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.")
				break
			}
		}
	}
	return v
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	n := input.Get("size").Int()
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	u := make([][]float64, n)
	v := make([][]float64, n)
	for r := 0; r < n; r++ {
		u[r] = make([]float64, n)
		v[r] = make([]float64, n)
		for c := range u[r] {
			u[r][c] = 1.0
		}
	}
	drops := input.Get("drops").Int()
	for d := 0; d < drops; d++ {
		top := prng.NextInt(n)
		left := prng.NextInt(n)
		for r := top; r < top+3; r++ {
			for c := left; c < left+3; c++ {
				u[r%n][c%n] = 0.5
				v[r%n][c%n] = 0.5
			}
		}
	}
	plane := t.Plane("v", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(n-1)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(n-1)+"}"))
	chart := t.Plot("reaction", []string{"average v"}, "step", "v")
	feed := input.Get("feed").Float()
	kill := input.Get("kill").Float()
	t.Set("F", feed)
	t.Set("k", kill)
	simulate(plane, chart, t, u, v, feed, kill, input.Get("du").Float(), input.Get("dv").Float(),
		input.Get("steps").Int(), input.Get("show_every").Int())
}
