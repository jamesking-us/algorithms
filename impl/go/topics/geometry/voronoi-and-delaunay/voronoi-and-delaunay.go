// Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//
// The tests that decide anything are exact: coordinates are whole numbers and the in-circle
// test is an integer determinant. Circumcentres are fractions, and are turned into floating
// point only to be drawn.
package voronoianddelaunay

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

// superTriangle is a triangle far larger than the picture that holds every point (0..60): its corners lie
// far outside the plane, so the edges that reach them leave the picture.
var superTriangle = [][2]int{{-9973, -10007}, {10039, -9967}, {31, 10009}}

const (
	steps = 48 // corners of the polygon drawn for a circle
	turn  = 6.283185307179586 / steps
)

// delaunay holds triangles as arrays {a, b, c} of vertex numbers in counter-clockwise order. Vertices 0 .. n-1
// are the points; n, n+1 and n+2 are the corners of the super-triangle.
type delaunay struct {
	t         *algoviz.Tracer
	plane     *algoviz.Plane
	n         int
	xs, ys    []int
	triangles [][3]int
	drawn     map[[2]int]bool // the edges on screen
	fan       [][2]int        // the edges made by the last insertion
	tests     int
}

func newDelaunay(t *algoviz.Tracer, plane *algoviz.Plane, xs, ys []int) *delaunay {
	d := &delaunay{t: t, plane: plane, n: len(xs), drawn: map[[2]int]bool{}}
	d.xs = append(d.xs, xs...)
	d.ys = append(d.ys, ys...)
	for _, corner := range superTriangle {
		d.xs = append(d.xs, corner[0])
		d.ys = append(d.ys, corner[1])
	}
	return d
}

// name gives point names: A, B, ..., Z, then A1, B1, ...
func name(i int) string {
	letter := string(rune('A' + i%26))
	if i < 26 {
		return letter
	}
	return letter + strconv.Itoa(i/26)
}

// inCircle is positive when d is inside the circle through a, b, c (counter-clockwise), negative outside. The
// 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
func inCircle(ax, ay, bx, by, cx, cy, dx, dy int) int {
	adx := ax - dx
	ady := ay - dy
	bdx := bx - dx
	bdy := by - dy
	cdx := cx - dx
	cdy := cy - dy
	ad := adx*adx + ady*ady
	bd := bdx*bdx + bdy*bdy
	cd := cdx*cdx + cdy*cdy
	return adx*(bdy*cd-cdy*bd) - ady*(bdx*cd-cdx*bd) + ad*(bdx*cdy-cdx*bdy)
}

// circumcentre is the centre of the circle through a, b and c: two exact fractions, one division each.
func circumcentre(ax, ay, bx, by, cx, cy int) [2]float64 {
	d := 2 * (ax*(by-cy) + bx*(cy-ay) + cx*(ay-by))
	a2 := ax*ax + ay*ay
	b2 := bx*bx + by*by
	c2 := cx*cx + cy*cy
	ux := a2*(by-cy) + b2*(cy-ay) + c2*(ay-by)
	uy := a2*(cx-bx) + b2*(ax-cx) + c2*(bx-ax)
	return [2]float64{float64(ux) / float64(d), float64(uy) / float64(d)}
}

// circle is a circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
func circle(cx, cy, px, py float64) [][2]float64 {
	dx := px - cx
	dy := py - cy
	var corners [][2]float64
	for k := 0; k < steps; k++ {
		c := fmath.Cos(float64(k) * turn)
		s := fmath.Sin(float64(k) * turn)
		corners = append(corners, [2]float64{cx + (dx*c - dy*s), cy + (dx*s + dy*c)})
	}
	return corners
}

// hasEdge tells whether the triangle has the directed edge u -> v.
func hasEdge(triangle [3]int, u, v int) bool {
	for k := 0; k < 3; k++ {
		if triangle[k] == u && triangle[(k+1)%3] == v {
			return true
		}
	}
	return false
}

func (d *delaunay) x(v int) int { return d.xs[v] }

func (d *delaunay) y(v int) int { return d.ys[v] }

func (d *delaunay) isSuper(v int) bool { return v >= d.n }

func (d *delaunay) usesSuper(tri [3]int) bool {
	return d.isSuper(tri[0]) || d.isSuper(tri[1]) || d.isSuper(tri[2])
}

// -- drawing edges -------------------------------------------------------------

func edgeName(a, b int) string { return "edge " + strconv.Itoa(a) + " " + strconv.Itoa(b) }

func (d *delaunay) drawEdge(u, v int, state any) {
	a := min(u, v)
	b := max(u, v)
	if d.isSuper(a) {
		return // both ends are far outside the picture
	}
	d.drawn[[2]int{a, b}] = true
	d.plane.Path(edgeName(a, b), [][2]float64{{float64(d.x(a)), float64(d.y(a))}, {float64(d.x(b)), float64(d.y(b))}}, false, state)
}

func (d *delaunay) eraseEdge(u, v int) {
	a := min(u, v)
	b := max(u, v)
	if d.drawn[[2]int{a, b}] {
		delete(d.drawn, [2]int{a, b})
		d.plane.Path(edgeName(a, b), nil, false, nil)
	}
}

// -- Bowyer-Watson -------------------------------------------------------------

func (d *delaunay) triangulate() [][3]int {
	d.triangles = append(d.triangles, [3]int{d.n, d.n + 1, d.n + 2})
	d.t.Note("Start with one huge triangle around every point; its corners are far outside the picture")
	for p := 0; p < d.n; p++ {
		d.insert(p)
	}
	d.removeSuper()
	return d.triangles
}

