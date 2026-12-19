// Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
// records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
// what is left once the stretches covered by its children are taken out, and its tokens add up over its
// subtree. The slowest path follows the longest child down from the root.
package tracetree

import (
	"strconv"

	"algoviz"
)

const (
	startCol     = 0 // the columns of the table
	endCol       = 1
	timeCol      = 2
	selfCol      = 3
	tokensCol    = 4
	allTokensCol = 5
)

type span struct {
	id        int
	parentID  int // 0 for a root
	name      string
	start     int
	end       int
	tokens    int
	row       int           // its row of the table
	view      *algoviz.Node // its node on screen
	children  []*span
	orphan    bool // true if its parent is not in the trace
	time      int
	selfTime  int
	allTokens int
}

func newSpan(record algoviz.JSON, row int, view *algoviz.Node) *span {
	return &span{
		id:       record.Get("id").Int(),
		parentID: record.Get("parent").Int(),
		name:     record.Get("name").Str(),
		start:    record.Get("start").Int(),
		end:      record.Get("end").Int(),
		tokens:   record.Get("tokens").Int(),
		row:      row,
		view:     view,
	}
}

// assemble makes a span of each record and hangs it under its parent. Return the roots, in input order: the
// spans with no parent, and the orphans whose parent is not in the trace.
func assemble(records []algoviz.JSON, nodes *algoviz.Nodes, table *algoviz.Grid, t *algoviz.Tracer) []*span {
	var spans []*span
	byID := map[int]*span{}
	for _, record := range records {
		row := len(spans)
		s := newSpan(record, row, nodes.Create(record.Get("id").Int(), record.Get("name").Str()))
		table.Set(row, startCol, s.start)
		table.Set(row, endCol, s.end)
		table.Set(row, tokensCol, s.tokens)
		spans = append(spans, s)
		byID[s.id] = s
	}
	var roots []*span
	for _, s := range spans {
		if s.parentID == 0 {
			roots = append(roots, s)
		} else if parent, ok := byID[s.parentID]; ok {
			parent.children = append(parent.children, s)
		} else {
			s.orphan = true
			s.view.Mark("rejected")
			t.Note("Span " + strconv.Itoa(s.id) + " (" + s.name + ") names parent " + strconv.Itoa(s.parentID) +
				", which is not in the trace: it is an orphan, kept as a root of its own")
			roots = append(roots, s)
		}
	}
	for _, s := range spans {
		if len(s.children) > 0 {
			byStart(s.children)
			var views []*algoviz.Node
			for _, child := range s.children {
				views = append(views, child.view)
			}
			s.view.SetChildren(views)
		}
	}
	return roots
}

// byStart is insertion sort by start time; spans that start together stay in input order.
func byStart(children []*span) {
	for i := 1; i < len(children); i++ {
		s := children[i]
		j := i
		for j > 0 && children[j-1].start > s.start {
			children[j] = children[j-1]
			j--
		}
		children[j] = s
	}
}

// measure is post-order: finish the children, then fill in this span's time, self time and subtree tokens.
func measure(s *span, table *algoviz.Grid) {
	s.view.Mark("active")
	s.allTokens = s.tokens
	covered := 0       // how much of this span its children cover; they may overlap each other
	reached := s.start // the children cover everything up to here, as far as they have been counted
	for _, child := range s.children {
		measure(child, table)
		s.allTokens += child.allTokens
		begin := max(child.start, reached)
		finish := min(child.end, s.end)
		if finish > begin {
			covered += finish - begin
			reached = finish
		}
	}
	s.time = s.end - s.start
	s.selfTime = s.time - covered
	table.Set(s.row, timeCol, s.time)
	table.Set(s.row, selfCol, s.selfTime)
	table.Set(s.row, allTokensCol, s.allTokens)
	s.view.Note(strconv.Itoa(s.time) + " ms")
	if s.orphan {
		s.view.Mark("rejected")
	} else {
		s.view.Mark("visited")
	}
}

// slowestPath steps, from the root, into the longest child, until a span spends more time in itself than
// in any one child. Return the spans on the path.
func slowestPath(root *span, table *algoviz.Grid) []*span {
	var path []*span
	s := root
	for {
		path = append(path, s)
		s.view.Mark("path")
		var longest *span
		for _, child := range s.children {
			if longest == nil || child.time > longest.time {
				longest = child
			}
		}
		if longest == nil || longest.time < s.selfTime {
			table.Mark(s.row, selfCol, "path")
			return path
		}
		s = longest
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("rejected", "Orphan")
	t.Legend("path", "Slowest path")
	records := input.Get("spans").Items()
	nodes := t.Nodes("trace", "tree")
	var rows []string
	for _, record := range records {
		rows = append(rows, strconv.Itoa(record.Get("id").Int())+" "+record.Get("name").Str())
	}
	table := t.Table("spans", rows, []string{"start", "end", "time", "self time", "tokens", "all tokens"})
	roots := assemble(records, nodes, table, t)
	if len(roots) == 0 {
		t.Note("No span is a root: the parent links run in a circle")
		return
	}
	for _, root := range roots {
		measure(root, table)
	}
	main := roots[0]
	path := slowestPath(main, table)
	last := path[len(path)-1]
	t.Note("The run took " + strconv.Itoa(main.time) + " ms and " + strconv.Itoa(main.allTokens) +
		" tokens. The slowest path ends at span " + strconv.Itoa(last.id) + " (" + last.name + "), with " +
		strconv.Itoa(last.selfTime) + " ms of its own")
}
