// Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
// treats a far-away square as one body.
package barneshut

import (
	"strconv"

	"algoviz"
)

// square is a square of the plane, x <= px < x + size and y <= py < y + size, with the total mass of the
// bodies in it and their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at
// most one body; a square that has split holds none itself, and its four children cover it.
type square struct {
	number   int
	x, y     int
	size     int
	body     int
	mass     int
	massX    int
	massY    int
	children []*square
}

func (s *square) corners() [][2]float64 {
	x, y, size := float64(s.x), float64(s.y), float64(s.size)
	return [][2]float64{{x, y}, {x + size, y}, {x + size, y + size}, {x, y + size}}
}

func (s *square) holds(px, py int) bool {
	return s.x <= px && px < s.x+s.size && s.y <= py && py < s.y+s.size
}

type barnesHut struct {
	t            *algoviz.Tracer
	plane        *algoviz.Plane
	xs, ys       []int
	masses       []int
	squares      []*square
	root         *square
	target       int
	theta        float64
	arrow        float64
	ax, ay       float64
	interactions int
}

func newBarnesHut(t *algoviz.Tracer, plane *algoviz.Plane, xs, ys, masses []int, size int) *barnesHut {
	b := &barnesHut{t: t, plane: plane, xs: xs, ys: ys, masses: masses}
	b.root = b.newSquare(0, 0, size)
	return b
}

// name gives body names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

func (b *barnesHut) newSquare(x, y, size int) *square {
	s := &square{number: len(b.squares), x: x, y: y, size: size, body: -1}
	b.squares = append(b.squares, s)
	b.draw("square", s, "rejected")
	return s
}

// draw outlines a square. The walk outlines the squares it opens or groups afresh, on top of the tree.
func (b *barnesHut) draw(kind string, s *square, state string) {
	b.plane.Path(kind+" "+strconv.Itoa(s.number), s.corners(), true, state)
}

// quadrant tells which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
func (b *barnesHut) quadrant(s *square, body int) int {
	half := s.size / 2
	east := 0
	if b.xs[body] >= s.x+half {
		east = 1
	}
	north := 0
	if b.ys[body] >= s.y+half {
		north = 2
	}
	return east + north
}

func (b *barnesHut) addMass(s *square, body int) {
	s.mass += b.masses[body]
	s.massX += b.masses[body] * b.xs[body]
	s.massY += b.masses[body] * b.ys[body]
}

// -- building ------------------------------------------------------------------

// insert walks down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf
// that already holds a body splits, and both carry on down until they are apart.
func (b *barnesHut) insert(body int) {
	s := b.root
	for {
		b.addMass(s, body)
		if len(s.children) > 0 {
			s = s.children[b.quadrant(s, body)]
		} else if s.body == -1 {
			s.body = body
			return
		} else {
			b.split(s)
			s = s.children[b.quadrant(s, body)]
		}
	}
}

func (b *barnesHut) split(s *square) {
	half := s.size / 2
	for k := 0; k < 4; k++ {
		s.children = append(s.children, b.newSquare(s.x+half*(k%2), s.y+half*(k/2), half))
	}
	old := s.body
	s.body = -1
	child := s.children[b.quadrant(s, old)]
	child.body = old
	b.addMass(child, old)
	b.t.Set("squares", len(b.squares))
}

// -- the force on one body -----------------------------------------------------

// force is the pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
// far-away square standing in for all its bodies at their centre of mass.
func (b *barnesHut) force(target int, theta, arrow float64) (float64, float64) {
	b.target = target
	b.theta = theta
	b.arrow = arrow
	b.ax = 0.0
	b.ay = 0.0
	b.interactions = 0
	b.visit(b.root)
	return b.ax, b.ay
}

