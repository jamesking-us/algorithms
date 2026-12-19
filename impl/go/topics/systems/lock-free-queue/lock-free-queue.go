// Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
// by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
// should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
// the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
// then move the tail), so any thread that finds the tail lagging moves it forward itself.
//
// The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
// cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//
// The threads are interleaved one shared-memory step at a time by a scripted schedule.
package lockfreequeue

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const opCol = 0 // the first column of the threads table: what the thread is doing

const (
	headCol    = 1 // the queue's steps
	tailCol    = 2
	nextCol    = 3
	casNextCol = 4
	casTailCol = 5
	casHeadCol = 6
)

var queueColumns = []string{"op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head"}

const (
	topCol     = 1 // the stack's steps, and their columns
	afterCol   = 2
	casTopCol  = 3
	versionCol = 4
)

var stackColumns = []string{"op", "top", "next", "CAS top", "version"}

const maxSteps = 400 // the scheduler stops here whatever happens

// op is one operation of a thread: its kind, and the value for an enqueue or a push.
type op struct {
	kind  string
	value int
}

// thread is one thread: its list of operations, where it is in the current one, and its local
// variables.
type thread struct {
	ops      []op
	at       int           // the operation it is on
	pc       int           // the column of its next step; -1 between operations
	node     *algoviz.Node // the node it is adding
	first    *algoviz.Node // its snapshot of head (queue) or top (stack)
	tail     *algoviz.Node
	next     *algoviz.Node
	version  int
	linked   bool  // an enqueue has linked its node and only has the tail left to move
	stale    bool  // a compare-and-swap failed: the snapshot is to be thrown away and read again
	failedAt int   // the column of that compare-and-swap
	shown    []int // the columns of its row that hold a snapshot or a result
}

func newThread(list algoviz.JSON) *thread {
	th := &thread{pc: -1, failedAt: -1}
	for _, o := range list.Items() {
		value := 0
		if o.Len() > 1 {
			value = o.At(1).Int()
		}
		th.ops = append(th.ops, op{o.At(0).Str(), value})
	}
	return th
}

func (th *thread) finished() bool {
	return th.at == len(th.ops)
}

// stepper is what the queue and the stack each do: start a thread's operation, and take its next step.
type stepper interface {
	begin(i int)
	step(i int)
}

// machine is what the queue and the stack share: the threads, their table, and the scheduler.
type machine struct {
	t       *algoviz.Tracer
	threads []*thread
	table   *algoviz.Grid
	label   []string // by node number
	results []int
	failed  int // compare-and-swaps that failed
	running int
}

func newMachine(columns []string, threadList algoviz.JSON, t *algoviz.Tracer) machine {
	m := machine{t: t, running: -1}
	var names []string
	for _, ops := range threadList.Items() {
		names = append(names, "T"+strconv.Itoa(len(m.threads)))
		m.threads = append(m.threads, newThread(ops))
	}
	m.table = t.Table("threads", names, columns)
	return m
}

func (m *machine) name(node *algoviz.Node) string {
	if node == nil {
		return "nil"
	}
	return m.label[node.ID()]
}

// show writes a snapshot or a result into thread i's row.
func (m *machine) show(i, column int, text string) {
	m.table.SetText(i, column, text)
	m.threads[i].shown = append(m.threads[i].shown, column)
}

// goTo moves thread i to its next step. A failed compare-and-swap stays marked until the row is wiped.
func (m *machine) goTo(i, column int) {
	th := m.threads[i]
	if th.pc >= 0 {
		if th.pc == th.failedAt {
			m.table.Mark(i, th.pc, "target")
		} else {
			m.table.Mark(i, th.pc, "idle")
		}
	}
	th.pc = column
	if column >= 0 {
		m.table.Mark(i, column, "active")
	}
}

// wipe forgets thread i's snapshot: it is about to read everything again.
func (m *machine) wipe(i int) {
	th := m.threads[i]
	for _, column := range th.shown {
		m.table.Clear(i, column)
	}
	if th.failedAt >= 0 {
		if th.failedAt == th.pc {
			m.table.Mark(i, th.failedAt, "active")
		} else {
			m.table.Mark(i, th.failedAt, "idle")
		}
	}
	th.shown = nil
	th.failedAt = -1
	th.stale = false
}

