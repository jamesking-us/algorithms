// Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
// stored it, and a read answers once R of them have replied. Versions are numbered by the one client
// that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
// shares a replica with every write quorum, so a read sees the latest acknowledged write. After
// answering, the reader writes the newest copy back to any replica that replied with an older one (read
// repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
// is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).
package quorumreplication

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	versionCol = 0 // the columns of the replicas table
	valueCol   = 1
	hintCol    = 2
)

// op is an operation: "write", "read", "down" or "up". replies are the nodes that answer, in order.
type op struct {
	kind    string
	value   int
	replies []int
	node    int
}

// target is a target of a request: the node, and the replica it stands in for, or -1.
type target struct {
	node, owner int
}

// ownerOf returns the replica a target stands in for, or -1 if it is on the preference list itself.
func ownerOf(targets []target, node int) int {
	for _, tg := range targets {
		if tg.node == node {
			return tg.owner
		}
	}
	return -1
}

type cluster struct {
	g            *algoviz.Graph
	t            *algoviz.Tracer
	replicas     int // nodes 0 .. replicas - 1 form the ring; the last node is the client
	client       int
	n, r, w      int
	version      []int // 0: the node holds no copy of the key
	value        []int
	hint         []int // the replica a stand-in holds its copy for, or -1
	down         []bool
	shown        []string // the mark each node shows
	labelled     []int    // replicas whose link to the client carries a label
	writes       int      // the client numbers its writes: version 1 is the initial value
	acknowledged int      // the version of the latest write that reached W replicas
	table        *algoviz.Grid
}

func newCluster(g *algoviz.Graph, t *algoviz.Tracer, n, r, w, initial int) *cluster {
	replicas := g.Size() - 1
	c := &cluster{g: g, t: t, replicas: replicas, client: replicas, n: n, r: r, w: w,
		version: make([]int, replicas), value: make([]int, replicas), hint: make([]int, replicas),
		down: make([]bool, replicas), shown: make([]string, replicas)}
	for i := 0; i < replicas; i++ {
		c.hint[i] = -1
		c.shown[i] = "idle"
	}
	var rows []string
	for i := 0; i < replicas; i++ {
		rows = append(rows, g.Label(i))
	}
	c.table = t.Table("replicas", rows, []string{"version", "value", "hint for"})
	t.Set("N", n)
	t.Set("R", r)
	t.Set("W", w)
	for i := 0; i < n; i++ { // the key's preference list: the first N nodes on the ring
		c.store(i, 1, initial)
	}
	c.acknowledged = 1
	c.paint()
	return c
}

func (c *cluster) store(node, newVersion, newValue int) {
	c.version[node] = newVersion
	c.value[node] = newValue
	c.table.Set(node, versionCol, newVersion)
	c.table.Set(node, valueCol, newValue)
}

// put stores a version on a node unless it has a newer one; a stand-in also records whose copy it is.
func (c *cluster) put(node, owner, newVersion, newValue int) {
	if newVersion > c.version[node] {
		c.store(node, newVersion, newValue)
	}
	if owner >= 0 && c.hint[node] != owner {
		c.hint[node] = owner
		c.table.SetText(node, hintCol, c.g.Label(owner))
	}
}

// paint marks every node: down, holding a hinted copy, up to date, stale, or holding nothing.
func (c *cluster) paint() {
	newest := slices.Max(c.version)
	for i := 0; i < c.replicas; i++ {
		var state string
		switch {
		case c.down[i]:
			state = "pivot"
		case c.hint[i] >= 0:
			state = "frontier"
		case c.version[i] == 0:
			state = "idle"
		case c.version[i] == newest:
			state = "done"
		default:
			state = "rejected"
		}
		if state != c.shown[i] {
			c.g.MarkNode(i, state)
			c.shown[i] = state
		}
	}
}

func (c *cluster) send(node int, text string) {
	c.g.LabelEdge(c.client, node, text)
	if !slices.Contains(c.labelled, node) {
		c.labelled = append(c.labelled, node)
	}
}

func (c *cluster) clearLinks() {
	for _, node := range c.labelled {
		c.g.ClearEdgeLabel(c.client, node)
	}
	c.labelled = nil
}

