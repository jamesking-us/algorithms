// File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
// and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
// file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
// cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
// carry the number of the grant it was made under: a write from an owner whose lease has since been given
// to another carries an old number and is rejected. The agents are a script of timed actions.
package fileleases

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	ownerCol   = 0 // the columns of the files table
	expiresCol = 1
	fencingCol = 2
	contentCol = 3
)

// leases is the lease service and the file store behind it.
type leases struct {
	files    *algoviz.Grid
	timeline *algoviz.Grid
	t        *algoviz.Tracer
	agents   []string
	names    []string
	rows     [][]int // rows[agent][file] is that pair's row of the timeline
	ttl      int     // how long a lease lasts without a heartbeat
	fencing  bool    // whether the store checks the fencing number of a write
	owner    []int
	expires  []int
	grants   []int // the file's fencing number: how many times it has been granted
	content  []int
	waiting  [][]int
	// What each agent believes about each file: that it holds the lease, under which grant, and
	// what the file contained when it last read or wrote it.
	believes    [][]bool
	token       [][]int
	copy        [][]int
	lostUpdates int
}

func newLeases(files, timeline *algoviz.Grid, t *algoviz.Tracer, agents, names []string,
	content []int, rows [][]int, ttl int, fencing bool) *leases {
	count := len(names)
	l := &leases{files: files, timeline: timeline, t: t, agents: agents, names: names, rows: rows, ttl: ttl,
		fencing: fencing}
	l.owner = make([]int, count)
	for file := range l.owner {
		l.owner[file] = -1
	}
	l.expires = make([]int, count)
	l.grants = make([]int, count)
	l.content = slices.Clone(content)
	l.waiting = make([][]int, count)
	for agent := 0; agent < len(agents); agent++ {
		l.believes = append(l.believes, make([]bool, count))
		l.token = append(l.token, make([]int, count))
		l.copy = append(l.copy, make([]int, count))
	}
	return l
}

func (l *leases) show(agent, file, time int, text, state string) {
	l.timeline.SetText(l.rows[agent][file], time, text)
	if state != "" {
		l.timeline.Mark(l.rows[agent][file], time, state)
	}
}

func (l *leases) grant(agent, file, now int) {
	l.owner[file] = agent
	l.expires[file] = now + l.ttl
	l.grants[file]++
	l.files.SetText(file, ownerCol, l.agents[agent])
	l.files.Set(file, expiresCol, l.expires[file])
	l.files.Set(file, fencingCol, l.grants[file])
	l.believes[agent][file] = true
	l.token[agent][file] = l.grants[file]
	l.copy[agent][file] = l.content[file] // the new owner reads the file
	l.show(agent, file, now, "get", "done")
}

// passOn: the file is free: the first agent waiting for it, if any, gets the lease.
func (l *leases) passOn(file, now int) {
	l.owner[file] = -1
	if len(l.waiting[file]) > 0 {
		next := l.waiting[file][0]
		l.waiting[file] = l.waiting[file][1:]
		l.grant(next, file, now)
	} else {
		l.files.SetText(file, ownerCol, "-")
		l.files.Clear(file, expiresCol)
	}
}

// expire takes back every lease whose time ran out at or before `now`, and passes each on at that time.
func (l *leases) expire(now int) {
	for file := 0; file < len(l.names); file++ {
		for l.owner[file] >= 0 && l.expires[file] <= now {
			at := l.expires[file]
			late := l.owner[file]
			l.t.Set("time", at)
			l.show(late, file, at, "exp", "visited")
			l.passOn(file, at)
			heir := "the file is free"
			if l.owner[file] >= 0 {
				heir = "it passes to " + l.agents[l.owner[file]] + ", who was waiting"
			}
			l.t.Note("No heartbeat from " + l.agents[late] + ": its lease on " + l.names[file] +
				" runs out at time " + strconv.Itoa(at) + " and " + heir)
		}
	}
}

func (l *leases) claim(agent, file, now int) {
	if l.owner[file] < 0 {
		l.grant(agent, file, now)
	} else if l.owner[file] == agent {
		l.renew(agent, file, now)
	} else {
		l.believes[agent][file] = false // it can see that someone else holds the lease
		if !slices.Contains(l.waiting[file], agent) {
			l.waiting[file] = append(l.waiting[file], agent)
		}
		l.show(agent, file, now, "wait", "frontier")
	}
}

