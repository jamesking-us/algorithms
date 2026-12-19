// Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
// answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
// key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
// still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
// that has expired is a new request again. The client and its lost replies are a script.
package idempotencykeys

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	timeCol    = 0 // the columns of the client's attempts
	keyCol     = 1
	serverCol  = 2
	replyCol   = 3
	amountCol  = 0 // the columns of the server's key table
	receiptCol = 1
	expiresCol = 2
	paidCol    = 0 // the columns of the ledger
	atCol      = 1
	numberCol  = 2
)

// server is a payment service: every charge it performs is a row of the ledger.
type server struct {
	keys     *algoviz.Grid
	ledger   *algoviz.Grid
	t        *algoviz.Tracer
	work     int      // how long a charge takes
	ttl      int      // how long a key is remembered after its charge is finished
	names    []string // one entry per row of the key table
	amounts  []int
	receipts []int
	finished []int  // when the charge is done and its result stored
	live     []bool // false once the key has expired
	charges  []int  // the operation behind each row of the ledger
	charged  int
}

// find is the row of a key that is still remembered, or -1. Keys past their time are forgotten first.
func (s *server) find(key string, now int) int {
	found := -1
	for row := 0; row < len(s.names); row++ {
		if !s.live[row] {
			continue
		}
		if s.finished[row]+s.ttl <= now {
			s.live[row] = false
			s.keys.SetText(row, expiresCol, "gone")
		} else if s.names[row] == key {
			found = row
		}
	}
	return found
}

// charge is the side effect: take the money and write it in the ledger. Return the receipt number.
func (s *server) charge(now, op, amount int) int {
	receipt := 101 + len(s.charges)
	row := s.ledger.AddRow("op " + strconv.Itoa(op))
	s.ledger.Set(row, paidCol, amount)
	s.ledger.Set(row, atCol, now)
	s.ledger.Set(row, numberCol, receipt)
	repeated := slices.Contains(s.charges, op)
	s.charges = append(s.charges, op)
	s.charged += amount
	s.t.Set("charged in total", s.charged)
	if repeated {
		for column := 0; column <= numberCol; column++ {
			s.ledger.Mark(row, column, "rejected")
		}
		s.t.Note("Operation " + strconv.Itoa(op) +
			" has been charged a second time: the server could not know this request was a retry")
	}
	return receipt
}

// handle serves one request. It returns what the server did ("act", "same", "wait" or "clash"), the
// receipt (0 if refused) and the time of the reply.
func (s *server) handle(now, op int, key string, amount int) (string, int, int) {
	if key == "" { // no key: every request is new
		return "act", s.charge(now, op, amount), now + s.work
	}
	row := s.find(key, now)
	if row < 0 {
		receipt := s.charge(now, op, amount)
		row = s.keys.AddRow(key)
		s.names = append(s.names, key)
		s.amounts = append(s.amounts, amount)
		s.receipts = append(s.receipts, receipt)
		s.finished = append(s.finished, now+s.work)
		s.live = append(s.live, true)
		s.keys.Set(row, amountCol, amount)
		s.keys.Set(row, receiptCol, receipt)
		s.keys.Set(row, expiresCol, now+s.work+s.ttl)
		return "act", receipt, now + s.work
	}
	s.keys.Get(row, amountCol)
	if s.amounts[row] != amount { // the same key for a different request: a client bug
		s.t.Note("Key " + key + " was first used to pay " + strconv.Itoa(s.amounts[row]) + ", not " + strconv.Itoa(amount) +
			": the server refuses a key reused for a different request")
		return "clash", 0, now
	}
	s.keys.Get(row, receiptCol)
	if now < s.finished[row] { // the first request is still running
		s.t.Note("Key " + key + " is still being worked on: the duplicate waits until time " +
			strconv.Itoa(s.finished[row]) + " and gets the first request's result")
		return "wait", s.receipts[row], s.finished[row]
	}
	return "same", s.receipts[row], now
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Charged")
	t.Legend("visited", "Answered from the key table")
	t.Legend("frontier", "Reply lost")
	t.Legend("target", "Refused")
	t.Legend("rejected", "Charged twice")
	attempts := t.Table("attempts", []string{}, []string{"time", "key", "server", "reply"})
	keys := t.Table("key table", []string{}, []string{"amount", "receipt", "expires"})
	ledger := t.Table("ledger", []string{}, []string{"amount", "time", "receipt"})
	srv := &server{keys: keys, ledger: ledger, t: t, work: input.Get("work").Int(), ttl: input.Get("ttl").Int()}
	t.Set("charged in total", 0)
	for _, attempt := range input.Get("attempts").Items() {
		now := attempt.Get("time").Int()
		op := attempt.Get("op").Int()
		amount := attempt.Get("amount").Int()
		key := attempt.Get("key").Str()
		t.Set("time", now)
		row := attempts.AddRow("op " + strconv.Itoa(op) + ": pay " + strconv.Itoa(amount))
		attempts.Set(row, timeCol, now)
		if key == "" {
			attempts.SetText(row, keyCol, "-")
		} else {
			attempts.SetText(row, keyCol, key)
		}
		did, receipt, _ := srv.handle(now, op, key, amount)
		attempts.SetText(row, serverCol, did)
		switch did {
		case "act":
			attempts.Mark(row, serverCol, "done")
		case "clash":
			attempts.Mark(row, serverCol, "target")
		default:
			attempts.Mark(row, serverCol, "visited")
		}
		if did == "clash" {
			attempts.SetText(row, replyCol, "err")
			attempts.Mark(row, replyCol, "target")
		} else if attempt.Get("lost").Bool() {
			attempts.SetText(row, replyCol, "lost")
			attempts.Mark(row, replyCol, "frontier")
		} else {
			attempts.Set(row, replyCol, receipt)
		}
	}
	var ops, twice []int
	for _, op := range srv.charges {
		if !slices.Contains(ops, op) {
			ops = append(ops, op)
		} else if !slices.Contains(twice, op) {
			twice = append(twice, op)
		}
	}
	operations := " operations"
	if len(ops) == 1 {
		operations = " operation"
	}
	summary := strconv.Itoa(len(srv.charges)) + " charges for " + strconv.Itoa(len(ops)) + operations
	if len(twice) == 0 {
		t.Note(summary + ": every operation was paid exactly once")
		return
	}
	var names []string
	for _, op := range twice {
		names = append(names, "op "+strconv.Itoa(op))
	}
	t.Note(summary + ": " + strings.Join(names, ", ") + " paid more than once")
}
