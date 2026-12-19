// Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
// by a log record (its log sequence number, transaction, page, and the value before and after), and the
// log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
// the log on disk three times: analysis finds the transactions that never committed, redo repeats every
// logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.
package writeaheadlog

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	txnCol    = 0 // the columns of the log
	pageCol   = 1
	beforeCol = 2
	afterCol  = 3
)

const (
	valueCol   = 0 // the columns of the buffer and the disk
	pageLsnCol = 1
)

const lastLsnCol = 0 // the column of the transactions table

const (
	update = iota // kinds of log record
	commit
	compensation
)

var flushedMark = []string{"idle", "done", "target"} // how a record of each kind is marked once on disk

func numbered(prefix string, count int) []string {
	out := []string{}
	for k := 1; k <= count; k++ {
		out = append(out, prefix+strconv.Itoa(k))
	}
	return out
}

type database struct {
	t       *algoviz.Tracer
	pages   int // pages are numbered from 1
	log     *algoviz.Grid
	buffer  *algoviz.Grid // pages in memory
	disk    *algoviz.Grid
	kind    []int // by LSN; LSNs start at 1
	nextLsn int
	flushed int // the log is on disk up to this LSN
}

func newDatabase(t *algoviz.Tracer, values []int, logSize int) *database {
	db := &database{t: t, pages: len(values), nextLsn: 1}
	db.log = t.Table("log", numbered("LSN ", 0), []string{"txn", "page", "before", "after"}) // grows a row per new LSN
	db.buffer = t.Table("buffer", numbered("page ", db.pages), []string{"value", "page LSN"})
	db.disk = t.Table("disk", numbered("page ", db.pages), []string{"value", "page LSN"})
	db.kind = make([]int, logSize+1)
	t.Set("flushed to LSN", db.flushed)
	for p := 0; p < db.pages; p++ {
		db.disk.Set(p, valueCol, values[p])
		db.disk.Set(p, pageLsnCol, 0)
		db.buffer.Set(p, valueCol, values[p])
		db.buffer.Set(p, pageLsnCol, 0)
	}
	return db
}

// -- normal processing ----------------------------------------------------------------

// appendRecord adds a record to the log tail in memory and returns its LSN. A commit has no page,
// and a compensation record no before value.
func (db *database) appendRecord(recordKind, txn, page, before, after int) int {
	lsn := db.nextLsn
	db.nextLsn++
	db.kind[lsn] = recordKind
	if lsn > db.log.Rows() {
		db.log.AddRow("LSN " + strconv.Itoa(lsn)) // a slot freed by a crash is reused
	}
	db.log.Set(lsn-1, txnCol, txn)
	if recordKind != commit {
		db.log.Set(lsn-1, pageCol, page)
		if recordKind == update {
			db.log.Set(lsn-1, beforeCol, before)
		}
		db.log.Set(lsn-1, afterCol, after)
	}
	db.log.Mark(lsn-1, txnCol, "frontier")
	return lsn
}

// update logs the change, then makes it in the page in memory, stamped with the record's LSN.
func (db *database) update(txn, page, value int) {
	before := db.buffer.Get(page-1, valueCol)
	lsn := db.appendRecord(update, txn, page, before, value)
	db.buffer.Set(page-1, valueCol, value)
	db.buffer.Set(page-1, pageLsnCol, lsn)
	db.buffer.Mark(page-1, valueCol, "frontier") // dirty: newer than the disk
}

// commit commits a transaction: it has committed once its commit record is on disk.
func (db *database) commit(txn int) {
	lsn := db.appendRecord(commit, txn, 0, 0, 0)
	db.t.Note("T" + strconv.Itoa(txn) + " commits: its commit record, LSN " + strconv.Itoa(lsn) +
		", must be on disk before the commit returns, so the log is flushed")
	db.flush(lsn)
}

// flush writes the log tail to disk, up to and including LSN upto.
func (db *database) flush(upto int) {
	for lsn := db.flushed + 1; lsn <= upto; lsn++ {
		db.log.Mark(lsn-1, txnCol, flushedMark[db.kind[lsn]])
	}
	db.flushed = upto
	db.t.Set("flushed to LSN", db.flushed)
}

// writePage lets the buffer manager write a page to disk, perhaps with uncommitted changes in it.
// The write-ahead rule: first the log, up to the page's LSN.
func (db *database) writePage(page int) {
	pageLsn := db.buffer.Get(page-1, pageLsnCol)
	if pageLsn > db.flushed {
		db.t.Note("Page " + strconv.Itoa(page) + " holds the change of LSN " + strconv.Itoa(pageLsn) +
			", which is not on disk yet: the log goes first")
		db.flush(pageLsn)
	}
	value := db.buffer.Get(page-1, valueCol)
	db.disk.Set(page-1, valueCol, value)
	db.disk.Set(page-1, pageLsnCol, pageLsn)
	db.buffer.Mark(page-1, valueCol, "idle")
}

// crash loses memory: the buffer and the log tail that was never flushed.
func (db *database) crash() {
	lost := db.nextLsn - 1 - db.flushed
	switch lost {
	case 0:
		db.t.Note("Crash: the pages in memory are lost. Every log record had reached disk")
	case 1:
		db.t.Note("Crash: the pages in memory are lost, and so is the one log record never flushed")
	default:
		db.t.Note("Crash: the pages in memory are lost, and so are the " + strconv.Itoa(lost) + " log records never flushed")
	}
	for lsn := db.flushed + 1; lsn < db.nextLsn; lsn++ {
		for _, column := range []int{txnCol, pageCol, beforeCol, afterCol} {
			db.log.Clear(lsn-1, column)
		}
		db.log.Mark(lsn-1, txnCol, "idle")
	}
	db.nextLsn = db.flushed + 1 // the log goes on from the end of what is on disk
	for p := 0; p < db.pages; p++ {
		db.buffer.Clear(p, valueCol)
		db.buffer.Clear(p, pageLsnCol)
		db.buffer.Mark(p, valueCol, "idle")
	}
}