// targets returns the first N nodes that are up, walking the ring from the key's home. A node
// beyond the preference list stands in for the first replica of the list that is down.
func (c *cluster) targets() []target {
	var missing []int
	for i := 0; i < c.n; i++ {
		if c.down[i] {
			missing = append(missing, i)
		}
	}
	var chosen []target
	for i := 0; i < c.replicas; i++ {
		if len(chosen) == c.n {
			break
		}
		if c.down[i] {
			continue
		}
		if i < c.n {
			chosen = append(chosen, target{i, -1})
		} else {
			chosen = append(chosen, target{i, missing[0]})
			missing = missing[1:]
		}
	}
	return chosen
}

func (c *cluster) labels(nodes []int) string {
	var names []string
	for _, node := range nodes {
		names = append(names, c.g.Label(node))
	}
	return strings.Join(names, ", ")
}

// write sends the new version to every target; the ones in replies store it and acknowledge, in
// that order. It returns whether W acknowledgements came back.
func (c *cluster) write(newValue int, replies []int) bool {
	c.clearLinks()
	c.writes++
	newVersion := c.writes + 1
	c.t.Set("operation", "write "+strconv.Itoa(newValue)+" as version "+strconv.Itoa(newVersion))
	targets := c.targets()
	for _, tg := range targets {
		c.send(tg.node, "put #"+strconv.Itoa(newVersion))
		if tg.owner >= 0 {
			owner := c.g.Label(tg.owner)
			c.t.Note(owner + " is down: " + c.g.Label(tg.node) + " takes its copy, with a hint that it belongs to " + owner)
		}
	}
	acks := 0
	for _, node := range replies {
		owner := ownerOf(targets, node)
		c.g.Inspect(c.client, node)
		c.put(node, owner, newVersion, newValue)
		c.send(node, "ack")
		acks++
		if acks == c.w {
			c.acknowledged = newVersion
			c.t.Set("acknowledged", newVersion)
			c.t.Note("W = " + strconv.Itoa(c.w) + " acknowledged: the client is told the write succeeded")
		}
	}
	c.paint()
	var lost []int
	for _, tg := range targets {
		if !slices.Contains(replies, tg.node) {
			lost = append(lost, tg.node)
		}
	}
	if len(lost) == 1 {
		c.t.Note("The put to " + c.labels(lost) + " is lost: it keeps the older version")
	} else if len(lost) > 1 {
		c.t.Note("The puts to " + c.labels(lost) + " are lost: they keep the older version")
	}
	if acks == 0 {
		c.t.Note("No acknowledgements of W = " + strconv.Itoa(c.w) + ": the write failed")
	} else if acks < c.w {
		c.t.Note("Only " + strconv.Itoa(acks) + " of W = " + strconv.Itoa(c.w) +
			" acknowledged: the client is told the write failed, yet version " + strconv.Itoa(newVersion) +
			" stays on " + c.labels(replies) + " and nothing removes it")
	}
	return acks >= c.w
}

// read asks every target; it answers with the newest of the first R replies, then repairs every
// replica that replied with an older version. It returns the value read, or -1 if fewer than R
// replied.
func (c *cluster) read(replies []int) int {
	c.clearLinks()
	c.t.Set("operation", "read")
	targets := c.targets()
	for _, tg := range targets {
		c.send(tg.node, "get")
	}
	answer := -1
	best := -1
	for k, node := range replies {
		c.g.Inspect(node, c.client)
		v := c.table.Get(node, versionCol)
		x := c.table.Get(node, valueCol)
		if v > 0 {
			c.send(node, "#"+strconv.Itoa(v)+" = "+strconv.Itoa(x))
		} else {
			c.send(node, "no copy")
		}
		if k < c.r && v > best {
			best = v
			answer = x
		}
		if k == c.r-1 {
			c.t.Set("read", answer)
			said := "Replies from R = " + strconv.Itoa(c.r) + ": the newest is version " + strconv.Itoa(best) +
				", so the read returns " + strconv.Itoa(answer)
			if best < c.acknowledged {
				c.t.Note(said + ", a stale value, though version " + strconv.Itoa(c.acknowledged) + " was acknowledged")
			} else {
				c.t.Note(said)
			}
		}
	}
	if len(replies) < c.r {
		c.t.Note("Only " + strconv.Itoa(len(replies)) + " of R = " + strconv.Itoa(c.r) + " replied: the read fails")
		return -1
	}
	newest := 0
	for _, node := range replies {
		newest = max(newest, c.version[node])
	}
	source := -1
	for _, node := range replies {
		if source < 0 && c.version[node] == newest {
			source = node
		}
	}
	for _, node := range replies {
		if c.version[node] < newest {
			owner := ownerOf(targets, node)
			c.put(node, owner, newest, c.value[source])
			c.send(node, "repair #"+strconv.Itoa(newest))
			c.t.Note("Read repair: " + c.g.Label(node) + " answered with an older version, so it is sent version " +
				strconv.Itoa(newest))
		}
	}
	c.paint()
	return answer
}

