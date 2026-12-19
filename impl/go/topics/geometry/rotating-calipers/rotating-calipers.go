// Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.
package rotatingcalipers

import (
	"strconv"

	"algoviz"
)

const reach = 64 // how many edge lengths a caliper line runs each way: far past the picture

// calipers finds the two corners of a convex polygon that are farthest apart.
type calipers struct {
	plane    *algoviz.Plane
	t        *algoviz.Tracer
	best     float64 // the largest squared distance measured so far
	pair     [2]int
	measured int
}

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// cross is twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
// For a fixed o and a it grows with b's distance from that line, so it compares distances
// without a square root.
func (c *calipers) cross(o, a, b int) float64 {
	ax := c.plane.X(a) - c.plane.X(o)
	ay := c.plane.Y(a) - c.plane.Y(o)
	bx := c.plane.X(b) - c.plane.X(o)
	by := c.plane.Y(b) - c.plane.Y(o)
	return ax*by - ay*bx
}

// distance2 is the squared distance between two points: enough to tell which of two is farther.
func (c *calipers) distance2(a, b int) float64 {
	dx := c.plane.X(b) - c.plane.X(a)
	dy := c.plane.Y(b) - c.plane.Y(a)
	return dx*dx + dy*dy
}

// measure measures one antipodal pair, and remembers it if it is the farthest so far.
func (c *calipers) measure(a, b int) {
	c.plane.Pair(a, b)
	squared := c.distance2(a, b)
	c.measured++
	c.t.Set("pairs measured", c.measured)
	if squared > c.best {
		c.best = squared
		c.pair = [2]int{a, b}
		c.plane.Path("farthest pair", [][2]float64{{c.plane.X(a), c.plane.Y(a)}, {c.plane.X(b), c.plane.Y(b)}}, false, "path")
		c.t.Set("best d²", squared)
	}
}

// caliper draws a line through point through, parallel to the edge from i to j.
func (c *calipers) caliper(label string, through, i, j int) {
	dx := c.plane.X(j) - c.plane.X(i)
	dy := c.plane.Y(j) - c.plane.Y(i)
	x := c.plane.X(through)
	y := c.plane.Y(through)
	c.plane.Path(label, [][2]float64{{x - reach*dx, y - reach*dy}, {x + reach*dx, y + reach*dy}}, false, "pivot")
}

// diameter needs the corners 0 .. n-1 in counter-clockwise order, with no three on one line.
func (c *calipers) diameter(n int) [2]int {
	if n == 2 {
		c.measure(0, 1)
	}
	if n <= 2 {
		return c.pair
	}
	j := 2 // the first corner past the edge from 0 to 1
	c.plane.Mark(j, "active")
	for i := 0; i < n; i++ {
		k := (i + 1) % n
		// One caliper lies along the edge i -> k. Turn the other round to the corner farthest
		// from that edge: the next corner is farther exactly when its triangle is larger.
		c.caliper("caliper", i, i, k)
		c.caliper("opposite caliper", j, i, k)
		for c.cross(i, k, (j+1)%n) > c.cross(i, k, j) {
			c.plane.Mark(j, "idle")
			j = (j + 1) % n
			c.plane.Mark(j, "active")
			c.caliper("opposite caliper", j, i, k)
		}
		// j is antipodal to both ends of the edge: the two calipers touch them.
		c.measure(i, j)
		c.measure(k, j)
	}
	c.plane.Mark(j, "idle")
	c.plane.Path("caliper", nil, false, nil)
	c.plane.Path("opposite caliper", nil, false, nil)
	return c.pair
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var outline [][2]float64
	for _, corner := range input.Get("polygon").Items() {
		plane.AddPoint(corner.At(0).Float(), corner.At(1).Float(), name(len(outline)), "dot")
		outline = append(outline, [2]float64{corner.At(0).Float(), corner.At(1).Float()})
	}
	plane.Path("polygon", outline, true, nil)
	c := &calipers{plane: plane, t: t, best: -1, pair: [2]int{-1, -1}}
	ends := c.diameter(len(outline))
	if ends[0] >= 0 {
		plane.MarkAll([]int{ends[0], ends[1]}, "path")
	}
}
