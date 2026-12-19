// Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
// with no lock and no server deciding the order. Every character has an identity that never changes, made
// of a counter and the replica that typed it. An insertion names the character it goes after, and a
// deletion names the character it removes, which stays in the list as a tombstone so that later operations
// can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
// the same text.
package textcrdt

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const sites = 4         // an identity is counter * sites + site, so identities compare by counter, then by site
const siteNames = "sAB" // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
const startID = 0       // the identity of the marker before the first character

// idName is an identity as it is shown: the site and the counter, such as A5.
func idName(identity int) string {
	return siteNames[identity%sites:identity%sites+1] + strconv.Itoa(identity/sites)
}

type operation struct {
	insert    bool // an insertion or a deletion
	identity  int  // of the new character (0 for a deletion)
	reference int  // the character to insert after, or the character to delete
	letter    byte
	number    int // its row in the table of operations, once it has one
}

func (o *operation) describe() string {
	if o.insert {
		return idName(o.identity) + ": put " + string(o.letter) + " after " + idName(o.reference)
	}
	return "delete " + idName(o.reference)
}

type replica struct {
	site    int
	clock   int   // the largest counter this replica has seen
	ids     []int // the identity of every element, in text order
	chars   []byte
	deleted []bool
	waiting []*operation // arrived before the character they refer to
	nodes   *algoviz.Nodes
	picture []*algoviz.Node
}

func newReplica(site int, start string, t *algoviz.Tracer) *replica {
	r := &replica{site: site, clock: len(start)}
	r.ids = append(r.ids, startID) // element 0 is the start marker
	r.chars = append(r.chars, '^')
	r.deleted = append(r.deleted, false)
	r.nodes = t.Nodes("replica "+siteNames[site:site+1], "list")
	r.picture = append(r.picture, r.nodes.Create(0, "^"))
	for k := 0; k < len(start); k++ {
		r.place(k+1, (k+1)*sites, start[k])
	}
	return r
}

// text is what a reader of this replica sees: the characters that are not deleted.
func (r *replica) text() string {
	var sb strings.Builder
	for k := 1; k < len(r.ids); k++ {
		if !r.deleted[k] {
			sb.WriteByte(r.chars[k])
		}
	}
	return sb.String()
}

// find is where the element with this identity is, or -1 if it has not arrived here.
func (r *replica) find(identity int) int {
	for k := 0; k < len(r.ids); k++ {
		if r.ids[k] == identity {
			return k
		}
	}
	return -1
}

// visible is the element that is visible character number `position`, counting from 1; 0 is the start
// marker.
func (r *replica) visible(position int) int {
	k := 0
	seen := 0
	for seen < position {
		k++
		if !r.deleted[k] {
			seen++
		}
	}
	return k
}

// place puts a new element at index `at` of the list.
func (r *replica) place(at, identity int, letter byte) {
	node := r.nodes.Create(identity/sites, string(letter))
	node.Note(idName(identity))
	if at < len(r.picture) {
		node.SetNext(r.picture[at])
	}
	r.picture[at-1].SetNext(node)
	r.ids = slices.Insert(r.ids, at, identity)
	r.chars = slices.Insert(r.chars, at, letter)
	r.deleted = slices.Insert(r.deleted, at, false)
	r.picture = slices.Insert(r.picture, at, node)
}

// typeAt: the user of this replica types a character after visible character `position` (0: at the
// start).
func (r *replica) typeAt(position int, letter byte) *operation {
	r.clock++
	op := &operation{true, r.clock*sites + r.site, r.ids[r.visible(position)], letter, -1}
	r.apply(op)
	return op
}

// erase: the user of this replica deletes visible character number `position`, counting from 1.
func (r *replica) erase(position int) *operation {
	op := &operation{false, 0, r.ids[r.visible(position)], ' ', -1}
	r.apply(op)
	return op
}

// apply applies an operation, local or from another replica. Return false, changing nothing, if the
// character it refers to has not arrived here yet.
func (r *replica) apply(op *operation) bool {
	at := r.find(op.reference)
	if at < 0 {
		return false
	}
	if !op.insert {
		r.deleted[at] = true
		r.picture[at].Mark("rejected") // a tombstone: hidden from readers, kept as an anchor
		return true
	}
	r.clock = max(r.clock, op.identity/sites)
	at++
	// Others may have inserted after the same character. The larger identity goes first, on every
	// replica, so skip the elements here that outrank the new one.
	for at < len(r.ids) && r.ids[at] > op.identity {
		at++
	}
	r.place(at, op.identity, op.letter)
	r.picture[at].Mark("done")
	return true
}