func (m *machine) fail(i, column int, why string) {
	m.show(i, column, "fail")
	m.threads[i].failedAt = column
	m.failed++
	m.t.Set("failed compare-and-swaps", m.failed)
	m.t.Note("T" + strconv.Itoa(i) + ": " + why)
}

// retry sends thread i back to its first step. Its row keeps the failed attempt until it runs again.
func (m *machine) retry(i, column int) {
	m.threads[i].stale = true
	m.goTo(i, column)
}

func (m *machine) finish(i int) {
	th := m.threads[i]
	th.at++
	m.goTo(i, -1)
	if th.finished() {
		m.table.Mark(i, opCol, "done")
	}
}

func (m *machine) allFinished() bool {
	for _, th := range m.threads {
		if !th.finished() {
			return false
		}
	}
	return true
}

// simulate runs the scripted steps, then lets the threads take turns until every operation is done.
func (m *machine) simulate(schedule string, s stepper) {
	steps := 0
	turn := 0
	for steps < maxSteps && !m.allFinished() {
		var i int
		if steps < len(schedule) {
			i = int(schedule[steps] - '0')
		} else {
			i = turn % len(m.threads)
			turn++
		}
		steps++
		if i >= len(m.threads) || m.threads[i].finished() {
			continue
		}
		if i != m.running {
			m.running = i
			m.t.Set("running", "T"+strconv.Itoa(i))
		}
		if m.threads[i].pc < 0 {
			m.wipe(i)
			s.begin(i)
		} else if m.threads[i].stale {
			m.wipe(i)
		}
		s.step(i)
	}
}

type michaelScottQueue struct {
	machine
	nodes *algoviz.Nodes
	taken *algoviz.List[int]
	head  *algoviz.Node
	tail  *algoviz.Node
}

func newMichaelScottQueue(initial []int, threadList algoviz.JSON, t *algoviz.Tracer) *michaelScottQueue {
	q := &michaelScottQueue{machine: newMachine(queueColumns, threadList, t)}
	q.nodes = t.Nodes("queue", "list")
	q.taken = t.List("dequeued")
	q.head = q.create(0, "D") // the dummy node: the first value is in the node after head
	q.head.Mark("visited")
	q.tail = q.head
	for _, value := range initial {
		node := q.create(value, strconv.Itoa(value))
		q.tail.SetNext(node)
		q.tail = node
	}
	q.nodes.Pointer("head", q.head)
	q.nodes.Pointer("tail", q.tail)
	return q
}

func (q *michaelScottQueue) create(value int, text string) *algoviz.Node {
	node := q.nodes.Create(value, text)
	q.label = append(q.label, text)
	return node
}

func (q *michaelScottQueue) begin(i int) {
	th := q.threads[i]
	o := th.ops[th.at]
	q.table.SetText(i, opCol, o.kind)
	th.linked = false
	if o.kind == "enq" {
		th.node = q.create(o.value, strconv.Itoa(o.value)) // private until it is linked
		q.goTo(i, tailCol)
	} else {
		q.goTo(i, headCol)
	}
}

