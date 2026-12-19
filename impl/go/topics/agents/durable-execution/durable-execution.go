// Durable execution: a workflow writes the result of every step to a log before it moves on. When the
// process crashes and starts again, the workflow runs from the top, but a step whose result is in the
// log is not run again: its logged result is used, so its side effect happens once. Beside it, the
// same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
// only counts how often it really ran, and returns a number that differs from run to run.
package durableexecution

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	runsCol   = 0 // the columns of a workflow's table
	resultCol = 1
	undoneCol = 2
	loggedCol = 0 // the column of the log
)

// crash is a scripted crash: "before" the step really runs, or "after" its side effect but before its log record.
type crash struct {
	step  int
	phase string
}

// outcome is how often each step really ran, how often it was undone, and the results of the last run.
type outcome struct {
	runs    []int
	undone  []int
	results []int
}

func strikes(crashes []crash, next, step int, phase string) bool {
	return next < len(crashes) && crashes[next].step == step && crashes[next].phase == phase
}

// runWorkflow runs the steps in order until all are done, restarting from the top after every crash. With a
// log (not nil), a step that is in it is replayed, not run. crashes lists the crash points in the order
// they strike. With a log, once step rewindAfter is first logged the workflow is rewound to the
// checkpoint after the first rewindTo steps (-1 for no rewind).
func runWorkflow(t *algoviz.Tracer, names []string, table, log *algoviz.Grid, crashes []crash,
	rewindAfter, rewindTo int) outcome {
	n := len(names)
	runs := make([]int, n)
	undone := make([]int, n)
	results := make([]int, n)
	entries := 0 // steps whose results are in the log
	nextCrash := 0
	rewound := false
	starts := 0
	for {
		starts++
		t.Set("process starts", starts)
		crashed := false
		s := 0
		for s < n && !crashed {
			if log != nil && s < entries { // replay: take the logged result, do nothing
				results[s] = log.Get(s, loggedCol)
				table.Set(s, resultCol, results[s])
				table.Mark(s, resultCol, "visited")
				s++
				continue
			}
			if strikes(crashes, nextCrash, s, "before") {
				nextCrash++
				crashed = true
				continue
			}
			runs[s]++ // the side effect happens in the world
			table.Set(s, runsCol, runs[s])
			if runs[s]-undone[s] > 1 {
				table.Mark(s, runsCol, "rejected")
			}
			results[s] = 100*(s+1) + runs[s]
			table.Set(s, resultCol, results[s])
			if strikes(crashes, nextCrash, s, "after") {
				nextCrash++
				crashed = true
				continue
			}
			if log != nil { // the checkpoint: the result is safe before the next step starts
				if entries == log.Rows() {
					log.AddRow(names[s])
				}
				log.Set(entries, loggedCol, results[s])
				log.Mark(entries, loggedCol, "done")
				entries++
				if s == rewindAfter && !rewound {
					rewound = true
					checkpoint := "the start"
					if rewindTo > 0 {
						checkpoint = names[rewindTo-1]
					}
					t.Note("Rewind to the checkpoint after " + checkpoint +
						": the later steps are undone, newest first, and their log records dropped")
					for k := entries - 1; k >= rewindTo; k-- {
						undone[k]++
						results[k] = 0
						table.Set(k, undoneCol, undone[k])
						table.Clear(k, resultCol)
						log.Clear(k, loggedCol)
						log.Mark(k, loggedCol, "idle")
					}
					entries = rewindTo
					s = rewindTo
					continue
				}
			}
			s++
		}
		if !crashed {
			return outcome{runs, undone, results}
		}
		if log == nil {
			t.Note("Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins again")
		} else if entries == 0 {
			t.Note("Crash: the process dies and its memory is lost. The log is empty, so the restart begins again")
		} else {
			steps := " steps"
			if entries == 1 {
				steps = " step"
			}
			t.Note("Crash: the process dies and its memory is lost. The log survives: the restart replays " +
				strconv.Itoa(entries) + steps + " from it")
		}
		for k := 0; k < n; k++ { // the results held in memory are gone
			if results[k] != 0 {
				results[k] = 0
				table.Clear(k, resultCol)
				table.Mark(k, resultCol, "idle")
			}
		}
	}
}

// repeated is the names of the steps whose side effect happened more than once without being undone.
func repeated(names []string, o outcome) string {
	var found []string
	for s := 0; s < len(names); s++ {
		if o.runs[s]-o.undone[s] > 1 {
			found = append(found, names[s])
		}
	}
	return strings.Join(found, ", ")
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Replayed from the log")
	t.Legend("done", "Logged")
	t.Legend("rejected", "Side effect repeated")
	names := input.Get("steps").Strs()
	var crashes []crash
	for _, c := range input.Get("crashes").Items() {
		crashes = append(crashes, crash{c.At(0).Int(), c.At(1).Str()})
	}
	plain := t.Table("without log", names, []string{"runs", "result"})
	twice := repeated(names, runWorkflow(t, names, plain, nil, crashes, -1, 0))
	if twice != "" {
		t.Note("Without a log, the restart repeated the side effects of: " + twice)
	}
	rewindAfter := input.Get("rewind_after").Int()
	columns := []string{"runs", "result"}
	if rewindAfter >= 0 {
		columns = []string{"runs", "result", "undone"}
	}
	durable := t.Table("with log", names, columns)
	log := t.Table("log", []string{}, []string{"result"})
	twice = repeated(names, runWorkflow(t, names, durable, log, crashes, rewindAfter, input.Get("rewind_to").Int()))
	if twice != "" {
		t.Note("Even with the log, this ran twice: " + twice +
			". The crash fell between its side effect and its log record, so the step must be safe to repeat")
	} else if rewindAfter < 0 {
		t.Note("With the log, every side effect happened exactly once")
	}
}