func (c *cluster) fail(node int) {
	c.clearLinks()
	c.down[node] = true
	c.t.Set("operation", c.g.Label(node)+" goes down")
	c.paint()
}

// recover brings the node back; every stand-in holding a copy for it hands the copy over and drops it.
func (c *cluster) recover(node int) {
	c.clearLinks()
	c.down[node] = false
	c.t.Set("operation", c.g.Label(node)+" comes back")
	for holder := 0; holder < c.replicas; holder++ {
		if c.hint[holder] != node {
			continue
		}
		linked := false
		for _, e := range c.g.Edges() {
			if (e.U == holder && e.V == node) || (e.U == node && e.V == holder) {
				linked = true
			}
		}
		if !linked {
			c.g.AddEdge(holder, node)
		}
		c.g.LabelEdge(holder, node, "handoff #"+strconv.Itoa(c.version[holder]))
		if c.version[holder] > c.version[node] {
			c.store(node, c.version[holder], c.value[holder])
		}
		c.t.Note("Hinted handoff: " + c.g.Label(holder) + " gives " + c.g.Label(node) +
			" the copy it kept for it, then deletes its own")
		c.hint[holder] = -1
		c.version[holder] = 0
		c.value[holder] = 0
		c.table.Clear(holder, versionCol)
		c.table.Clear(holder, valueCol)
		c.table.Clear(holder, hintCol)
		if linked {
			c.g.ClearEdgeLabel(holder, node)
		} else {
			c.g.RemoveEdge(holder, node)
		}
	}
	c.paint()
}

// replicate applies the operations in order and returns the cluster. Replies name nodes by number.
func replicate(g *algoviz.Graph, t *algoviz.Tracer, n, r, w, initial int, ops []op) *cluster {
	c := newCluster(g, t, n, r, w, initial)
	for _, o := range ops {
		switch o.kind {
		case "write":
			c.write(o.value, o.replies)
		case "read":
			c.read(o.replies)
		case "down":
			c.fail(o.node)
		default:
			c.recover(o.node)
		}
	}
	return c
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Up to date")
	t.Legend("rejected", "Stale")
	t.Legend("frontier", "Holds a hint")
	t.Legend("pivot", "Down")
	g := t.Graph("ring", input.Get("graph"))
	var labels []string
	for i := 0; i < g.Size(); i++ {
		labels = append(labels, g.Label(i))
	}
	var ops []op
	for _, item := range input.Get("ops").Items() {
		kind := item.Get("op").Str()
		if kind == "write" || kind == "read" {
			var replies []int
			for _, name := range item.Get("replies").Items() {
				replies = append(replies, slices.Index(labels, name.Str()))
			}
			value := 0
			if item.Has("value") {
				value = item.Get("value").Int()
			}
			ops = append(ops, op{kind, value, replies, -1})
		} else {
			ops = append(ops, op{kind, 0, nil, slices.Index(labels, item.Get("node").Str())})
		}
	}
	replicate(g, t, input.Get("n").Int(), input.Get("r").Int(), input.Get("w").Int(), input.Get("initial").Int(), ops)
}