// step lets thread i take its next step: one read or one compare-and-swap of shared memory.
func (q *michaelScottQueue) step(i int) {
	th := q.threads[i]
	enqueue := th.ops[th.at].kind == "enq"
	who := "T" + strconv.Itoa(i)
	switch th.pc {
	case headCol:
		th.first = q.head
		q.show(i, headCol, q.name(th.first))
		q.goTo(i, tailCol)
	case tailCol:
		th.tail = q.tail
		q.show(i, tailCol, q.name(th.tail))
		q.goTo(i, nextCol)
	case nextCol:
		if enqueue {
			th.next = th.tail.Next()
		} else {
			th.next = th.first.Next()
		}
		q.show(i, nextCol, q.name(th.next))
		if enqueue {
			if th.next == nil {
				q.goTo(i, casNextCol)
			} else {
				q.t.Note(who + ": a node already follows the tail it read, so the tail is lagging. Help it forward first")
				q.goTo(i, casTailCol)
			}
		} else if th.first != th.tail {
			q.goTo(i, casHeadCol)
		} else if th.next == nil {
			q.t.Note(who + ": head and tail are the same node and nothing follows it: the queue is empty")
			q.finish(i)
		} else {
			q.t.Note(who + ": head and tail are the same node, yet a node follows it: the tail is lagging. " +
				"Help it forward first")
			q.goTo(i, casTailCol)
		}
	case casNextCol:
		// Link the new node after the tail this thread read, if nothing follows it yet.
		if th.tail.Next() == nil {
			th.tail.SetNext(th.node)
			q.show(i, casNextCol, "ok")
			th.linked = true
			q.goTo(i, casTailCol)
		} else {
			q.fail(i, casNextCol, q.name(th.tail)+
				".next is no longer nil: another thread linked its node first. Read again")
			q.retry(i, tailCol)
		}
	case casTailCol:
		// Move the shared tail on, if it is still the node this thread read.
		target := th.next
		if th.linked {
			target = th.node
		}
		if q.tail == th.tail {
			q.tail = target
			q.nodes.Pointer("tail", target)
			q.show(i, casTailCol, "ok")
		} else if th.linked {
			q.fail(i, casTailCol, "the tail has moved already: another thread helped. Nothing is left to do")
		} else {
			q.fail(i, casTailCol, "the tail has moved already. Read again")
		}
		if th.linked {
			q.finish(i)
		} else if enqueue {
			q.retry(i, tailCol)
		} else {
			q.retry(i, headCol)
		}
	default:
		// casHeadCol: move the shared head on, if it is still the node this thread read.
		if q.head == th.first {
			old := q.head
			q.head = th.next
			q.nodes.Pointer("head", q.head)
			value := q.head.Value()
			q.head.Mark("visited") // the node whose value was taken is the new dummy
			q.nodes.Free(old)
			q.taken.Append(value)
			q.results = append(q.results, value)
			q.show(i, casHeadCol, "ok")
			q.finish(i)
		} else {
			q.fail(i, casHeadCol, "the head has moved: another thread took that value. Read again")
			q.retry(i, headCol)
		}
	}
}

// contents returns the values in the queue, front first, untraced.
func (q *michaelScottQueue) contents() []int {
	var values []int
	for node := q.head.Next(); node != nil; node = node.Next() {
		values = append(values, node.Peek())
	}
	return values
}

// treiberStack is a lock-free stack whose popped nodes go to a free list and are handed out again,
// oldest first.
type treiberStack struct {
	machine
	versioned bool
	nodes     *algoviz.Nodes
	taken     *algoviz.List[int]
	value     []int // by node number
	free      []*algoviz.Node
	top       *algoviz.Node
	changes   int // successful compare-and-swaps of top: the version counter, when one is used
}

func newTreiberStack(initial []int, threadList algoviz.JSON, versioned bool, t *algoviz.Tracer) *treiberStack {
	columns := stackColumns
	if !versioned {
		columns = stackColumns[:4]
	}
	s := &treiberStack{machine: newMachine(columns, threadList, t), versioned: versioned}
	s.nodes = t.Nodes("stack", "list")
	s.taken = t.List("popped")
	var below *algoviz.Node
	for _, v := range initial { // the top of the stack comes first
		node := s.allocate(v)
		if below == nil {
			s.top = node
		} else {
			below.SetNext(node)
		}
		below = node
	}
	s.nodes.Pointer("top", s.top)
	if versioned {
		t.Set("version", 0)
	}
	return s
}

// allocate returns a node for the value: the one freed longest ago, or a new one if none is free.
func (s *treiberStack) allocate(v int) *algoviz.Node {
	var node *algoviz.Node
	if len(s.free) > 0 {
		node = s.free[0]
		s.free = slices.Delete(s.free, 0, 1)
		node.Mark("idle")
		s.value[node.ID()] = v
	} else {
		text := string(rune('A' + len(s.label)))
		node = s.nodes.Create(v, text)
		s.label = append(s.label, text)
		s.value = append(s.value, v)
	}
	node.Note(strconv.Itoa(v))
	return node
}

