// DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.
package dbscan

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	unvisited = -2
	noise     = -1
)

var pi = fmath.Pi

// search is one run of DBSCAN over the points of a plane.
type search struct {
	plane     *algoviz.Plane
	queue     *algoviz.Queue[int]
	t         *algoviz.Tracer
	points    []int
	eps       float64
	minPoints int
	labels    []int // the cluster of each point, or noise
	core      []bool
	clusters  int
}

func newSearch(plane *algoviz.Plane, queue *algoviz.Queue[int], t *algoviz.Tracer, points []int, eps float64, minPoints int) *search {
	s := &search{plane: plane, queue: queue, t: t, points: points, eps: eps, minPoints: minPoints,
		labels: make([]int, len(points)), core: make([]bool, len(points))}
	for i := range s.labels {
		s.labels[i] = unvisited
	}
	return s
}

// neighbours returns every point within eps of point p, p itself included, in input order.
func neighbours(plane *algoviz.Plane, points []int, p int, eps float64) []int {
	var near []int
	for q := range points {
		dx := plane.X(points[q]) - plane.X(points[p])
		dy := plane.Y(points[q]) - plane.Y(points[p])
		if dx*dx+dy*dy <= eps*eps {
			near = append(near, q)
		}
	}
	return near
}

// circle returns positions around a circle, close enough together to draw it.
func circle(cx, cy, radius float64) [][2]float64 {
	const sides = 40
	var around [][2]float64
	for s := 0; s < sides; s++ {
		angle := 2.0 * pi * float64(s) / sides
		around = append(around, [2]float64{cx + radius*fmath.Cos(angle), cy + radius*fmath.Sin(angle)})
	}
	return around
}

func (s *search) isCore(p int) bool {
	return s.core[p]
}

// denseAround counts the points within eps of p. With at least minPoints, p is a core point:
// return them. Otherwise nil.
func (s *search) denseAround(p int) []int {
	centre := s.points[p]
	reach := "reach of point " + strconv.Itoa(p)
	s.plane.Path(reach, circle(s.plane.X(centre), s.plane.Y(centre), s.eps), true, nil)
	near := neighbours(s.plane, s.points, p, s.eps)
	s.t.Set("neighbours", len(near))
	if len(near) < s.minPoints {
		s.plane.Path(reach, nil, false, nil)
		return nil
	}
	s.core[p] = true
	return near
}

// claim: the neighbours of a core point belong to its cluster. Those not seen before will be
// examined in turn.
func (s *search) claim(near []int, cluster int) {
	for _, q := range near {
		switch s.labels[q] {
		case noise:
			// Seen before and found not to be a core point: it joins as a border point, and the search stops there.
			s.labels[q] = cluster
			s.plane.Mark(s.points[q], "idle")
			s.plane.Group(s.points[q], cluster)
		case unvisited:
			s.labels[q] = cluster
			s.plane.Group(s.points[q], cluster)
			s.plane.Mark(s.points[q], "frontier")
			s.queue.Push(q)
		}
	}
}

// cluster labels every point with the number of its cluster, or with noise.
func (s *search) cluster() []int {
	for p := range s.points {
		if s.labels[p] != unvisited {
			continue
		}
		near := s.denseAround(p)
		if near == nil {
			s.labels[p] = noise // for now: a cluster found later may still reach it
			s.plane.Mark(s.points[p], "rejected")
			continue
		}
		// A core point that belongs to no cluster yet starts a new one.
		cluster := s.clusters
		s.clusters++
		s.t.Set("clusters", s.clusters)
		s.labels[p] = cluster
		s.plane.Group(s.points[p], cluster)
		s.claim(near, cluster)
		for !s.queue.Empty() {
			q := s.queue.Pop()
			s.plane.Mark(s.points[q], "idle")
			near = s.denseAround(q)
			if near != nil {
				s.claim(near, cluster) // a core point: the cluster grows through it
			}
		}
	}
	return s.labels
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	plane := t.Plane("data", input.Get("plane"))
	var points []int
	for _, item := range input.Get("points").Items() {
		points = append(points, plane.Add(item.At(0).Float(), item.At(1).Float()))
	}
	queue := t.Queue("to visit")
	eps := input.Get("eps").Float()
	minPoints := input.Get("min_points").Int()
	t.Set("eps", eps)
	t.Set("min_points", minPoints)
	s := newSearch(plane, queue, t, points, eps, minPoints)
	labels := s.cluster()
	core := 0
	border := 0
	noisy := 0
	for p := range points {
		if s.isCore(p) {
			core++
		} else if labels[p] == noise {
			noisy++
		} else {
			border++
		}
	}
	t.Set("neighbours", nil)
	t.Set("core points", core)
	t.Set("border points", border)
	t.Set("noise points", noisy)
}
