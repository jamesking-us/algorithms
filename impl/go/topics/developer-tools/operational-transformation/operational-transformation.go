// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
package operationaltransformation

import (
	"strconv"

	"algoviz"
)

const serverCol = 0 // the columns of the table: where an operation acts at the server,
const otherCol = 1  // and at the other client

// op is an operation. `kind` is "insert", "delete", or "nothing" once there is nothing left to do;
// `site` is the client that made it: 0 for A, 1 for B.
type op struct {
	kind     string
	position int
	letter   string
	site     int
}

func (o op) at(place int) op {
	return op{o.kind, place, o.letter, o.site}
}

func (o op) describe() string {
	if o.kind == "insert" {
		return "insert " + o.letter + " at " + strconv.Itoa(o.position)
	}
	return "delete at " + strconv.Itoa(o.position)
}

// transform: both operations were made on the same text. Return `o` as it has to be applied to a copy on
// which `against` has already been applied.
func transform(o, against op) op {
	if o.kind == "nothing" || against.kind == "nothing" {
		return o
	}
	inserting := o.kind == "insert"
	if against.kind == "insert" {
		if o.position < against.position {
			return o
		}
		if inserting && o.position == against.position && o.site < against.site {
			return o // two insertions at one place: the lower client goes first, on every copy
		}
		return o.at(o.position + 1)
	}
	if o.position < against.position || (inserting && o.position == against.position) {
		return o
	}
	if o.position > against.position {
		return o.at(o.position - 1)
	}
	return op{"nothing", o.position, "", o.site} // both deleted the same character
}

// apply carries out an operation on a copy of the text. A position past the end, which only an
// untransformed operation can have, is treated as the end.
func apply(text *algoviz.Text, o op, state string) {
	if o.kind == "insert" {
		position := min(o.position, text.Len())
		text.Insert(position, o.letter)
		text.Mark(position, state)
	} else if o.kind == "delete" && o.position < text.Len() {
		text.Remove(o.position, 1)
	}
}

// show writes into the table where an operation acted on another copy.
func show(table *algoviz.Grid, row, column int, made, applied op) {
	if applied.kind == "nothing" {
		table.SetText(row, column, "none")
		table.Mark(row, column, "frontier")
		return
	}
	table.Set(row, column, applied.position)
	if applied.position != made.position {
		table.Mark(row, column, "frontier")
	}
}

// editTogether is one round: A and B each make an operation on the same text without knowing of the
// other's. The server takes A's first.
func editTogether(a, b op, clientA, server, clientB *algoviz.Text, table *algoviz.Grid, transforming bool,
	t *algoviz.Tracer) {
	t.Set("phase", "both clients edit")
	rowA := table.AddRow("A: " + a.describe())
	apply(clientA, a, "done")
	rowB := table.AddRow("B: " + b.describe())
	apply(clientB, b, "done")

	t.Set("phase", "the server orders them")
	apply(server, a, "path")
	show(table, rowA, serverCol, a, a)
	bAfterA := b // B did not know of a when it made b
	if transforming {
		bAfterA = transform(b, a)
	}
	apply(server, bAfterA, "path")
	show(table, rowB, serverCol, b, bAfterA)

	t.Set("phase", "the clients catch up")
	apply(clientA, bAfterA, "path") // A is where the server was when it applied b
	show(table, rowB, otherCol, b, bAfterA)
	aAfterB := a // B has applied its own b already
	if transforming {
		aAfterB = transform(a, b)
	}
	apply(clientB, aAfterB, "path")
	show(table, rowA, otherCol, a, aAfterB)
}

func read(step algoviz.JSON, site int) op {
	kind := step.Get("do").Str()
	letter := ""
	if kind == "insert" {
		letter = step.Get("char").Str()
	}
	return op{kind, step.Get("at").Int(), letter, site}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Typed on this copy")
	t.Legend("path", "Arrived from elsewhere")
	t.Legend("frontier", "Changed by transformation")
	text := input.Get("text").Str()
	clientA := t.Text("client A", text)
	server := t.Text("server", text)
	clientB := t.Text("client B", text)
	table := t.Table("where each operation acts", []string{}, []string{"at the server", "at the other client"})
	transforming := input.Get("transform").Bool()
	for _, step := range input.Get("rounds").Items() {
		editTogether(read(step.Get("A"), 0), read(step.Get("B"), 1), clientA, server, clientB, table, transforming, t)
		if clientA.String() != clientB.String() {
			break
		}
	}
	a := clientA.String()
	b := clientB.String()
	if a != b || a != server.String() {
		t.Note("The copies have diverged: A reads " + a + ", the server reads " + server.String() + " and B reads " +
			b + ". A position made on one text was used on another")
	} else if transforming {
		t.Note("All three copies read " + a + ". On each copy, an operation that arrived from elsewhere was" +
			" first adjusted for what that copy had already taken")
	} else {
		t.Note("All three copies read " + a + ", with nothing transformed: this time the operations happened to" +
			" give the same text in either order")
	}
}