func (s *treiberStack) begin(i int) {
	th := s.threads[i]
	s.table.SetText(i, opCol, th.ops[th.at].kind)
	th.node = nil
	s.goTo(i, topCol)
}

// step lets thread i take its next step: one read or one compare-and-swap of shared memory.
func (s *treiberStack) step(i int) {
	th := s.threads[i]
	o := th.ops[th.at]
	push := o.kind == "push"
	who := "T" + strconv.Itoa(i)
	switch th.pc {
	case topCol:
		if push && th.node == nil {
			th.node = s.allocate(o.value)
		}
		th.first = s.top
		th.version = s.changes
		s.show(i, topCol, s.name(th.first))
		if s.versioned {
			s.show(i, versionCol, strconv.Itoa(th.version))
		}
		if push {
			th.node.SetNext(th.first) // its own node, not yet shared
			s.goTo(i, casTopCol)
		} else if th.first == nil {
			s.t.Note(who + ": top is nil: the stack is empty")
			s.finish(i)
		} else {
			s.goTo(i, afterCol)
		}
	case afterCol:
		th.next = th.first.Next()
		s.show(i, afterCol, s.name(th.next))
		s.goTo(i, casTopCol)
	default:
		// casTopCol: change the shared top, if it is still the node (and the version) this thread read.
		sameNode := s.top == th.first
		if sameNode && (th.version == s.changes || !s.versioned) {
			if th.version != s.changes {
				s.t.Note(who + ": top is " + s.name(s.top) + ", as it was when " + who +
					" read it, so the compare-and-swap succeeds. But top changed " + strconv.Itoa(s.changes-th.version) +
					" times in between: this is not the " + s.name(s.top) + " that " + who + " saw")
			}
			if push {
				s.top = th.node
			} else {
				s.top = th.next
				s.taken.Append(s.value[th.first.ID()])
				s.results = append(s.results, s.value[th.first.ID()])
				s.free = append(s.free, th.first)
				th.first.Mark("frontier")
			}
			s.changes++
			s.nodes.Pointer("top", s.top)
			if s.versioned {
				s.t.Set("version", s.changes)
			}
			s.show(i, casTopCol, "ok")
			s.finish(i)
		} else {
			if sameNode {
				s.fail(i, casTopCol, "top is "+s.name(s.top)+" again, but the version is "+strconv.Itoa(s.changes)+
					", not "+strconv.Itoa(th.version)+": the stack changed in between. Read again")
			} else {
				s.fail(i, casTopCol, "top has changed. Read again")
			}
			s.retry(i, topCol)
		}
	}
}

// contents returns the values on the stack, top first, untraced. It follows at most as many links
// as there are nodes.
func (s *treiberStack) contents() []int {
	var values []int
	node := s.top
	for node != nil && len(values) < len(s.label) {
		values = append(values, s.value[node.ID()])
		node = node.Next()
	}
	return values
}

// corrupt tells whether free memory is linked into the stack.
func (s *treiberStack) corrupt() bool {
	node := s.top
	for k := 0; k < len(s.label)+1; k++ {
		if node == nil {
			return false
		}
		if slices.Contains(s.free, node) {
			return true
		}
		node = node.Next()
	}
	return true // more links than nodes: the stack goes round in a circle
}

func joined(values []int) string {
	var words []string
	for _, v := range values {
		words = append(words, strconv.Itoa(v))
	}
	return strings.Join(words, " ")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Next step")
	t.Legend("target", "Failed compare-and-swap")
	t.Legend("done", "Thread finished")
	initial := input.Get("initial").Ints()
	if input.Get("structure").Str() == "queue" {
		t.Legend("visited", "Dummy node")
		queue := newMichaelScottQueue(initial, input.Get("threads"), t)
		queue.simulate(input.Get("schedule").Str(), queue)
		t.Set("left in the queue", joined(queue.contents()))
	} else {
		t.Legend("frontier", "Free memory")
		stack := newTreiberStack(initial, input.Get("threads"), input.Get("versioned").Bool(), t)
		stack.simulate(input.Get("schedule").Str(), stack)
		t.Set("left on the stack", joined(stack.contents()))
		if stack.corrupt() {
			t.Note("The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time")
		}
	}
}
