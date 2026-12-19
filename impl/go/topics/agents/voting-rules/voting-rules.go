// Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
// rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
// candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
// the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
// other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
// candidate listed first.
//
// No language model runs here: the judges' rankings are given in the input.
package votingrules

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	plurality = 0
	bordaCol  = 1
	runoffCol = 2
	pairwise  = 3 // columns of the scores table
)

var ordinals = []string{"1st", "2nd", "3rd", "4th", "5th", "6th"}

// best is the candidate with the highest score among those given; ties go to the one listed first.
func best(scores []int, candidates []int) int {
	winner := candidates[0]
	for _, c := range candidates {
		if scores[c] > scores[winner] {
			winner = c
		}
	}
	return winner
}

type election struct {
	t        *algoviz.Tracer
	names    []string
	counts   []int   // how many judges cast each kind of ballot
	rankings [][]int // each ballot's candidates, best first
	judges   int
	ballots  *algoviz.Grid
	scores   *algoviz.Grid
	marked   [][2]int // ballot cells that carry a mark
	beaten   []bool   // has some candidate beaten this one head to head?
}

func newElection(names []string, counts []int, rankings [][]int, extra []string, t *algoviz.Tracer) *election {
	e := &election{t: t, names: names, counts: counts, rankings: rankings}
	total := 0
	rows := []string{}
	for _, n := range counts {
		total += n
		if n > 1 {
			rows = append(rows, strconv.Itoa(n)+" judges")
		} else {
			rows = append(rows, strconv.Itoa(n)+" judge")
		}
	}
	e.judges = total
	e.ballots = t.Table("ballots", rows, ordinals[:len(names)])
	for b := 0; b < len(rankings); b++ {
		for place := 0; place < len(rankings[b]); place++ {
			e.ballots.SetText(b, place, names[rankings[b][place]])
		}
	}
	columns := []string{"plurality", "Borda", "runoff", "pairwise wins"}
	columns = append(columns, extra...)
	e.scores = t.Table("scores", names, columns)
	return e
}

// firstChoices counts each ballot for its highest-ranked candidate still in the running.
func (e *election) firstChoices(remaining []int, column int) []int {
	tally := make([]int, len(e.names))
	for _, c := range remaining {
		e.scores.Set(c, column, 0)
	}
	for b := 0; b < len(e.rankings); b++ {
		ranking := e.rankings[b]
		place := 0
		for !slices.Contains(remaining, ranking[place]) {
			place++
		}
		top := ranking[place]
		e.markBallot(b, place, "frontier")
		tally[top] += e.counts[b]
		e.scores.Set(top, column, tally[top])
	}
	return tally
}

func (e *election) plurality(remaining []int, column int) int {
	tally := e.firstChoices(remaining, column)
	winner := best(tally, remaining)
	e.scores.Mark(winner, column, "done")
	return winner
}

func (e *election) borda() int {
	m := len(e.names)
	points := make([]int, m)
	for c := 0; c < m; c++ {
		e.scores.Set(c, bordaCol, 0)
	}
	for b := 0; b < len(e.rankings); b++ {
		for place := 0; place < m-1; place++ { // the last place earns nothing
			c := e.rankings[b][place]
			points[c] += e.counts[b] * (m - 1 - place)
			e.scores.Set(c, bordaCol, points[c])
		}
	}
	everyone := []int{}
	for c := 0; c < m; c++ {
		everyone = append(everyone, c)
	}
	winner := best(points, everyone)
	e.scores.Mark(winner, bordaCol, "done")
	return winner
}

func (e *election) instantRunoff() int {
	remaining := []int{}
	for c := 0; c < len(e.names); c++ {
		remaining = append(remaining, c)
	}
	round := 1
	for {
		e.t.Set("runoff round", round)
		tally := e.firstChoices(remaining, runoffCol)
		leader := best(tally, remaining)
		if 2*tally[leader] > e.judges || len(remaining) == 1 {
			e.scores.Mark(leader, runoffCol, "done")
			e.t.Note("Runoff round " + strconv.Itoa(round) + ": " + e.names[leader] + " has " +
				strconv.Itoa(tally[leader]) + " of " + strconv.Itoa(e.judges) + " first choices, a majority")
			return leader
		}
		loser := remaining[0]
		for _, c := range remaining {
			if tally[c] <= tally[loser] {
				loser = c // the fewest first choices; a tie removes the one listed last
			}
		}
		if i := slices.Index(remaining, loser); i >= 0 {
			remaining = slices.Delete(remaining, i, i+1)
		}
		e.scores.SetText(loser, runoffCol, "out "+strconv.Itoa(round))
		e.scores.Mark(loser, runoffCol, "rejected")
		for b := 0; b < len(e.rankings); b++ {
			e.markBallot(b, slices.Index(e.rankings[b], loser), "rejected")
		}
		e.t.Note("Runoff round " + strconv.Itoa(round) + ": no majority, so " + e.names[loser] +
			", with the fewest first choices (" + strconv.Itoa(tally[loser]) +
			"), is removed and its ballots go to their next choice")
		round++
	}
}

