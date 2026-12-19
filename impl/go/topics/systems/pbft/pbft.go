// Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
// f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
// Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
// 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
// request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
// different requests at the same number. If the request is not executed in time, the replicas move to the
// next view with the next primary (a view change, simplified here).
package pbft

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// The columns of the log.
const (
	prePrepareCol  = 0
	prepareACol    = 1
	prepareBCol    = 2
	commitACol     = 3
	commitBCol     = 4
	executedCol    = 5
	viewChangesCol = 6
)

var digests = []string{"a", "b"} // the two client requests waiting; a came first

const none = "-"

type replicas struct {
	g           *algoviz.Graph
	t           *algoviz.Tracer
	f           int
	n           int
	tells       [][]string // nil for an honest replica, else what faulty i sends each replica
	log         *algoviz.Grid
	prePrepared []string
	prepares    [][2]int
	commits     [][2]int
	prepared    []string
	executed    []string
	labelled    [][2]int // links that carry a message label
}

func newReplicas(g *algoviz.Graph, t *algoviz.Tracer, f int, tells [][]string) *replicas {
	n := len(tells)
	r := &replicas{g: g, t: t, f: f, n: n, tells: tells, prePrepared: make([]string, n), prepares: make([][2]int, n),
		commits: make([][2]int, n), prepared: make([]string, n), executed: make([]string, n)}
	var rows []string
	for i := 0; i < n; i++ {
		rows = append(rows, g.Label(i))
	}
	r.log = t.Table("log", rows,
		[]string{"pre-prepare", "prepare a", "prepare b", "commit a", "commit b", "executed", "view changes"})
	for i := 0; i < n; i++ {
		r.prePrepared[i] = none
		r.prepared[i] = none
		r.executed[i] = none
	}
	for i := 0; i < n; i++ {
		if r.faulty(i) {
			g.MarkNode(i, "pivot")
		}
	}
	return r
}

func (r *replicas) faulty(i int) bool {
	return r.tells[i] != nil
}

func (r *replicas) send(i, j int, text string) {
	r.g.LabelEdge(i, j, text)
	for _, link := range r.labelled {
		if (link[0] == i && link[1] == j) || (link[0] == j && link[1] == i) {
			return
		}
	}
	r.labelled = append(r.labelled, [2]int{i, j})
}

func (r *replicas) clearLinks() {
	for _, link := range r.labelled {
		r.g.ClearEdgeLabel(link[0], link[1])
	}
	r.labelled = nil
}

// count lets replica j log one more message for the digest; it returns how many it now has.
func (r *replicas) count(counts [][2]int, column, j int, digest string) int {
	d := slices.Index(digests, digest)
	counts[j][d]++
	r.log.Set(j, column+d, counts[j][d])
	return counts[j][d]
}

// multicast lets replica i send a prepare or commit to every other replica: an honest one sends the
// same digest to all and logs its own, a faulty one sends whatever its script says.
func (r *replicas) multicast(i int, kind, digest string, counts [][2]int, column int) {
	if !r.faulty(i) {
		r.count(counts, column, i, digest)
	}
	for j := 0; j < r.n; j++ {
		if j == i {
			continue
		}
		said := digest
		if r.faulty(i) {
			said = r.tells[i][j]
		}
		if said == none {
			continue
		}
		r.send(i, j, kind+" "+said)
		if !r.faulty(j) {
			r.count(counts, column, j, said)
		}
	}
}

// runView runs pre-prepare, prepare and commit in one view, for sequence number 1.
func (r *replicas) runView(view int, request string) {
	primary := view % r.n
	r.t.Set("view", view)
	r.t.Set("primary", r.g.Label(primary))
	if !r.faulty(primary) {
		r.g.MarkNode(primary, "active")
	}
	// Pre-prepare: the primary proposes a request for sequence number 1.
	r.clearLinks()
	if !r.faulty(primary) {
		r.prePrepared[primary] = request
		r.log.SetText(primary, prePrepareCol, request)
	}
	for j := 0; j < r.n; j++ {
		if j == primary {
			continue
		}
		said := request
		if r.faulty(primary) {
			said = r.tells[primary][j]
		}
		if said == none {
			continue
		}
		r.send(primary, j, "pre-prepare "+said)
		if !r.faulty(j) {
			r.prePrepared[j] = said
			r.log.SetText(j, prePrepareCol, said)
		}
	}
	// Prepare: every backup that has a pre-prepare tells all the others.
	r.clearLinks()
	for i := 0; i < r.n; i++ {
		if i == primary {
			continue
		}
		if r.faulty(i) || r.prePrepared[i] != none {
			r.multicast(i, "prepare", r.prePrepared[i], r.prepares, prepareACol)
		}
	}
	for j := 0; j < r.n; j++ {
		digest := r.prePrepared[j]
		if !r.faulty(j) && digest != none && r.prepares[j][slices.Index(digests, digest)] >= 2*r.f {
			r.prepared[j] = digest
			r.g.MarkNode(j, "frontier")
		}
	}
	r.summarise(r.prepared, "prepared", "the pre-prepare and 2f = "+strconv.Itoa(2*r.f)+" matching prepares")
	// Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
	r.clearLinks()
	for i := 0; i < r.n; i++ {
		if r.faulty(i) || r.prepared[i] != none {
			r.multicast(i, "commit", r.prepared[i], r.commits, commitACol)
		}
	}
	for j := 0; j < r.n; j++ {
		digest := r.prepared[j]
		if !r.faulty(j) && digest != none && r.executed[j] == none &&
			r.commits[j][slices.Index(digests, digest)] >= 2*r.f+1 {
			r.executed[j] = digest
			r.log.SetText(j, executedCol, digest)
			r.g.MarkNode(j, "done")
		}
	}
	r.summarise(r.executed, "executed", "2f + 1 = "+strconv.Itoa(2*r.f+1)+" matching commits")
}

