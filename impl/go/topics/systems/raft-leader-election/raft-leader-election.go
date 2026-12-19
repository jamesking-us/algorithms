// Raft leader election: servers count time in terms. A follower that hears nothing from a leader
// for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
// others for their votes. Each server votes at most once per term, so at most one candidate can win
// a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
// splits, the candidates time out again, at different random moments, and the next term decides.
package raftleaderelection

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	follower = iota
	candidate
	leader
	down
)

const (
	votedForCol = 0 // the columns of the servers table
	votesCol    = 1
	timeoutCol  = 2
)

const (
	request = iota // kinds of message
	vote
	heartbeatMsg
)

type message struct {
	kind, sender, receiver, term int
	granted                      bool
	arrives                      int
}

// crash takes a server down at tick down and brings it back at tick up.
type crash struct {
	server, down, up int
}

type raft struct {
	g             *algoviz.Graph
	t             *algoviz.Tracer
	prng          *algoviz.Prng
	timeout       int // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
	spread        int
	heartbeat     int // ticks between a leader's heartbeats
	delay         int // a message takes 1 .. delay ticks
	n             int
	now           int
	term          []int
	role          []int
	votedFor      []int
	votes         []int
	deadline      []int // when the election timer fires
	nextHeartbeat []int
	inFlight      []message // in the order they were sent
	servers       *algoviz.Grid
}

func newRaft(g *algoviz.Graph, t *algoviz.Tracer, prng *algoviz.Prng, timeout, spread, heartbeat, delay int) *raft {
	n := g.Size()
	r := &raft{g: g, t: t, prng: prng, timeout: timeout, spread: spread, heartbeat: heartbeat, delay: delay, n: n,
		term: make([]int, n), role: make([]int, n), votedFor: make([]int, n), votes: make([]int, n),
		deadline: make([]int, n), nextHeartbeat: make([]int, n)}
	for i := range r.votedFor {
		r.votedFor[i] = -1
	}
	var labels []string
	for i := 0; i < n; i++ {
		labels = append(labels, g.Label(i))
	}
	r.servers = t.Table("servers", labels, []string{"voted for", "votes", "timeout"})
	for i := 0; i < n; i++ {
		g.SetValue(i, 0) // every server starts in term 0
		r.resetTimer(i)
	}
	return r
}

// resetTimer waits a fresh random time before suspecting the leader is gone.
func (r *raft) resetTimer(i int) {
	r.deadline[i] = r.now + r.timeout + r.prng.NextInt(r.spread)
	r.servers.Set(i, timeoutCol, r.deadline[i])
}

func (r *raft) send(kind, sender, receiver int, granted bool) {
	arrives := r.now + 1 + r.prng.NextInt(r.delay)
	r.inFlight = append(r.inFlight, message{kind, sender, receiver, r.term[sender], granted, arrives})
}

// forgetVote is called when server i is in a new term and has not voted in it.
func (r *raft) forgetVote(i int) {
	v := r.votedFor[i]
	if v == -1 {
		return
	}
	if v != i && r.votedFor[v] != i {
		r.g.MarkEdge(i, v, "idle")
	}
	r.votedFor[i] = -1
	r.servers.Clear(i, votedForCol)
}

// adoptTerm is called when a message carries a newer term: adopt it and become a follower.
func (r *raft) adoptTerm(i, newTerm int) {
	r.term[i] = newTerm
	r.g.SetValue(i, float64(newTerm))
	r.forgetVote(i)
	if r.role[i] != follower {
		if r.role[i] == leader {
			r.resetTimer(i)
		}
		r.role[i] = follower
		r.g.MarkNode(i, "idle")
		r.servers.Clear(i, votesCol)
	}
}

func (r *raft) startElection(i int) {
	r.term[i]++
	r.g.SetValue(i, float64(r.term[i]))
	r.forgetVote(i)
	r.role[i] = candidate
	r.g.MarkNode(i, "frontier")
	r.votedFor[i] = i // a candidate votes for itself
	r.servers.Set(i, votedForCol, i+1)
	r.votes[i] = 1
	r.servers.Set(i, votesCol, 1)
	r.resetTimer(i)
	for j := 0; j < r.n; j++ {
		if j != i {
			r.send(request, i, j, false)
		}
	}
}

func (r *raft) becomeLeader(i int) {
	r.role[i] = leader
	r.g.MarkNode(i, "done")
	r.servers.Clear(i, timeoutCol) // a leader does not wait for anyone
	r.t.Note(r.g.Label(i) + " has " + strconv.Itoa(r.votes[i]) + " of " + strconv.Itoa(r.n) + " votes: leader of term " +
		strconv.Itoa(r.term[i]))
	r.nextHeartbeat[i] = r.now
}