// condorcet fills in the head-to-head table and returns the candidate who beats every other, or -1.
func (e *election) condorcet(pairs *algoviz.Grid) int {
	m := len(e.names)
	wins := make([]int, m)
	e.beaten = make([]bool, m)
	for a := 0; a < m; a++ {
		for b := 0; b < m; b++ {
			if a == b {
				pairs.SetText(a, b, "-")
				continue
			}
			prefer := 0
			for k := 0; k < len(e.rankings); k++ {
				if slices.Index(e.rankings[k], a) < slices.Index(e.rankings[k], b) {
					prefer += e.counts[k]
				}
			}
			pairs.Set(a, b, prefer)
			if 2*prefer > e.judges {
				pairs.Mark(a, b, "done")
				wins[a]++
				e.beaten[b] = true
			}
		}
		e.scores.Set(a, pairwise, wins[a])
	}
	for a := 0; a < m; a++ {
		if wins[a] == m-1 {
			e.scores.Mark(a, pairwise, "done")
			return a
		}
	}
	return -1
}

func (e *election) markBallot(b, place int, state string) {
	e.ballots.Mark(b, place, state)
	for _, cell := range e.marked {
		if cell[0] == b && cell[1] == place {
			return
		}
	}
	e.marked = append(e.marked, [2]int{b, place})
}

func (e *election) clearBallotMarks() {
	for _, cell := range e.marked {
		e.ballots.Mark(cell[0], cell[1], "idle")
	}
	e.marked = nil
}

// elect finds the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a spoiler,
// first find the plurality winner as if that candidate had not stood.
func elect(names []string, counts []int, rankings [][]int, spoiler int, t *algoviz.Tracer) []int {
	extra := []string{}
	if spoiler >= 0 {
		extra = []string{"plurality without " + names[spoiler]}
	}
	el := newElection(names, counts, rankings, extra, t)
	everyone := []int{}
	for c := 0; c < len(names); c++ {
		everyone = append(everyone, c)
	}
	before := -1
	if spoiler >= 0 {
		without := []int{}
		for _, c := range everyone {
			if c != spoiler {
				without = append(without, c)
			}
		}
		before = el.plurality(without, pairwise+1)
		t.Set("plurality winner", names[before])
		t.Note("Without " + names[spoiler] + ", plurality elects " + names[before])
		el.clearBallotMarks()
	}
	pluralityWinner := el.plurality(everyone, plurality)
	t.Set("plurality winner", names[pluralityWinner])
	if spoiler >= 0 && pluralityWinner != before {
		t.Note("With " + names[spoiler] + " standing, plurality elects " + names[pluralityWinner] +
			": a candidate who cannot win has changed the winner by splitting first choices")
	}
	el.clearBallotMarks()
	borda := el.borda()
	t.Set("Borda winner", names[borda])
	runoff := el.instantRunoff()
	t.Set("runoff winner", names[runoff])
	el.clearBallotMarks()
	pairs := t.Table("head to head", names, names)
	condorcet := el.condorcet(pairs)
	summary := "Plurality elects " + names[pluralityWinner] + ", the Borda count " + names[borda] + ", instant runoff " +
		names[runoff]
	if condorcet >= 0 {
		t.Set("Condorcet winner", names[condorcet])
		t.Note(summary + "; " + names[condorcet] + " beats every other candidate head to head")
	} else if allBeaten(el.beaten) {
		t.Set("Condorcet winner", "none")
		t.Note(summary + ". Every candidate loses to some other head to head: the majorities form a cycle and " +
			"there is no Condorcet winner")
	} else {
		t.Set("Condorcet winner", "none")
		t.Note(summary + ". No candidate beats every other head to head, since some pairs tie, so there is no " +
			"Condorcet winner")
	}
	return []int{pluralityWinner, borda, runoff, condorcet}
}

func allBeaten(beaten []bool) bool {
	for _, b := range beaten {
		if !b {
			return false
		}
	}
	return true
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Counted")
	t.Legend("done", "Wins")
	t.Legend("rejected", "Eliminated")
	names := input.Get("candidates").Strs()
	var counts []int
	var rankings [][]int
	for _, ballot := range input.Get("ballots").Items() {
		counts = append(counts, ballot.Get("count").Int())
		ranking := []int{}
		text := ballot.Get("ranking").Str()
		for i := 0; i < len(text); i++ {
			ranking = append(ranking, slices.Index(names, text[i:i+1]))
		}
		rankings = append(rankings, ranking)
	}
	spoiler := -1
	if input.Has("spoiler") {
		spoiler = slices.Index(names, input.Get("spoiler").Str())
	}
	elect(names, counts, rankings, spoiler, t)
}