// renew is a heartbeat: the owner says it is still alive, and the expiry moves back.
func (l *leases) renew(agent, file, now int) {
	if l.owner[file] != agent {
		l.believes[agent][file] = false
		l.show(agent, file, now, "hb", "rejected")
		return
	}
	l.expires[file] = now + l.ttl
	l.files.Set(file, expiresCol, l.expires[file])
	l.show(agent, file, now, "hb", "")
}

// write: the agent adds `add` to its copy of the file and writes the result. Return whether the store
// took the write.
func (l *leases) write(agent, file, now, add int) bool {
	if !l.believes[agent][file] { // an agent that knows it has no lease does not write
		l.show(agent, file, now, "skip", "")
		return false
	}
	if l.fencing && l.token[agent][file] < l.grants[file] {
		l.believes[agent][file] = false
		l.show(agent, file, now, "wr", "rejected")
		l.t.Note(l.agents[agent] + " writes under grant " + strconv.Itoa(l.token[agent][file]) + ", but " +
			l.names[file] + " is at grant " + strconv.Itoa(l.grants[file]) + ": the store rejects the stale write")
		return false
	}
	value := l.copy[agent][file] + add
	overwritten := l.content[file] != l.copy[agent][file] // someone wrote since this agent read
	l.content[file] = value
	l.copy[agent][file] = value
	l.files.Set(file, contentCol, value)
	l.show(agent, file, now, "wr", "done")
	if overwritten {
		l.lostUpdates++
		l.files.Mark(file, contentCol, "target")
		l.t.Note(l.agents[agent] + " still believes it holds the lease and writes over a newer version of " +
			l.names[file] + ": the other agent's update is lost")
	}
	return true
}

func (l *leases) release(agent, file, now int) {
	l.believes[agent][file] = false
	l.show(agent, file, now, "rel", "")
	if l.owner[file] == agent {
		l.passOn(file, now)
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Granted or accepted")
	t.Legend("frontier", "Waiting")
	t.Legend("visited", "Lease expired")
	t.Legend("rejected", "Rejected")
	t.Legend("target", "Lost update")
	agents := input.Get("agents").Strs()
	names := input.Get("files").Strs()
	content := input.Get("content").Ints()
	events := input.Get("events").Items()
	until := input.Get("until").Int()
	// One row of the timeline for every agent and file that meet in the script, in order of appearance.
	rows := make([][]int, len(agents))
	for agent := range rows {
		rows[agent] = make([]int, len(names))
		for file := range rows[agent] {
			rows[agent][file] = -1
		}
	}
	var labels []string
	for _, event := range events {
		agent := event.Get("agent").Int()
		file := event.Get("file").Int()
		if rows[agent][file] < 0 {
			rows[agent][file] = len(labels)
			labels = append(labels, agents[agent]+": "+names[file])
		}
	}
	var times []string
	for time := 0; time <= until; time++ {
		times = append(times, strconv.Itoa(time))
	}
	files := t.Table("files", names, []string{"owner", "expires", "fencing", "content"})
	timeline := t.Table("timeline", labels, times)
	for file := 0; file < len(names); file++ {
		files.SetText(file, ownerCol, "-")
		files.Set(file, fencingCol, 0)
		files.Set(file, contentCol, content[file])
	}
	l := newLeases(files, timeline, t, agents, names, content, rows, input.Get("ttl").Int(),
		input.Get("fencing").Bool())
	for _, event := range events {
		now := event.Get("time").Int()
		l.expire(now)
		t.Set("time", now)
		agent := event.Get("agent").Int()
		file := event.Get("file").Int()
		switch event.Get("action").Str() {
		case "claim":
			l.claim(agent, file, now)
		case "renew":
			l.renew(agent, file, now)
		case "write":
			l.write(agent, file, now, event.Get("add").Int())
		default:
			l.release(agent, file, now)
		}
	}
	l.expire(until)
	t.Set("time", until)
	if l.lostUpdates > 0 {
		updates := " updates were"
		if l.lostUpdates == 1 {
			updates = " update was"
		}
		t.Note("Without a fencing check " + strconv.Itoa(l.lostUpdates) + updates +
			" lost: an expired lease stopped nobody from writing")
	} else {
		t.Note("No update was lost: every write that was taken built on the newest version of its file")
	}
}