func (r *raft) deliver(m message) {
	rc := m.receiver
	if r.role[rc] == down {
		return // lost: nobody is listening
	}
	r.g.Inspect(m.sender, rc)
	if m.term > r.term[rc] {
		r.adoptTerm(rc, m.term)
	}
	switch {
	case m.kind == request:
		granted := m.term == r.term[rc] && (r.votedFor[rc] == -1 || r.votedFor[rc] == m.sender)
		if granted {
			r.votedFor[rc] = m.sender
			r.servers.Set(rc, votedForCol, m.sender+1)
			r.g.MarkEdge(rc, m.sender, "tree")
			r.resetTimer(rc)
		}
		r.send(vote, rc, m.sender, granted)
	case m.kind == vote:
		if r.role[rc] == candidate && m.term == r.term[rc] && m.granted {
			r.votes[rc]++
			r.servers.Set(rc, votesCol, r.votes[rc])
			if 2*r.votes[rc] > r.n {
				r.becomeLeader(rc)
			}
		}
	case m.term == r.term[rc]: // a heartbeat from the leader of this term
		if r.role[rc] == candidate {
			r.role[rc] = follower // someone else won
			r.g.MarkNode(rc, "idle")
			r.servers.Clear(rc, votesCol)
		}
		r.resetTimer(rc)
	}
}

// busy tells whether there is anything to see at this tick: a message arriving, a timer firing,
// a crash.
func (r *raft) busy(crashes []crash) bool {
	for _, m := range r.inFlight {
		if m.arrives == r.now {
			return true
		}
	}
	for i := 0; i < r.n; i++ {
		if (r.role[i] == follower || r.role[i] == candidate) && r.deadline[i] == r.now {
			return true
		}
	}
	for _, c := range crashes {
		if c.down == r.now || c.up == r.now {
			return true
		}
	}
	return false
}

// tick runs one unit of time: crashes and restarts, then messages that arrive, then timers that
// fire, then heartbeats that are due.
func (r *raft) tick(crashes []crash) {
	r.now++
	if r.busy(crashes) {
		r.t.Set("time", r.now)
	}
	for _, c := range crashes {
		server := c.server
		if c.down == r.now {
			r.role[server] = down
			r.g.MarkNode(server, "rejected")
			r.servers.Clear(server, votesCol)
			r.servers.Clear(server, timeoutCol)
			r.t.Note(r.g.Label(server) + " crashes")
		} else if c.up == r.now {
			r.role[server] = follower // it remembers its term and its vote, nothing else
			r.g.MarkNode(server, "idle")
			r.resetTimer(server)
			r.t.Note(r.g.Label(server) + " restarts as a follower in term " + strconv.Itoa(r.term[server]))
		}
	}
	var arriving, later []message
	for _, m := range r.inFlight {
		if m.arrives == r.now {
			arriving = append(arriving, m)
		} else {
			later = append(later, m)
		}
	}
	r.inFlight = later
	for _, m := range arriving {
		r.deliver(m)
	}
	var standing, retrying []string
	for i := 0; i < r.n; i++ {
		if r.role[i] == follower && r.deadline[i] == r.now {
			standing = append(standing, r.g.Label(i))
		}
		if r.role[i] == candidate && r.deadline[i] == r.now {
			retrying = append(retrying, r.g.Label(i))
		}
	}
	if len(standing) == 1 {
		r.t.Note(standing[0] + " hears from no leader before its timeout and stands for election")
	} else if len(standing) > 0 {
		r.t.Note(strings.Join(standing, ", ") + " hear from no leader before their timeouts and stand for election")
	}
	if len(retrying) > 0 {
		r.t.Note("Split vote: " + strings.Join(retrying, ", ") + " won no majority in time and stand again in a new term")
	}
	for i := 0; i < r.n; i++ {
		if (r.role[i] == follower || r.role[i] == candidate) && r.deadline[i] == r.now {
			r.startElection(i)
		}
	}
	for i := 0; i < r.n; i++ {
		if r.role[i] == leader && r.nextHeartbeat[i] == r.now {
			for j := 0; j < r.n; j++ {
				if j != i {
					r.send(heartbeatMsg, i, j, false)
				}
			}
			r.nextHeartbeat[i] = r.now + r.heartbeat
		}
	}
}

// elect runs the cluster for the given number of ticks and returns it.
func elect(g *algoviz.Graph, t *algoviz.Tracer, seed uint64, timeout, spread, heartbeat, delay, ticks int,
	crashes []crash) *raft {
	r := newRaft(g, t, algoviz.NewPrng(seed), timeout, spread, heartbeat, delay)
	for k := 0; k < ticks; k++ {
		r.tick(crashes)
	}
	return r
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Candidate")
	t.Legend("done", "Leader")
	t.Legend("rejected", "Down")
	t.Legend("tree", "Vote")
	g := t.Graph("cluster", input.Get("graph"))
	var crashes []crash
	for _, c := range input.Get("crashes").Items() {
		crashes = append(crashes, crash{c.At(0).Int(), c.At(1).Int(), c.At(2).Int()})
	}
	elect(g, t, uint64(input.Get("seed").Int()), input.Get("timeout").Int(), input.Get("spread").Int(),
		input.Get("heartbeat").Int(), input.Get("delay").Int(), input.Get("ticks").Int(), crashes)
}