// receive takes an operation from the network. Return the operations that could now be applied: this
// one and any that were waiting for it, or none if it has to wait itself.
func (r *replica) receive(op *operation) []*operation {
	applied := []*operation{}
	if !r.apply(op) {
		r.waiting = append(r.waiting, op)
		return applied
	}
	applied = append(applied, op)
	progress := true
	for progress {
		progress = false
		for k := 0; k < len(r.waiting); k++ {
			if r.apply(r.waiting[k]) {
				applied = append(applied, r.waiting[k])
				r.waiting = slices.Delete(r.waiting, k, k+1)
				progress = true
				break
			}
		}
	}
	return applied
}

// session is two replicas, the operations they have made, and a table of where each operation has got to.
type session struct {
	t          *algoviz.Tracer
	replicas   [2]*replica
	operations []*operation
	delivered  [][2]bool // whether each replica has been sent each operation
	table      *algoviz.Grid
}

func newSession(start string, t *algoviz.Tracer) *session {
	s := &session{t: t}
	s.replicas[0] = newReplica(1, start, t)
	s.replicas[1] = newReplica(2, start, t)
	s.table = t.Table("operations", []string{}, []string{"at A", "at B"})
	s.showText()
	return s
}

func (s *session) showText() {
	for _, r := range s.replicas {
		s.t.Set(siteNames[r.site:r.site+1]+" reads", r.text())
	}
}

// made records an operation that replica `by` has just made and applied to itself.
func (s *session) made(op *operation, by int) {
	row := s.table.AddRow(op.describe())
	op.number = row
	s.operations = append(s.operations, op)
	s.delivered = append(s.delivered, [2]bool{by == 0, by == 1})
	s.table.SetText(row, by, "made")
	s.table.Mark(row, by, "done")
	s.table.SetText(row, 1-by, "...")
	s.table.Mark(row, 1-by, "frontier")
	s.showText()
}

// deliver: the network hands operation `number` to replica `to`.
func (s *session) deliver(number, to int) {
	if s.delivered[number][to] {
		return
	}
	s.delivered[number][to] = true
	applied := s.replicas[to].receive(s.operations[number])
	if len(applied) == 0 {
		s.table.SetText(number, to, "wait")
		s.table.Mark(number, to, "visited")
		s.t.Note("Replica " + siteNames[to+1:to+2] + " has not yet seen " + idName(s.operations[number].reference) +
			", which this operation refers to: it is set aside until that character arrives")
	}
	for _, op := range applied {
		s.table.SetText(op.number, to, "ok")
		s.table.Mark(op.number, to, "done")
	}
	s.showText()
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Deleted: a tombstone")
	t.Legend("done", "Applied")
	t.Legend("frontier", "On its way")
	t.Legend("visited", "Waiting for its anchor")
	s := newSession(input.Get("start").Str(), t)
	for _, step := range input.Get("steps").Items() {
		action := step.Get("do").Str()
		if action == "deliver" {
			to := 1
			if step.Get("to").Str() == "A" {
				to = 0
			}
			s.deliver(step.Get("operation").Int()-1, to)
			continue
		}
		by := 1
		if step.Get("at").Str() == "A" {
			by = 0
		}
		position := step.Get("position").Int()
		if action == "insert" {
			typed := s.replicas[by].typeAt(position, step.Get("char").Str()[0])
			s.made(typed, by)
		} else {
			erased := s.replicas[by].erase(position)
			s.made(erased, by)
		}
	}
	for number := 0; number < len(s.operations); number++ { // whatever is on its way arrives in the end
		for to := 0; to < 2; to++ {
			s.deliver(number, to)
		}
	}
	a := s.replicas[0].text()
	b := s.replicas[1].text()
	if a != b {
		t.Note("The replicas disagree: A reads " + a + " and B reads " + b)
	} else if input.Has("meant") && a != input.Get("meant").Str() {
		t.Note("Both replicas read " + a + ". They agree, but each author meant " + input.Get("meant").Str() +
			": the same text everywhere is all that is promised, not the text anyone wanted")
	} else {
		t.Note("Both replicas read " + a + ": the same operations, applied in different orders, gave the same text")
	}
}