// contains tells whether point p is strictly inside the circle through the triangle's corners.
func (d *delaunay) contains(tri [3]int, p int) bool {
	return inCircle(d.x(tri[0]), d.y(tri[0]), d.x(tri[1]), d.y(tri[1]), d.x(tri[2]), d.y(tri[2]), d.x(p), d.y(p)) > 0
}

// insert removes every triangle whose circle holds p, then joins p to the edge of the hole.
func (d *delaunay) insert(p int) {
	for _, edge := range d.fan {
		d.drawEdge(edge[0], edge[1], nil)
	}
	d.fan = nil
	d.plane.Mark(p, "active")

	var bad, kept [][3]int
	for _, triangle := range d.triangles {
		d.tests++
		if d.contains(triangle, p) {
			bad = append(bad, triangle)
		} else {
			kept = append(kept, triangle)
		}
	}
	d.t.Set("in-circle tests", d.tests)
	d.t.Set("cavity triangles", len(bad))
	circles := 0
	for _, tri := range bad {
		if !d.usesSuper(tri) {
			centre := circumcentre(d.x(tri[0]), d.y(tri[0]), d.x(tri[1]), d.y(tri[1]), d.x(tri[2]), d.y(tri[2]))
			d.plane.Path("circle "+strconv.Itoa(circles), circle(centre[0], centre[1], float64(d.x(tri[0])), float64(d.y(tri[0]))),
				true, "rejected")
			circles++
		}
	}

	// The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
	// edge is inside the hole, and goes.
	var boundary [][2]int
	for i := 0; i < len(bad); i++ {
		for k := 0; k < 3; k++ {
			u := bad[i][k]
			v := bad[i][(k+1)%3]
			shared := false
			for j := 0; j < len(bad); j++ {
				if j != i && hasEdge(bad[j], v, u) {
					shared = true
				}
			}
			if !shared {
				boundary = append(boundary, [2]int{u, v})
			} else if u < v {
				d.eraseEdge(u, v)
			}
		}
	}
	d.triangles = kept
	for _, edge := range boundary {
		d.triangles = append(d.triangles, [3]int{edge[0], edge[1], p})
		d.drawEdge(p, edge[0], "active")
		d.fan = append(d.fan, [2]int{p, edge[0]})
	}
	for k := 0; k < circles; k++ {
		d.plane.Path("circle "+strconv.Itoa(k), nil, false, nil)
	}
	d.plane.Mark(p, "visited")
	d.t.Set("triangles", len(d.triangles))
}

// removeSuper drops every triangle that uses a corner of the super-triangle: what is left is the triangulation.
func (d *delaunay) removeSuper() {
	for _, edge := range d.fan {
		d.drawEdge(edge[0], edge[1], nil)
	}
	d.fan = nil
	d.t.Note("Drop every triangle that uses a corner of the huge triangle")
	var kept [][3]int
	for _, triangle := range d.triangles {
		if d.usesSuper(triangle) {
			for k := 0; k < 3; k++ {
				u := triangle[k]
				v := triangle[(k+1)%3]
				if d.isSuper(u) || d.isSuper(v) {
					d.eraseEdge(u, v) // an edge between two points stays: it is on the hull
				}
			}
		} else {
			kept = append(kept, triangle)
		}
	}
	d.triangles = kept
	d.t.Set("triangles", len(d.triangles))
	var points []int
	for i := 0; i < d.n; i++ {
		points = append(points, i)
	}
	d.plane.MarkAll(points, "done")
}

// -- Voronoi -------------------------------------------------------------------

// voronoi joins the centres of triangles that share an edge: each triangle's circumcentre is a Voronoi vertex.
// An edge on the hull gets a ray outwards instead.
func (d *delaunay) voronoi() {
	d.t.Note("The Voronoi diagram: join the circumcentres of every two triangles that share an edge")
	var centres [][2]float64
	for _, tri := range d.triangles {
		centre := circumcentre(d.x(tri[0]), d.y(tri[0]), d.x(tri[1]), d.y(tri[1]), d.x(tri[2]), d.y(tri[2]))
		centres = append(centres, centre)
		cx := centre[0]
		cy := centre[1]
		if d.plane.XMin() <= cx && cx <= d.plane.XMax() && d.plane.YMin() <= cy && cy <= d.plane.YMax() {
			d.plane.AddPoint(cx, cy, nil, "diamond")
		}
	}
	rays := 0
	for i := 0; i < len(d.triangles); i++ {
		triangle := d.triangles[i]
		for k := 0; k < 3; k++ {
			u := triangle[k]
			v := triangle[(k+1)%3]
			neighbour := -1
			for j := 0; j < len(d.triangles); j++ {
				if hasEdge(d.triangles[j], v, u) {
					neighbour = j
				}
			}
			from := centres[i]
			if neighbour > i {
				d.plane.Path("voronoi "+strconv.Itoa(i)+" "+strconv.Itoa(neighbour), [][2]float64{from, centres[neighbour]}, false, "path")
			} else if neighbour < 0 {
				// A hull edge: the cell boundary runs out to the right of u -> v, for ever.
				outX := from[0] + 100.0*float64(d.y(v)-d.y(u))
				outY := from[1] - 100.0*float64(d.x(v)-d.x(u))
				d.plane.Path("ray "+strconv.Itoa(rays), [][2]float64{from, {outX, outY}}, false, "path")
				rays++
			}
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("plane", input.Get("plane"))
	var xs, ys []int
	for _, p := range input.Get("points").Items() {
		xs = append(xs, p.At(0).Int())
		ys = append(ys, p.At(1).Int())
	}
	for i := 0; i < len(xs); i++ {
		plane.AddPoint(float64(xs[i]), float64(ys[i]), name(i), "dot")
	}
	d := newDelaunay(t, plane, xs, ys)
	d.triangulate()
	d.voronoi()
}
