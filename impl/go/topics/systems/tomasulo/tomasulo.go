// Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
// starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
// operand records which station will produce it (a tag) instead of a register name, and the register
// status table says which station will write each register: this renaming removes the false
// write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
// Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
// for that tag.
package tomasulo

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	issueCol   = 0 // columns of the instructions table
	executeCol = 1
	writeCol   = 2
)

const (
	opCol   = 0 // columns of the stations table
	vjCol   = 1
	vkCol   = 2
	qjCol   = 3
	qkCol   = 4
	leftCol = 5
)

const (
	valueRow   = 0 // rows of the registers table
	waitingRow = 1
)

const registerCount = 8

// latency returns the cycles of execution.
func latency(op string) int {
	switch op {
	case "ADD", "SUB":
		return 2
	case "MUL":
		return 4
	default:
		return 8
	}
}

func compute(op string, a, b int) int {
	switch op {
	case "ADD":
		return a + b
	case "SUB":
		return a - b
	case "MUL":
		return a * b
	default:
		if b == 0 {
			return 0 // this toy machine defines x / 0 as 0; division truncates toward zero
		}
		return a / b
	}
}

type instruction struct {
	op                string
	dest, left, right int
}

// station is a reservation station: the instruction it holds, and for each operand a value or the
// tag of its producer.
type station struct {
	name             string
	adds             bool // ADD and SUB go to add stations, MUL and DIV to multiply stations
	busy             bool
	instruction      int
	op               string
	sourceJ, sourceK int // the registers it reads, to explain renaming
	vj, vk           int
	qj, qk           string // "" when the value is present
	readyAt          int    // the cycle its last operand arrived; it may start the cycle after
	started          int    // 0 until execution starts
	left             int
	finished         int // the cycle execution finished, 0 until then
	result           int
}

type machine struct {
	t            *algoviz.Tracer
	program      []instruction
	instructions *algoviz.Grid
	stations     []*station
	table        *algoviz.Grid
	registers    *algoviz.Grid
	value        []int
	status       [registerCount]string // the tag of the station that will write each register
	explained    map[string]bool
	issued       int
	broadcasting bool // the common data bus variable is showing a result
	written      int
}

func newMachine(program []instruction, values []int, adders, multipliers int, t *algoviz.Tracer) *machine {
	m := &machine{t: t, program: program, explained: map[string]bool{}}
	var labels []string
	for i, in := range program {
		labels = append(labels, strconv.Itoa(i+1)+" "+in.op+" F"+strconv.Itoa(in.dest)+",F"+strconv.Itoa(in.left)+
			",F"+strconv.Itoa(in.right))
	}
	m.instructions = t.Table("instructions", labels, []string{"issue", "execute", "write"})
	for k := 0; k < adders; k++ {
		m.stations = append(m.stations, &station{name: "Add" + strconv.Itoa(k+1), adds: true, instruction: -1})
	}
	for k := 0; k < multipliers; k++ {
		m.stations = append(m.stations, &station{name: "Mult" + strconv.Itoa(k+1), adds: false, instruction: -1})
	}
	var names []string
	for _, s := range m.stations {
		names = append(names, s.name)
	}
	m.table = t.Table("stations", names, []string{"op", "Vj", "Vk", "Qj", "Qk", "left"})
	var columns []string
	for r := 0; r < registerCount; r++ {
		columns = append(columns, "F"+strconv.Itoa(r))
	}
	m.registers = t.Table("registers", []string{"value", "waiting for"}, columns)
	m.value = slices.Clone(values)
	for r := 0; r < registerCount; r++ {
		m.registers.Set(valueRow, r, values[r])
	}
	return m
}

func (m *machine) explain(key, text string) {
	if !m.explained[key] {
		m.explained[key] = true
		m.t.Note(text)
	}
}

// writeResult lets the oldest finished instruction broadcast its result on the common data bus.
func (m *machine) writeResult(cycle int) {
	best := -1
	for k, s := range m.stations {
		if s.busy && s.finished > 0 && s.finished < cycle &&
			(best < 0 || s.instruction < m.stations[best].instruction) {
			best = k
		}
	}
	if best < 0 {
		if m.broadcasting {
			m.broadcasting = false
			m.t.Set("common data bus", nil)
		}
		return
	}
	done := m.stations[best]
	m.instructions.Set(done.instruction, writeCol, cycle)
	m.instructions.Mark(done.instruction, writeCol, "done")
	m.broadcasting = true
	m.t.Set("common data bus", done.name+" = "+strconv.Itoa(done.result))
	for k, s := range m.stations {
		if s.busy && s.qj == done.name {
			s.vj = done.result
			s.qj = ""
			s.readyAt = cycle
			m.table.Clear(k, qjCol)
			m.table.Set(k, vjCol, done.result)
		}
		if s.busy && s.qk == done.name {
			s.vk = done.result
			s.qk = ""
			s.readyAt = cycle
			m.table.Clear(k, qkCol)
			m.table.Set(k, vkCol, done.result)
		}
	}
	target := m.program[done.instruction].dest
	if m.status[target] == done.name {
		m.status[target] = ""
		m.value[target] = done.result
		m.registers.Set(valueRow, target, done.result)
		m.registers.Clear(waitingRow, target)
	} else {
		f := "F" + strconv.Itoa(target)
		m.explain("waw", "A later instruction has taken over "+f+" since "+done.name+" issued, so this "+
			"result goes only to the stations waiting for "+done.name+", never into "+f+
			": the write-after-write hazard is gone")
	}
	for column := 0; column < 6; column++ {
		m.table.Clear(best, column)
	}
	m.table.Mark(best, opCol, "idle")
	done.busy = false
	m.written++
}

