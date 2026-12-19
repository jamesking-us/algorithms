// Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
// a new version, stamped with the commit time from which it is valid; the version it replaces is
// stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
// picking for each key the version whose lifetime contains that moment, so readers never wait for
// writers. Of two concurrent transactions that write the same key, the first to commit wins and the
// other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.
package mvcc

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	keyCol   = 0 // the columns of the versions table; an empty end means "still current"
	valueCol = 1
	beginCol = 2
	endCol   = 3
)

const (
	snapshotCol = 0 // the columns of the transactions table; writesCol + k - 1 holds key k
	commitCol   = 1
	writesCol   = 2
)

const (
	waiting = iota // what a transaction is doing
	active
	committed
	aborted
)

func join(numbers []int) string {
	var parts []string
	for _, number := range numbers {
		parts = append(parts, strconv.Itoa(number))
	}
	return strings.Join(parts, ", ")
}

type database struct {
	t        *algoviz.Tracer
	keys     int // keys are numbered from 1
	versions *algoviz.Grid
	txns     *algoviz.Grid
	used     []bool
	status   []int
	snapshot []int
	writes   [][]bool // which keys each has written
	clock    int      // the time of the last commit
}

func newDatabase(t *algoviz.Tracer, initial []int, slots, transactions int) *database {
	db := &database{t: t, keys: len(initial)}
	var slotLabels []string
	for s := 1; s <= slots; s++ {
		slotLabels = append(slotLabels, "slot "+strconv.Itoa(s))
	}
	db.versions = t.Table("versions", slotLabels, []string{"key", "value", "begin", "end"})
	var txnLabels []string
	for n := 1; n <= transactions; n++ {
		txnLabels = append(txnLabels, "T"+strconv.Itoa(n))
	}
	columns := []string{"snapshot", "commit"}
	for k := 1; k <= db.keys; k++ {
		columns = append(columns, "key "+strconv.Itoa(k))
	}
	db.txns = t.Table("transactions", txnLabels, columns)
	db.used = make([]bool, slots)
	db.status = make([]int, transactions)
	db.snapshot = make([]int, transactions)
	db.writes = make([][]bool, transactions)
	for n := range db.writes {
		db.writes[n] = make([]bool, db.keys)
	}
	t.Set("clock", db.clock)
	for k := 0; k < db.keys; k++ { // the initial data was committed at time 0
		db.addVersion(k+1, initial[k], 0)
	}
	return db
}

// addVersion puts a new version in the first free slot. It has no end: it is current.
func (db *database) addVersion(key, value, begin int) {
	slot := 0
	for db.used[slot] {
		slot++
	}
	db.used[slot] = true
	db.versions.Set(slot, keyCol, key)
	db.versions.Set(slot, valueCol, value)
	db.versions.Set(slot, beginCol, begin)
}

// begin takes the snapshot: the time of the last commit. The transaction sees everything committed
// by then.
func (db *database) begin(txn int) {
	db.status[txn] = active
	db.snapshot[txn] = db.clock
	db.txns.Set(txn, snapshotCol, db.clock)
	db.txns.Mark(txn, snapshotCol, "frontier")
}

// read returns the value of key as of the transaction's snapshot, or of its own write if it has
// made one.
func (db *database) read(txn, key int) int {
	name := "T" + strconv.Itoa(txn+1)
	if db.writes[txn][key-1] {
		own := db.txns.Get(txn, writesCol+key-1)
		db.t.Note(name + " reads key " + strconv.Itoa(key) + " = " + strconv.Itoa(own) +
			": its own write, which no one else can see yet")
		return own
	}
	snap := db.snapshot[txn]
	for slot := range db.used {
		if !db.used[slot] || db.versions.Get(slot, keyCol) != key {
			continue
		}
		begin := db.versions.Get(slot, beginCol)
		end := db.versions.Get(slot, endCol) // 0 if empty: no end yet
		if begin <= snap && (end == 0 || snap < end) {
			value := db.versions.Get(slot, valueCol)
			db.versions.Mark(slot, valueCol, "target")
			lifetime := "from " + strconv.Itoa(begin) + " on"
			if end > 0 {
				lifetime = "[" + strconv.Itoa(begin) + ", " + strconv.Itoa(end) + ")"
			}
			db.t.Note(name + " reads key " + strconv.Itoa(key) + " = " + strconv.Itoa(value) + ": the version in slot " +
				strconv.Itoa(slot+1) + ", valid " + lifetime + ", contains its snapshot time " + strconv.Itoa(snap))
			db.versions.Mark(slot, valueCol, "idle")
			return value
		}
	}
	panic("every key has a version visible to every snapshot")
}

// write keeps the write with the transaction until it commits; no one else can see it.
func (db *database) write(txn, key, value int) {
	db.writes[txn][key-1] = true
	db.txns.Set(txn, writesCol+key-1, value)
}

// current returns the slot of the key's newest committed version, the one with no end.
func (db *database) current(key int) int {
	for slot := range db.used {
		if !db.used[slot] || db.versions.Get(slot, keyCol) != key {
			continue
		}
		if db.versions.Get(slot, endCol) == 0 {
			return slot
		}
	}
	panic("every key has a current version")
}

