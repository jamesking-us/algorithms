// Saga with compensation: an action made of steps in separate systems that share no transaction. Every
// step has a compensating action that undoes it. When a step fails, the steps already done are undone in
// reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
// be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
// belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
// script says which calls fail.
package sagacompensation

import (
	"strconv"
	"strings"

	"algoviz"
)

const (
	stateCol  = 0 // the columns of the saga's table
	effectCol = 1
	triesCol  = 2
	resultCol = 0 // the column of the log
)

// step is a step, the name of its compensation ("" if it has none), and the script of the compensation's
// first attempts: "error" fails before doing anything, "lost" undoes the step but loses the reply.
type step struct {
	name      string
	undo      string
	undoFails []string
}

// runSaga runs the steps in order; step `failAt` fails (-1: none does). On a failure, compensate the steps
// done so far, last first. It returns how the saga ended ("completed", "compensated" or "inconsistent")
// and, for every step, whether its effect is in the world (1) or not (0).
func runSaga(saga, log *algoviz.Grid, t *algoviz.Tracer, steps []step, failAt, maxTries int) (string, []int) {
	n := len(steps)
	effect := make([]int, n)
	done := 0
	for s := 0; s < n; s++ {
		row := log.AddRow(steps[s].name)
		if s == failAt {
			log.SetText(row, resultCol, "fail")
			log.Mark(row, resultCol, "rejected")
			saga.SetText(s, stateCol, "fail")
			saga.Mark(s, stateCol, "rejected")
			break
		}
		effect[s] = 1
		done++
		log.SetText(row, resultCol, "ok")
		saga.SetText(s, stateCol, "done")
		saga.Mark(s, stateCol, "done")
		saga.Set(s, effectCol, 1)
	}
	if done == n {
		return "completed", effect
	}
	stepsDone := " steps"
	if done == 1 {
		stepsDone = " step"
	}
	t.Note("\"" + steps[failAt].name + "\" failed: there is no transaction to roll back, so the " + strconv.Itoa(done) +
		stepsDone + " already done must be undone one by one, last first")
	clean := true
	for s := done - 1; s >= 0; s-- {
		st := steps[s]
		if st.undo == "" {
			clean = false
			saga.SetText(s, stateCol, "kept")
			saga.Mark(s, stateCol, "target")
			t.Note("\"" + st.name + "\" has no compensation: its effect stays although the saga is being undone")
			continue
		}
		tries := 0
		undone := false
		for !undone && tries < maxTries {
			tries++
			saga.Set(s, triesCol, tries)
			row := log.AddRow("undo: " + st.undo)
			fate := "ok"
			if tries <= len(st.undoFails) {
				fate = st.undoFails[tries-1]
			}
			if fate == "error" { // the compensation did nothing
				log.SetText(row, resultCol, "fail")
				log.Mark(row, resultCol, "rejected")
				continue
			}
			if effect[s] == 1 {
				effect[s] = 0
				saga.Set(s, effectCol, 0)
			}
			if fate == "lost" { // the step is undone, but the saga was not told
				log.SetText(row, resultCol, "lost")
				log.Mark(row, resultCol, "frontier")
				t.Note("\"" + st.undo + "\" worked but its reply was lost. The saga cannot tell, so it runs the " +
					"compensation again: undoing what is already undone must count as success")
				continue
			}
			undone = true
			log.SetText(row, resultCol, "ok")
			saga.SetText(s, stateCol, "undo")
			saga.Mark(s, stateCol, "visited")
		}
		if !undone {
			clean = false
			saga.SetText(s, stateCol, "help")
			saga.Mark(s, stateCol, "rejected")
			t.Note("\"" + st.undo + "\" did not succeed in " + strconv.Itoa(maxTries) +
				" tries: the saga stops retrying and a person must finish the clean-up")
		}
	}
	if clean {
		return "compensated", effect
	}
	return "inconsistent", effect
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Done")
	t.Legend("rejected", "Failed")
	t.Legend("visited", "Compensated")
	t.Legend("frontier", "Reply lost")
	t.Legend("target", "Cannot be undone")
	var steps []step
	var names []string
	for _, item := range input.Get("steps").Items() {
		steps = append(steps, step{item.Get("name").Str(), item.Get("undo").Str(), item.Get("undo_fails").Strs()})
		names = append(names, item.Get("name").Str())
	}
	saga := t.Table("saga", names, []string{"state", "effect", "undo tries"})
	log := t.Table("log", []string{}, []string{"result"})
	outcome, effect := runSaga(saga, log, t, steps, input.Get("fail_at").Int(), input.Get("max_tries").Int())
	switch outcome {
	case "completed":
		t.Note("All " + strconv.Itoa(len(names)) + " steps succeeded: the saga is complete and nothing had to be undone")
	case "compensated":
		t.Note("Every completed step has been compensated: the systems are back where they started")
	default:
		var left []string
		for s := 0; s < len(names); s++ {
			if effect[s] == 1 {
				left = append(left, names[s])
			}
		}
		still := "nothing, but the saga could not confirm it"
		if len(left) > 0 {
			still = strings.Join(left, ", ")
		}
		t.Note("The saga failed and its clean-up is not finished. Still in effect: " + still)
	}
}