// summarise says which honest replicas reached a step, and with which request.
func (r *replicas) summarise(outcome []string, verb, needs string) {
	said := false
	for _, digest := range digests {
		var names []string
		for j := 0; j < r.n; j++ {
			if !r.faulty(j) && outcome[j] == digest {
				names = append(names, r.g.Label(j))
			}
		}
		if len(names) > 0 {
			has := "each has "
			if len(names) == 1 {
				has = "it has "
			}
			r.t.Note(strings.Join(names, ", ") + " " + verb + " " + digest + ": " + has + needs)
			said = true
		}
	}
	if !said {
		r.t.Note("No honest replica has " + needs + " for one request: none has " + verb + " anything")
	}
}

// reply lets every replica that executed reply to the client, which accepts a result once f + 1
// replies match. It returns the result, or "-".
func (r *replicas) reply() string {
	var votes [2]int
	result := none
	for i := 0; i < r.n; i++ {
		if r.faulty(i) || r.executed[i] == none {
			continue
		}
		d := slices.Index(digests, r.executed[i])
		votes[d]++
		r.t.Set("replies", "a: "+strconv.Itoa(votes[0])+", b: "+strconv.Itoa(votes[1]))
		if votes[d] == r.f+1 && result == none {
			result = r.executed[i]
			r.t.Set("client accepts", result)
		}
	}
	return result
}

// viewChange lets the honest replicas that have not executed ask the next primary to take over.
// With 2f + 1 such messages it starts the next view and re-proposes a request any of them had
// prepared, or else the oldest waiting request. It returns that request, or "-" if the view change
// stalls.
func (r *replicas) viewChange(view int) string {
	r.clearLinks()
	primary := (view + 1) % r.n
	votes := 0
	carried := none
	for i := 0; i < r.n; i++ {
		if r.faulty(i) || r.executed[i] != none {
			continue
		}
		if i != primary {
			r.send(i, primary, "view-change "+strconv.Itoa(view+1))
		}
		if carried == none {
			carried = r.prepared[i]
		}
		if !r.faulty(primary) {
			votes++
			r.log.Set(primary, viewChangesCol, votes)
		}
	}
	if r.faulty(primary) {
		r.t.Note(r.g.Label(primary) + ", the next primary, is faulty and ignores the view change: it stalls")
		return none
	}
	if votes < 2*r.f+1 {
		r.t.Note("Only " + strconv.Itoa(votes) + " view-change messages reach " + r.g.Label(primary) +
			", fewer than 2f + 1 = " + strconv.Itoa(2*r.f+1) + ": the view change stalls")
		return none
	}
	request := digests[0]
	if carried != none {
		request = carried
	}
	r.t.Note(r.g.Label(primary) + " has 2f + 1 = " + strconv.Itoa(2*r.f+1) +
		" view-change messages: it becomes primary of view " + strconv.Itoa(view+1) + " and proposes " + request + " again")
	// Everything logged in the old view is dropped; the new view starts clean.
	for j := 0; j < r.n; j++ {
		if r.faulty(j) {
			continue
		}
		for _, column := range []int{prePrepareCol, prepareACol, prepareBCol, commitACol, commitBCol} {
			r.log.Clear(j, column)
		}
		r.prePrepared[j] = none
		r.prepares[j] = [2]int{}
		r.commits[j] = [2]int{}
		r.prepared[j] = none
		if r.executed[j] == none {
			r.g.MarkNode(j, "idle")
		}
	}
	return request
}

// order orders one request. It returns what each replica executed ("-" for none, and for every
// faulty one).
func order(g *algoviz.Graph, t *algoviz.Tracer, f int, tells [][]string) []string {
	r := newReplicas(g, t, f, tells)
	request := digests[0]
	view := 0
	for {
		r.runView(view, request)
		r.reply()
		allDone := true
		for i := 0; i < r.n; i++ {
			if !r.faulty(i) && r.executed[i] == none {
				allDone = false
			}
		}
		if allDone {
			break
		}
		if view == r.n-1 {
			t.Note("Every replica has had a turn as primary: give up")
			break
		}
		t.Note("Some honest replicas have not executed anything when their timers expire: they ask for view " +
			strconv.Itoa(view+1))
		request = r.viewChange(view)
		if request == none {
			break
		}
		view++
	}
	executed := make([]string, r.n)
	sawA := false
	sawB := false
	for i := 0; i < r.n; i++ {
		executed[i] = r.executed[i]
		if !r.faulty(i) && executed[i] == digests[0] {
			sawA = true
		}
		if !r.faulty(i) && executed[i] == digests[1] {
			sawB = true
		}
	}
	if sawA && sawB {
		t.Note("Honest replicas executed different requests at the same sequence number: with more than f faulty " +
			"replicas the quorums no longer overlap in an honest one")
	}
	return executed
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Primary")
	t.Legend("frontier", "Prepared")
	t.Legend("done", "Executed")
	t.Legend("pivot", "Byzantine")
	g := t.Graph("replicas", input.Get("graph"))
	tells := make([][]string, g.Size())
	var labels []string
	for i := 0; i < g.Size(); i++ {
		labels = append(labels, g.Label(i))
	}
	for _, liar := range input.Get("faulty").Items() {
		i := slices.Index(labels, liar.Get("replica").Str())
		said := []string{}
		for _, d := range liar.Get("tells").Items() {
			said = append(said, d.Str())
		}
		tells[i] = said
	}
	order(g, t, input.Get("f").Int(), tells)
}
