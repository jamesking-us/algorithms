// Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
// the first server at or after it. When a server joins or leaves, only the keys next to it move.
package consistenthashing

import (
	"algoviz"
	"algoviz/fmath"
	"slices"
	"strconv"
	"strings"
)

const (
	ring   = 64  // positions on the ring, numbered clockwise from the top
	radius = 0.8 // of the ring as it is drawn
)

// consistentHashing is servers on a ring, each at replicas points, and the keys each one holds.
//
// points holds the ring positions of the server points in increasing order, and owner[i] is the
// number of the server whose point is at points[i].
type consistentHashing struct {
	t           *algoviz.Tracer
	names       []string // every server that may ever join: its number is its place in this list
	replicas    int
	circle      *algoviz.Plane
	points      *algoviz.Array
	load        *algoviz.Grid
	size        int // server points on the ring
	owner       []int
	dot         []int  // dot[i] is the mark on the circle for points[i]
	taken       []bool // ring positions that hold a server point
	joined      []bool
	servers     int
	keys        []string // every key stored, in order of arrival
	keyPosition []int
	keyDot      []int
	held        [][]int // held[s]: the keys server s holds, as numbers into keys
}

func newConsistentHashing(t *algoviz.Tracer, names []string, replicas int) *consistentHashing {
	c := &consistentHashing{t: t, names: names, replicas: replicas, taken: make([]bool, ring)}
	c.circle = t.Plane("circle", algoviz.MustParseJSON("{\"x_min\": -1, \"x_max\": 1, \"y_min\": -1, \"y_max\": 1}"))
	c.points = t.Array("points", make([]int, replicas*len(names)))
	c.load = t.Table("load", []string{"keys"}, names)
	var circle [][2]float64
	for position := 0; position < ring; position++ {
		circle = append(circle, at(position))
	}
	c.circle.Path("ring", circle, true, nil)
	c.points.Extent(0, c.points.Len())
	c.joined = make([]bool, len(names))
	c.held = make([][]int, len(names))
	return c
}

// hashOf is a 32-bit number computed from every letter of the name, then scrambled.
//
// Without the scrambling, names that differ in one letter would land side by side.
func hashOf(name string) int {
	var h uint32
	for k := 0; k < len(name); k++ {
		h = h*37 + uint32(name[k]) // uint32 arithmetic wraps round, keeping 32 bits
	}
	h ^= h >> 16
	h *= 0x85EBCA6B
	h ^= h >> 13
	h *= 0xC2B2AE35
	h ^= h >> 16
	return int(h) // the 32 bits as an unsigned number
}

// positionOf is where a name falls on the ring.
func positionOf(name string) int {
	return hashOf(name) % ring
}

// inArc reports whether a ring position lies after before and at or before upto, going clockwise.
func inArc(position, before, upto int) bool {
	if before < upto {
		return before < position && position <= upto
	}
	return position > before || position <= upto // the arc passes the top of the ring
}

// at is the place on the circle of a ring position, as {x, y}: 0 at the top, going clockwise.
func at(position int) [2]float64 {
	angle := 2.0 * fmath.Pi * float64(position) / ring
	return [2]float64{radius * fmath.Sin(angle), radius * fmath.Cos(angle)}
}

// successor is a binary search for the first server point at or after a position, wrapping
// round to the first of all.
func (c *consistentHashing) successor(position int) int {
	lo := 0
	hi := c.size
	for lo < hi {
		mid := (lo + hi) / 2
		if c.points.Get(mid) < position {
			lo = mid + 1
		} else {
			hi = mid
		}
	}
	if lo == c.size {
		lo = 0 // past the last point: carry on round to the first
	}
	c.points.Pointer("found", lo)
	return lo
}

// locate returns the number of the server a key belongs to. There must be a server on the ring.
func (c *consistentHashing) locate(key string) int {
	position := positionOf(key)
	c.t.Set("hash", key+" -> "+strconv.Itoa(position))
	return c.owner[c.successor(position)]
}

// put stores a key on the server it belongs to, and returns that server's number.
func (c *consistentHashing) put(key string) int {
	if slices.Contains(c.keys, key) {
		return c.locate(key) // stored already: it is where a lookup finds it
	}
	position := positionOf(key)
	c.t.Set("hash", key+" -> "+strconv.Itoa(position))
	place := at(position)
	mark := c.circle.AddPoint(place[0], place[1], key, "dot")
	i := c.successor(position)
	server := c.owner[i]
	c.circle.Pair(mark, c.dot[i])
	c.circle.Group(mark, server)
	c.keys = append(c.keys, key)
	c.keyPosition = append(c.keyPosition, position)
	c.keyDot = append(c.keyDot, mark)
	c.held[server] = append(c.held[server], len(c.keys)-1)
	c.load.Set(0, server, len(c.held[server]))
	return server
}

// lookup finds the server a key belongs to, as a client would.
func (c *consistentHashing) lookup(key string) int {
	server := c.locate(key)
	c.t.Note(key + " is at " + strconv.Itoa(positionOf(key)) + ": the first server point at or after it belongs to " +
		c.names[server])
	return server
}

// join puts a server on the ring. It returns how many keys moved to it.
func (c *consistentHashing) join(server int) int {
	if c.joined[server] {
		return 0
	}
	c.joined[server] = true
	c.servers++
	c.load.Set(0, server, 0)
	moved := 0
	for replica := 1; replica <= c.replicas; replica++ {
		point := c.names[server] + "_" + strconv.Itoa(replica)
		position := positionOf(point)
		for c.taken[position] {
			position = (position + 1) % ring // that position has a server point already: take the next
		}
		c.taken[position] = true
		c.t.Set("hash", point+" -> "+strconv.Itoa(position))
		i := c.insert(position, server)
		moved += c.takeOver(i)
	}
	return moved
}