// execute lets every station whose operands are all present count down its latency.
func (m *machine) execute(cycle int) {
	for k, s := range m.stations {
		if !s.busy || s.finished > 0 || s.qj != "" || s.qk != "" || s.readyAt >= cycle {
			continue
		}
		if s.started == 0 {
			s.started = cycle
			s.left = latency(s.op)
			m.instructions.SetText(s.instruction, executeCol, strconv.Itoa(cycle)+"-")
			m.instructions.Mark(s.instruction, executeCol, "active")
			m.table.Mark(k, opCol, "active")
		}
		s.left--
		m.table.Set(k, leftCol, s.left)
		if s.left == 0 {
			s.finished = cycle
			s.result = compute(s.op, s.vj, s.vk)
			m.instructions.SetText(s.instruction, executeCol, strconv.Itoa(s.started)+"-"+strconv.Itoa(cycle))
			m.instructions.Mark(s.instruction, executeCol, "idle")
			m.table.Mark(k, opCol, "target")
		}
	}
}

// issue sends the next instruction in program order to a free station of its kind, if there is one.
func (m *machine) issue(cycle int) {
	if m.issued == len(m.program) {
		return
	}
	next := m.program[m.issued]
	adds := next.op == "ADD" || next.op == "SUB"
	free := -1
	for k, s := range m.stations {
		if s.adds == adds && !s.busy {
			free = k
			break
		}
	}
	number := strconv.Itoa(m.issued + 1)
	if free < 0 {
		kind := "multiply"
		if adds {
			kind = "add"
		}
		m.explain("stall", "No "+kind+" station is free: instruction "+number+
			" cannot issue, and the ones behind it wait too, since issue is in order")
		return
	}
	d := next.dest
	for _, other := range m.stations { // does a waiting instruction still need the old value of dest?
		if other.busy && other.started == 0 && (other.sourceJ == d || other.sourceK == d) {
			tag := other.qk
			if other.sourceJ == d {
				tag = other.qj
			}
			held := "the tag " + tag
			if tag == "" {
				held = "the value of F" + strconv.Itoa(d)
			}
			m.explain("war", other.name+" has not started and reads F"+strconv.Itoa(d)+", which instruction "+number+
				" is about to overwrite. It already holds "+held+
				", so the overwrite may go ahead: the write-after-read hazard is gone")
		}
	}
	s := m.stations[free]
	s.busy = true
	s.instruction = m.issued
	s.op = next.op
	s.sourceJ = next.left
	s.sourceK = next.right
	s.started = 0
	s.finished = 0
	s.readyAt = cycle
	m.instructions.Set(m.issued, issueCol, cycle)
	m.table.SetText(free, opCol, number+" "+next.op)
	m.table.Mark(free, opCol, "frontier")
	if m.status[next.left] != "" {
		s.qj = m.status[next.left]
		m.table.SetText(free, qjCol, s.qj)
	} else {
		s.qj = ""
		s.vj = m.registers.Get(valueRow, next.left)
		m.table.Set(free, vjCol, s.vj)
	}
	if m.status[next.right] != "" {
		s.qk = m.status[next.right]
		m.table.SetText(free, qkCol, s.qk)
	} else {
		s.qk = ""
		s.vk = m.registers.Get(valueRow, next.right)
		m.table.Set(free, vkCol, s.vk)
	}
	m.status[d] = s.name
	m.registers.SetText(waitingRow, d, s.name)
	m.issued++
}

// runAll cycles until every instruction has written its result. It returns the number of cycles.
func (m *machine) runAll() int {
	cycle := 0
	for m.written < len(m.program) {
		cycle++
		m.t.Set("cycle", cycle)
		m.writeResult(cycle)
		m.execute(cycle)
		m.issue(cycle)
	}
	return cycle
}

func register(name string) int {
	number, err := strconv.Atoi(name[1:])
	if err != nil {
		panic("not a register: " + name)
	}
	return number
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Waiting for an operand")
	t.Legend("active", "Executing")
	t.Legend("target", "Result waiting for the bus")
	t.Legend("done", "Result written")
	var program []instruction
	serial := 0
	for _, op := range input.Get("program").Items() {
		name := op.At(0).Str()
		program = append(program, instruction{name, register(op.At(1).Str()), register(op.At(2).Str()),
			register(op.At(3).Str())})
		serial += latency(name) + 2
	}
	m := newMachine(program, input.Get("registers").Ints(), input.Get("adders").Int(), input.Get("multipliers").Int(), t)
	cycles := m.runAll()
	t.Note(strconv.Itoa(len(program)) + " instructions in " + strconv.Itoa(cycles) +
		" cycles; one at a time, issue, execute and write would take " + strconv.Itoa(serial))
}