// -- recovery -------------------------------------------------------------------------

// analysis scans the log on disk: it finds each transaction's last record, and whether it
// committed. It returns which transactions are losers, that must be rolled back.
func (db *database) analysis(transactions int) []bool {
	table := db.t.Table("transactions", numbered("T", transactions), []string{"last LSN"})
	seen := make([]bool, transactions+1)
	committed := make([]bool, transactions+1)
	for lsn := 1; lsn <= db.flushed; lsn++ {
		txn := db.log.Get(lsn-1, txnCol)
		seen[txn] = true
		table.Set(txn-1, lastLsnCol, lsn)
		if db.kind[lsn] == commit {
			committed[txn] = true
			table.Mark(txn-1, lastLsnCol, "done")
		}
	}
	losers := make([]bool, transactions+1)
	var names []string
	for txn := 1; txn <= transactions; txn++ {
		losers[txn] = seen[txn] && !committed[txn]
		if losers[txn] {
			names = append(names, "T"+strconv.Itoa(txn))
		}
	}
	for txn := 1; txn <= transactions; txn++ {
		if losers[txn] {
			table.Mark(txn-1, lastLsnCol, "rejected")
		}
	}
	if len(names) == 1 {
		db.t.Note("Analysis: " + names[0] + " never committed, so its changes must be rolled back")
	} else if len(names) > 0 {
		db.t.Note("Analysis: " + strings.Join(names, ", ") + " never committed, so their changes must be rolled back")
	} else {
		db.t.Note("Analysis: every transaction in the log committed, so nothing will be rolled back")
	}
	return losers
}

// redo repeats history: it reapplies every logged change, by winners and losers alike, unless the
// page on disk already has it, which its page LSN tells.
func (db *database) redo() {
	for p := 0; p < db.pages; p++ {
		value := db.disk.Get(p, valueCol)
		pageLsn := db.disk.Get(p, pageLsnCol)
		db.buffer.Set(p, valueCol, value)
		db.buffer.Set(p, pageLsnCol, pageLsn)
	}
	for lsn := 1; lsn <= db.flushed; lsn++ {
		if db.kind[lsn] == commit {
			continue
		}
		page := db.log.Get(lsn-1, pageCol)
		pageLsn := db.buffer.Get(page-1, pageLsnCol)
		if pageLsn >= lsn {
			db.log.Mark(lsn-1, txnCol, "visited")
			db.t.Note("Page " + strconv.Itoa(page) + " has page LSN " + strconv.Itoa(pageLsn) + ": the change of LSN " +
				strconv.Itoa(lsn) + " reached disk before the crash, so redo skips it")
			continue
		}
		after := db.log.Get(lsn-1, afterCol)
		db.buffer.Set(page-1, valueCol, after)
		db.buffer.Set(page-1, pageLsnCol, lsn)
		db.buffer.Mark(page-1, valueCol, "frontier")
		db.log.Mark(lsn-1, txnCol, "path")
	}
}

// undo rolls back the losers' changes, newest first, logging each as a compensation record.
func (db *database) undo(losers []bool) {
	for lsn := db.flushed; lsn > 0; lsn-- {
		if db.kind[lsn] != update {
			continue
		}
		txn := db.log.Get(lsn-1, txnCol)
		if !losers[txn] {
			continue
		}
		page := db.log.Get(lsn-1, pageCol)
		before := db.log.Get(lsn-1, beforeCol)
		clr := db.appendRecord(compensation, txn, page, 0, before)
		db.buffer.Set(page-1, valueCol, before)
		db.buffer.Set(page-1, pageLsnCol, clr)
		db.buffer.Mark(page-1, valueCol, "frontier")
		db.log.Mark(lsn-1, txnCol, "rejected")
		db.t.Note("Undo LSN " + strconv.Itoa(lsn) + ": page " + strconv.Itoa(page) + " gets back " + strconv.Itoa(before) +
			", and LSN " + strconv.Itoa(clr) + " records that, so a crash during recovery never undoes it twice")
	}
	if db.nextLsn-1 > db.flushed {
		db.flush(db.nextLsn - 1)
	}
}

// wal runs the operations, crashes, recovers, and returns the database. An operation is
// ["update", T, page, value], ["commit", T] or ["write", page] (the buffer manager writes a page to
// disk); transactions and pages are numbered from 1. The log has room for logSize records.
func wal(t *algoviz.Tracer, values []int, transactions, logSize int, ops []algoviz.JSON) *database {
	db := newDatabase(t, values, logSize)
	for _, op := range ops {
		switch op.At(0).Str() {
		case "update":
			db.update(op.At(1).Int(), op.At(2).Int(), op.At(3).Int())
		case "commit":
			db.commit(op.At(1).Int())
		default:
			db.writePage(op.At(1).Int())
		}
	}
	db.crash()
	losers := db.analysis(transactions)
	db.redo()
	db.undo(losers)
	t.Note("Recovery is complete: the pages hold every committed change and nothing else")
	return db
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Not on disk")
	t.Legend("done", "Committed")
	t.Legend("path", "Redone")
	t.Legend("visited", "Already on disk")
	t.Legend("rejected", "Rolled back")
	t.Legend("target", "Compensation")
	wal(t, input.Get("values").Ints(), input.Get("transactions").Int(), input.Get("log_size").Int(),
		input.Get("ops").Items())
}
