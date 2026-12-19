// Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
// that stored hash together with its content. Changing an old record changes its hash, which breaks the
// link from the next record, so checking the chain from the start finds the first record that cannot be
// trusted. The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.
package hashchainauditlog

import (
	"strconv"

	"algoviz"
)

const (
	previousCol = 0 // the columns of the log
	contentCol  = 1
	hashCol     = 2
	genesis     = 0 // what the first record stores as its previous hash
)

var columns = []int{previousCol, contentCol, hashCol}

// fnv1a is 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
func fnv1a(text string) int {
	h := uint32(2166136261)
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return int(h)
}

// fold16 folds a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the table.
func fold16(h int) int {
	return (h >> 16) ^ (h % 65536)
}

// hex4 is a 16-bit hash as four hexadecimal digits.
func hex4(h int) string {
	digits := "0123456789abcdef"
	out := ""
	for shift := 12; shift >= 0; shift -= 4 {
		d := (h >> shift) % 16
		out += digits[d : d+1]
	}
	return out
}

// recordHash: a record's hash covers the previous record's hash and its own content.
func recordHash(previous int, content string) int {
	return fold16(fnv1a(hex4(previous) + "|" + content))
}

type auditLog struct {
	table    *algoviz.Grid // grows a row per record
	previous []int         // what each row stores, column by column
	content  []string
	hash     []int
}

func newAuditLog(t *algoviz.Tracer) *auditLog {
	return &auditLog{table: t.Table("log", []string{}, []string{"previous hash", "record", "hash"})}
}

func (l *auditLog) size() int {
	return len(l.hash)
}

func (l *auditLog) head() int {
	return l.hash[len(l.hash)-1]
}

// appendRecord adds a record that points back at the current last record. Return the new head hash.
func (l *auditLog) appendRecord(text string) int {
	before := genesis
	if len(l.hash) > 0 {
		before = l.hash[len(l.hash)-1]
	}
	h := recordHash(before, text)
	row := l.table.AddRow(strconv.Itoa(len(l.hash) + 1))
	l.table.SetText(row, previousCol, hex4(before))
	l.table.SetText(row, contentCol, text)
	l.table.SetText(row, hashCol, hex4(h))
	l.previous = append(l.previous, before)
	l.content = append(l.content, text)
	l.hash = append(l.hash, h)
	return h
}

// tamper: someone with write access changes the content of one record, and then recomputes the hashes of
// `rehash` records from there on, to cover the change.
func (l *auditLog) tamper(row int, text string, rehash int) {
	l.content[row] = text
	l.table.SetText(row, contentCol, text)
	l.table.Mark(row, contentCol, "pivot")
	for r := row; r < min(row+rehash, len(l.hash)); r++ {
		if r > row {
			l.previous[r] = l.hash[r-1]
			l.table.SetText(r, previousCol, hex4(l.previous[r]))
			l.table.Mark(r, previousCol, "pivot")
		}
		l.hash[r] = recordHash(l.previous[r], l.content[r])
		l.table.SetText(r, hashCol, hex4(l.hash[r]))
		l.table.Mark(r, hashCol, "pivot")
	}
}

// verify walks the chain from the first record. Return the row of the first record that cannot be trusted,
// or the number of records if the chain is whole.
func (l *auditLog) verify(t *algoviz.Tracer) int {
	expected := genesis // the hash the next record must point back to
	for row := 0; row < len(l.hash); row++ {
		l.table.Mark(row, previousCol, "active")
		pointsAt := l.previous[row]
		if pointsAt != expected {
			t.Note("Record " + strconv.Itoa(row+1) + " points back at " + hex4(pointsAt) + ", but record " +
				strconv.Itoa(row) + " now hashes to " + hex4(expected) + ": record " + strconv.Itoa(row) +
				" was changed after record " + strconv.Itoa(row+1) + " was written")
			return l.distrust(row - 1)
		}
		l.table.Mark(row, hashCol, "active")
		computed := recordHash(pointsAt, l.content[row])
		stored := l.hash[row]
		if computed != stored {
			t.Note("Record " + strconv.Itoa(row+1) + " hashes to " + hex4(computed) + ", not the " + hex4(stored) +
				" stored with it: its content was changed")
			return l.distrust(row)
		}
		for _, column := range columns {
			l.table.Mark(row, column, "done")
		}
		expected = stored
	}
	return len(l.hash)
}

// distrust: nothing from the first bad record on can be trusted.
func (l *auditLog) distrust(first int) int {
	for row := first; row < len(l.hash); row++ {
		for _, column := range columns {
			l.table.Mark(row, column, "rejected")
		}
	}
	return first
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Verified")
	t.Legend("rejected", "Not trusted")
	t.Legend("pivot", "Changed")
	log := newAuditLog(t)
	head := genesis
	for _, content := range input.Get("records").Items() {
		head = log.appendRecord(content.Str())
	}
	t.Set("head hash, kept elsewhere", hex4(head))
	records := log.size()
	changed := records // the row that was changed, if any
	if input.Has("tamper") {
		change := input.Get("tamper")
		changed = change.Get("row").Int()
		log.tamper(changed, change.Get("content").Str(), change.Get("rehash").Int())
	}
	good := log.verify(t)
	if good < records && good > changed {
		t.Note("The chain breaks at record " + strconv.Itoa(good+1) + ", but the change was made in record " +
			strconv.Itoa(changed+1) + ": recomputing the hashes after it moved the break later and did not remove it")
	} else if good == 0 {
		t.Note("The first record was changed, so none of the " + strconv.Itoa(records) + " records can be trusted")
	} else if good < records {
		t.Note("Records 1 to " + strconv.Itoa(good) + " are intact; records " + strconv.Itoa(good+1) + " to " +
			strconv.Itoa(records) + " cannot be trusted")
	} else if log.head() != head {
		t.Set("head hash now", hex4(log.head()))
		log.table.Mark(records-1, hashCol, "rejected")
		t.Note("Every link checks out, but the last hash is " + hex4(log.head()) + ", not the " + hex4(head) +
			" kept elsewhere: the chain was rewritten from the change to the end")
	} else {
		t.Note("All " + strconv.Itoa(records) + " records verify, and the last hash matches the copy kept elsewhere")
	}
}
