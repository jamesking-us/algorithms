// Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.
package dialsalgorithm

import (
	"math"
	"strconv"

	"algoviz"
)

const unreached = math.MaxInt

// find gives the position of node in a bucket.
func find(buckets *algoviz.Buckets, bucket, node int) int {
	i := 0
	for buckets.PeekKey(bucket, i) != node {
		i++
	}
	return i
}

// dial returns the cost of the cheapest route from source to each node (math.MaxInt if none).
//
// Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for its
// distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each bucket only ever
// holds nodes at one distance.
func dial(g *algoviz.Graph, t *algoviz.Tracer, source int) []int {
	largest := 0
	for _, e := range g.Edges() {
		largest = max(largest, int(e.Weight))
	}
	buckets := t.Buckets("buckets", largest+1)
	t.Note("The largest weight is " + strconv.Itoa(largest) + ", so " + strconv.Itoa(largest+1) +
		" buckets: a node at distance d waits in bucket d mod " + strconv.Itoa(largest+1))
	dist := make([]int, g.Size())
	parent := make([]int, g.Size())
	for i := range dist {
		dist[i] = unreached
		parent[i] = -1
	}

	dist[source] = 0
	g.SetValue(source, 0)
	g.MarkNode(source, "frontier")
	buckets.PutValueLabelled(0, source, 0, g.Label(source))
	waiting := 1
	d := 0 // the distance whose bucket is being emptied
	for waiting > 0 {
		b := d % (largest + 1)
		t.Set("distance", d)
		buckets.Probe(b)
		for buckets.Size(b) > 0 {
			u := buckets.PeekKey(b, 0)
			buckets.Remove(b, 0)
			waiting -= 1
			g.MarkNode(u, "active")
			for v := range g.Neighbors(u) {
				candidate := d + int(g.Weight(u, v))
				if candidate < dist[v] {
					if dist[v] != unreached { // v is waiting already: it moves to an earlier bucket
						g.MarkEdge(parent[v], v, "idle")
						old := dist[v] % (largest + 1)
						buckets.Remove(old, find(buckets, old, v))
						waiting -= 1
					}
					dist[v] = candidate
					parent[v] = u
					g.SetValue(v, float64(candidate))
					g.MarkEdge(u, v, "tree")
					g.MarkNode(v, "frontier")
					buckets.PutValueLabelled(candidate%(largest+1), v, candidate, g.Label(v))
					waiting += 1
				}
			}
			g.MarkNode(u, "done")
		}
		d += 1
	}
	return dist
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	dial(t.Graph("g", input.Get("graph")), t, input.Get("source").Int())
}