// commit lets the first committer win: if another transaction has committed a newer version of a
// key this one wrote since its snapshot, abort. Otherwise end each old version and add the new one,
// all stamped with a new commit time. It returns whether it committed.
func (db *database) commit(txn int) bool {
	name := "T" + strconv.Itoa(txn+1)
	snap := db.snapshot[txn]
	for k := 0; k < db.keys; k++ {
		if !db.writes[txn][k] {
			continue
		}
		newest := db.current(k + 1)
		begin := db.versions.Get(newest, beginCol)
		if begin > snap {
			db.t.Note("Key " + strconv.Itoa(k+1) + " has a version committed at " + strconv.Itoa(begin) + ", after " + name +
				"'s snapshot at " + strconv.Itoa(snap) + ": a concurrent transaction wrote it first, so " + name + " aborts")
			db.finish(txn, aborted)
			return false
		}
	}
	wrote := false
	for k := 0; k < db.keys; k++ {
		wrote = wrote || db.writes[txn][k]
	}
	if wrote {
		db.clock++
		db.t.Set("clock", db.clock)
		db.txns.Set(txn, commitCol, db.clock)
		clock := strconv.Itoa(db.clock)
		db.t.Note(name + " commits at time " + clock + ": each key it wrote gets a new version from " + clock +
			" on, and the version it replaces ends at " + clock)
		for k := 0; k < db.keys; k++ {
			if db.writes[txn][k] {
				value := db.txns.Get(txn, writesCol+k)
				old := db.current(k + 1)
				db.versions.Set(old, endCol, db.clock)
				db.addVersion(k+1, value, db.clock)
			}
		}
	}
	db.finish(txn, committed)
	return true
}

func (db *database) finish(txn, outcome int) {
	db.status[txn] = outcome
	for k := 0; k < db.keys; k++ {
		if db.writes[txn][k] {
			db.txns.Clear(txn, writesCol+k)
		}
	}
	if outcome == committed {
		db.txns.Mark(txn, snapshotCol, "done")
	} else {
		db.txns.Mark(txn, snapshotCol, "rejected")
	}
}

// vacuum frees every old version that no running transaction can see. Later transactions see only
// current versions, so an ended version is garbage unless a running snapshot falls in its lifetime.
// It returns the slots freed, numbered from 1.
func (db *database) vacuum() []int {
	var running []int
	for n := range db.status {
		if db.status[n] == active {
			running = append(running, n)
		}
	}
	var freed []int
	for slot := range db.used {
		if !db.used[slot] {
			continue
		}
		end := db.versions.Get(slot, endCol)
		if end == 0 {
			continue // current
		}
		begin := db.versions.Get(slot, beginCol)
		visible := false
		for _, n := range running {
			if begin <= db.snapshot[n] && db.snapshot[n] < end {
				visible = true
			}
		}
		if visible {
			continue // someone may still read it
		}
		for _, column := range []int{keyCol, valueCol, beginCol, endCol} {
			db.versions.Clear(slot, column)
		}
		db.used[slot] = false
		freed = append(freed, slot+1)
	}
	var snapshots []int
	for _, n := range running {
		snapshots = append(snapshots, db.snapshot[n])
	}
	plural := ""
	if len(running) > 1 {
		plural = "s"
	}
	seen := "no transaction running"
	if len(running) > 0 {
		seen = "snapshot" + plural + " " + join(snapshots) + " in use"
	}
	if len(freed) == 1 {
		db.t.Note("Vacuum, with " + seen + ": slot " + strconv.Itoa(freed[0]) + " held a version no one can see, and is free again")
	} else if len(freed) > 0 {
		db.t.Note("Vacuum, with " + seen + ": slots " + join(freed) + " held versions no one can see, and are free again")
	} else {
		db.t.Note("Vacuum, with " + seen + ": every old version may still be read, so nothing is freed")
	}
	return freed
}

// mvcc runs the schedule and returns the database and the value of every read, in order. A step is
// ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T] or ["vacuum"];
// transactions and keys are numbered from 1.
func mvcc(t *algoviz.Tracer, initial []int, slots, transactions int, schedule []algoviz.JSON) (*database, []int) {
	db := newDatabase(t, initial, slots, transactions)
	var reads []int
	for _, step := range schedule {
		kind := step.At(0).Str()
		if kind == "vacuum" {
			db.vacuum()
			continue
		}
		txn := step.At(1).Int() - 1
		switch kind {
		case "begin":
			db.begin(txn)
		case "read":
			reads = append(reads, db.read(txn, step.At(2).Int()))
		case "write":
			db.write(txn, step.At(2).Int(), step.At(3).Int())
		default:
			db.commit(txn)
		}
	}
	return db, reads
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Running")
	t.Legend("done", "Committed")
	t.Legend("rejected", "Aborted")
	t.Legend("target", "Read")
	mvcc(t, input.Get("initial").Ints(), input.Get("slots").Int(), input.Get("transactions").Int(),
		input.Get("schedule").Items())
}