// insert adds a server point, keeping the points in order. It returns where it went.
func (c *consistentHashing) insert(position, server int) int {
	i := c.size
	for i > 0 && c.points.Peek(i-1) > position {
		c.points.Set(i, c.points.Peek(i-1)) // shift the later points up to make room
		i--
	}
	c.points.Set(i, position)
	c.size++
	place := at(position)
	mark := c.circle.AddPoint(place[0], place[1], c.names[server], "diamond")
	c.circle.Group(mark, server)
	c.owner = slices.Insert(c.owner, i, server)
	c.dot = slices.Insert(c.dot, i, mark)
	return i
}

// takeOver moves to the new point at points[i] the keys between the point before it and itself.
func (c *consistentHashing) takeOver(i int) int {
	if c.size == 1 {
		return 0
	}
	server := c.owner[i]
	after := c.owner[(i+1)%c.size] // until now these keys went on to the next point
	if after == server {
		return 0
	}
	before := c.points.Peek((i + c.size - 1) % c.size)
	position := c.points.Peek(i)
	var moving, staying []int
	for _, k := range c.held[after] {
		if inArc(c.keyPosition[k], before, position) {
			moving = append(moving, k)
		} else {
			staying = append(staying, k)
		}
	}
	if len(moving) == 0 {
		return 0
	}
	c.circle.Path("arc", arc(before, position), false, "active")
	var listed []string
	for _, k := range moving {
		listed = append(listed, c.keys[k])
	}
	c.t.Note(c.names[server] + " takes the keys after " + strconv.Itoa(before) + " up to " + strconv.Itoa(position) +
		" from " + c.names[after] + ": " + strings.Join(listed, ", "))
	for _, k := range moving {
		c.circle.Group(c.keyDot[k], server)
		c.held[server] = append(c.held[server], k)
	}
	c.held[after] = staying
	c.load.Set(0, after, len(c.held[after]))
	c.load.Set(0, server, len(c.held[server]))
	c.circle.Path("arc", nil, false, nil)
	return len(moving)
}

// arc is the stretch of the ring from one position clockwise to another.
func arc(before, position int) [][2]float64 {
	points := [][2]float64{at(before)}
	for before != position {
		before = (before + 1) % ring
		points = append(points, at(before))
	}
	return points
}

// leave takes a server off the ring. Its keys go to whichever server now follows them. It
// returns how many.
func (c *consistentHashing) leave(server int) int {
	if !c.joined[server] || c.servers == 1 {
		return 0
	}
	c.joined[server] = false
	c.servers--
	i := 0
	for i < c.size {
		if c.owner[i] == server {
			c.remove(i)
		} else {
			i++
		}
	}
	orphans := c.held[server]
	c.held[server] = nil
	c.load.Set(0, server, 0)
	if len(orphans) > 0 {
		c.t.Note(c.names[server] + " has left: each of its keys goes on round the ring to the next server point")
	}
	for _, k := range orphans {
		i = c.successor(c.keyPosition[k])
		heir := c.owner[i]
		c.circle.Pair(c.keyDot[k], c.dot[i])
		c.circle.Group(c.keyDot[k], heir)
		c.held[heir] = append(c.held[heir], k)
		c.load.Set(0, heir, len(c.held[heir]))
	}
	return len(orphans)
}

// remove takes the server point at points[i] off the ring and closes the gap.
func (c *consistentHashing) remove(i int) {
	c.taken[c.points.Peek(i)] = false
	c.circle.Remove(c.dot[i])
	for j := i; j < c.size-1; j++ {
		c.points.Set(j, c.points.Peek(j+1))
	}
	c.size--
	c.points.Extent(c.size, c.points.Len())
	c.owner = slices.Delete(c.owner, i, i+1)
	c.dot = slices.Delete(c.dot, i, i+1)
}

// movedByModulo is how many of the keys would change server under "hash mod servers" when the
// number of servers changes.
func (c *consistentHashing) movedByModulo(before, after int) int {
	moved := 0
	for _, key := range c.keys {
		if hashOf(key)%before != hashOf(key)%after {
			moved++
		}
	}
	return moved
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	names := input.Get("servers").Strs()
	r := newConsistentHashing(t, names, input.Get("replicas").Int())
	for _, operation := range input.Get("operations").Items() {
		name := operation.At(0).Str()
		what := operation.At(1).Str()
		if name == "join" {
			servers := r.servers
			moved := r.join(slices.Index(names, what))
			if servers > 0 && r.servers > servers && len(r.keys) > 0 {
				modulo := r.movedByModulo(servers, servers+1)
				t.Note(strconv.Itoa(moved) + " of " + strconv.Itoa(len(r.keys)) + " keys moved to " + what +
					". Under hash mod servers, going from " + strconv.Itoa(servers) + " to " + strconv.Itoa(servers+1) +
					" would move " + strconv.Itoa(modulo) + " of them")
			}
		} else if name == "leave" {
			servers := r.servers
			moved := r.leave(slices.Index(names, what))
			if r.servers < servers && len(r.keys) > 0 {
				modulo := r.movedByModulo(servers, servers-1)
				t.Note(strconv.Itoa(moved) + " of " + strconv.Itoa(len(r.keys)) + " keys moved off " + what +
					". Under hash mod servers, going from " + strconv.Itoa(servers) + " to " + strconv.Itoa(servers-1) +
					" would move " + strconv.Itoa(modulo) + " of them")
			}
		} else if name == "put" && r.servers > 0 {
			r.put(what)
		} else if name == "lookup" && r.servers > 0 {
			r.lookup(what)
		}
	}
}
