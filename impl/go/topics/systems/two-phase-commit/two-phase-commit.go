// Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
// every one abort. In the first phase it asks each to prepare; a participant that can commit writes
// "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
// coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
// to its own log, and tells everyone.
package twophasecommit

import (
	"strconv"
	"strings"

	"algoviz"
)

const coordinator = 0 // node 0 of the graph; the participants are nodes 1 .. n

// write appends a record to a log, which is forced to disk before anything else happens.
func write(log *algoviz.Text, record string) {
	if log.Len() == 0 {
		log.Append(record)
	} else {
		log.Append(" " + record)
	}
}

// twoPhaseCommit runs one transaction and returns the outcome, "commit" or "abort". votes[p] is
// how participant p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed).
// crash is when the coordinator crashes: "none", "before-decision" or "after-decision"; it is down
// for downtime ticks.
func twoPhaseCommit(g *algoviz.Graph, votes []string, timeout int, crash string, downtime int, t *algoviz.Tracer) string {
	n := g.Size() - 1
	var logs []*algoviz.Text
	for node := 0; node <= n; node++ {
		logs = append(logs, t.Text(g.Label(node)+" log", ""))
	}
	time := 0
	t.Set("time", time)

	// Phase 1: prepare. Every participant must say whether it can commit.
	write(logs[coordinator], "prepare")
	g.MarkNode(coordinator, "active")
	for p := 1; p <= n; p++ {
		g.LabelEdge(coordinator, p, "prepare")
	}
	time++
	t.Set("time", time)
	for p := 1; p <= n; p++ {
		switch votes[p-1] {
		case "silent":
			g.MarkNode(p, "pivot") // crashed: the request is never answered
		case "yes":
			write(logs[p], "prepared") // promise to commit if told to, even after a crash
			g.MarkNode(p, "frontier")
			g.LabelEdge(coordinator, p, "yes")
		default:
			write(logs[p], "abort") // a no vote may abort at once
			g.MarkNode(p, "rejected")
			g.LabelEdge(coordinator, p, "no")
		}
	}

	time++
	t.Set("time", time)
	allYes := true
	for p := 1; p <= n; p++ {
		if votes[p-1] == "silent" {
			allYes = false
		} else {
			g.Inspect(p, coordinator)
			if votes[p-1] == "no" {
				allYes = false
			}
		}
	}
	var missing []string
	for p := 1; p <= n; p++ {
		if votes[p-1] == "silent" {
			missing = append(missing, g.Label(p))
		}
	}
	if len(missing) > 0 {
		time += timeout - 1
		t.Set("time", time)
		t.Note("No vote from " + strings.Join(missing, ", ") + " after " + strconv.Itoa(timeout) +
			" ticks: the coordinator times out and aborts")
	}
	decision := "abort"
	if allYes {
		decision = "commit"
	}

	// Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
	if crash == "before-decision" {
		time = coordinatorDown(g, votes, time, downtime, t)
		decision = "abort" // nothing in the log: presume abort
		t.Note("The coordinator's log has no decision, so it aborts: no one can have committed yet")
	}
	write(logs[coordinator], decision)
	t.Note("The coordinator logs " + decision + ": from now on the outcome is fixed, whatever fails")
	if crash == "after-decision" {
		time = coordinatorDown(g, votes, time, downtime, t)
		t.Note("The coordinator's log says " + decision + ": it sends the decision again")
	}
	time++
	t.Set("time", time)
	for p := 1; p <= n; p++ {
		if votes[p-1] == "silent" {
			continue // it will ask the coordinator when it restarts
		}
		g.LabelEdge(coordinator, p, decision)
		if votes[p-1] == "yes" {
			write(logs[p], decision)
			if decision == "commit" {
				g.MarkNode(p, "done")
			} else {
				g.MarkNode(p, "rejected")
			}
		}
	}

	time++
	t.Set("time", time)
	for p := 1; p <= n; p++ {
		if votes[p-1] != "silent" {
			g.LabelEdge(coordinator, p, "ack")
			g.Inspect(p, coordinator)
		}
	}
	write(logs[coordinator], "end") // every live participant knows: the record can be forgotten
	if decision == "commit" {
		g.MarkNode(coordinator, "done")
	} else {
		g.MarkNode(coordinator, "rejected")
	}
	return decision
}

// coordinatorDown crashes the coordinator and restarts it downtime ticks later. It returns the time
// it restarts.
func coordinatorDown(g *algoviz.Graph, votes []string, time, downtime int, t *algoviz.Tracer) int {
	g.MarkNode(coordinator, "pivot")
	var waiting []string
	for p := 1; p < g.Size(); p++ {
		if votes[p-1] == "yes" {
			waiting = append(waiting, g.Label(p))
		}
	}
	if len(waiting) > 0 {
		t.Note("The coordinator is down. " + strings.Join(waiting, ", ") +
			" voted yes, so they may neither commit nor abort on their own: they block, holding their locks")
	}
	time += downtime
	t.Set("time", time)
	g.MarkNode(coordinator, "active")
	return time
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Coordinating")
	t.Legend("frontier", "Prepared")
	t.Legend("done", "Committed")
	t.Legend("rejected", "Aborted")
	t.Legend("pivot", "Down")
	g := t.Graph("network", input.Get("graph"))
	votes := input.Get("votes").Strs()
	twoPhaseCommit(g, votes, input.Get("timeout").Int(), input.Get("crash").Str(), input.Get("downtime").Int(), t)
}