func (b *barnesHut) visit(s *square) {
	if s.mass == 0 || s.body == b.target {
		return // an empty square pulls nothing, and the target does not pull itself
	}
	tx := b.xs[b.target]
	ty := b.ys[b.target]
	if s.body >= 0 {
		body := s.body
		b.pull(b.masses[body], float64(b.xs[body]-tx), float64(b.ys[body]-ty))
		b.plane.Mark(body, "visited")
		b.tracePull()
		return
	}
	cx := float64(s.massX) / float64(s.mass)
	cy := float64(s.massY) / float64(s.mass)
	dx := cx - float64(tx)
	dy := cy - float64(ty)
	d2 := dx*dx + dy*dy
	side := float64(s.size)
	// Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
	// target is always opened: its centre of mass includes the target itself.
	if !s.holds(tx, ty) && side*side < b.theta*b.theta*d2 {
		b.pull(s.mass, dx, dy)
		b.draw("group", s, "done")
		var inside []int
		collect(s, &inside)
		b.plane.MarkAll(inside, "tree")
		centre := b.plane.AddPoint(cx, cy, nil, "diamond")
		b.plane.Mark(centre, "done")
		b.tracePull()
		return
	}
	b.draw("opened", s, "frontier")
	for _, child := range s.children {
		b.visit(child)
	}
}

func (b *barnesHut) pull(mass int, dx, dy float64) {
	d2 := dx*dx + dy*dy
	b.ax += float64(mass) * dx / d2
	b.ay += float64(mass) * dy / d2
	b.interactions++
}

func (b *barnesHut) tracePull() {
	tx := float64(b.xs[b.target])
	ty := float64(b.ys[b.target])
	b.plane.Path("force", [][2]float64{{tx, ty}, {tx + b.arrow*b.ax, ty + b.arrow*b.ay}}, false, "path")
	b.t.Set("interactions", b.interactions)
}

// collect gathers the bodies in a square, untraced, in tree order.
func collect(s *square, out *[]int) {
	if s.body >= 0 {
		*out = append(*out, s.body)
	}
	for _, child := range s.children {
		collect(child, out)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	size := input.Get("size").Int()
	plane := t.Plane("plane", algoviz.MustParseJSON("{\"x_min\": 0, \"x_max\": "+strconv.Itoa(size)+
		", \"y_min\": 0, \"y_max\": "+strconv.Itoa(size)+"}"))
	t.Legend("active", "Target")
	t.Legend("visited", "Pulls directly")
	t.Legend("tree", "Pulls as a group")
	t.Legend("frontier", "Opened")
	t.Legend("done", "Centre of mass")
	var xs, ys, masses []int
	for _, body := range input.Get("bodies").Items() {
		xs = append(xs, body.At(0).Int())
		ys = append(ys, body.At(1).Int())
		masses = append(masses, body.At(2).Int())
	}
	n := len(xs)
	target := input.Get("target").Int()
	theta := input.Get("theta").Float()
	t.Set("theta", theta)
	tree := newBarnesHut(t, plane, xs, ys, masses, size)
	for b := 0; b < n; b++ {
		// past 26 bodies the labels would crowd the picture
		var label any
		if n <= 26 {
			label = name(b) + " (" + strconv.Itoa(masses[b]) + ")"
		}
		plane.AddPoint(float64(xs[b]), float64(ys[b]), label, "dot")
		tree.insert(b)
	}
	plane.Mark(target, "active")
	t.Set("direct sum", n-1)
	arrow := input.Get("arrow").Float()
	ex := 0.0
	ey := 0.0
	for b := 0; b < n; b++ { // the exact sum over every other body, for comparison
		if b == target {
			continue
		}
		dx := float64(xs[b] - xs[target])
		dy := float64(ys[b] - ys[target])
		d2 := dx*dx + dy*dy
		ex += float64(masses[b]) * dx / d2
		ey += float64(masses[b]) * dy / d2
	}
	tx := float64(xs[target])
	ty := float64(ys[target])
	plane.Path("exact", [][2]float64{{tx, ty}, {tx + arrow*ex, ty + arrow*ey}}, false, "pivot")
	t.Set("exact x", ex)
	t.Set("exact y", ey)
	t.Set("interactions", 0)
	fx, fy := tree.force(target, theta, arrow)
	t.Set("force x", fx)
	t.Set("force y", fy)
}
