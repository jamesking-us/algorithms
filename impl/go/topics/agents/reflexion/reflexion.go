// Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
// written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
// the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
// is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
// and the evaluator is code that reports the first step that went wrong.
package reflexion

import (
	"slices"
	"strconv"

	"algoviz"
)

const (
	right    = 0 // the two ways to do a step
	wrong    = 1
	noLesson = -1
)

// lessonMemory is the lessons kept between attempts, oldest first. A lesson says which way of doing one step to
// avoid. A new lesson about a step replaces the old one, and when there are more than `capacity`
// lessons (0 for no limit) the oldest is dropped.
type lessonMemory struct {
	capacity int
	steps    []int // the step each lesson is about
	avoid    []int // the way it says to avoid
	rows     []int // where each lesson is shown
}

func newMemory(capacity int) *lessonMemory {
	return &lessonMemory{capacity: capacity}
}

func (m *lessonMemory) size() int {
	return len(m.steps)
}

// lessonFor is which way the memory says to avoid at this step, or noLesson.
func (m *lessonMemory) lessonFor(step int) int {
	for k := 0; k < len(m.steps); k++ {
		if m.steps[k] == step {
			return m.avoid[k]
		}
	}
	return noLesson
}

// learn adds a lesson. Return the rows of the lessons that had to go to make room for it.
func (m *lessonMemory) learn(step, way, row int) []int {
	var dropped []int
	for k := 0; k < len(m.steps); k++ {
		if m.steps[k] == step {
			dropped = append(dropped, m.rows[k])
			m.forget(k)
			break
		}
	}
	m.steps = append(m.steps, step)
	m.avoid = append(m.avoid, way)
	m.rows = append(m.rows, row)
	if m.capacity > 0 && len(m.steps) > m.capacity {
		dropped = append(dropped, m.rows[0])
		m.forget(0)
	}
	return dropped
}

func (m *lessonMemory) forget(k int) {
	m.steps = slices.Delete(m.steps, k, k+1)
	m.avoid = slices.Delete(m.avoid, k, k+1)
	m.rows = slices.Delete(m.rows, k, k+1)
}

// scriptedAttempt is the stand-in for the agent: at every step it takes the wrong way with the step's
// chance, unless a lesson rules one of the two ways out, in which case it takes the other. `memory` may
// be nil.
func scriptedAttempt(pulls []int, memory *lessonMemory, prng *algoviz.Prng) []int {
	choices := make([]int, len(pulls))
	for step := 0; step < len(pulls); step++ {
		tempted := prng.NextInt(100) < pulls[step]
		lesson := noLesson
		if memory != nil {
			lesson = memory.lessonFor(step)
		}
		if lesson == wrong {
			choices[step] = right
		} else if lesson == right {
			choices[step] = wrong
		} else if tempted {
			choices[step] = wrong
		} else {
			choices[step] = right
		}
	}
	return choices
}

// evaluate is the evaluator: the first step done the wrong way (-1 for a pass), and the way to avoid
// there. With `errorRate` percent chance it blames a step that was done right instead.
func evaluate(choices []int, errorRate int, prng *algoviz.Prng) (int, int) {
	first := -1
	for step := 0; step < len(choices); step++ {
		if choices[step] == wrong {
			first = step
			break
		}
	}
	if first < 0 {
		return -1, right
	}
	if errorRate > 0 && prng.NextInt(100) < errorRate {
		var innocent []int
		for step := 0; step < len(choices); step++ {
			if choices[step] == right {
				innocent = append(innocent, step)
			}
		}
		if len(innocent) > 0 {
			return innocent[prng.NextInt(len(innocent))], right
		}
	}
	return first, wrong
}

// episode is one run of the loop, untraced. Return the attempt that passed, or 0 if none did.
func episode(pulls []int, withLessons bool, capacity, errorRate, maxAttempts int, prng *algoviz.Prng) int {
	var memory *lessonMemory
	if withLessons {
		memory = newMemory(capacity)
	}
	for attempt := 1; attempt <= maxAttempts; attempt++ {
		choices := scriptedAttempt(pulls, memory, prng)
		step, avoid := evaluate(choices, errorRate, prng)
		if step < 0 {
			return attempt
		}
		if memory != nil {
			memory.learn(step, avoid, 0)
		}
	}
	return 0
}

func lessonText(names, pitfalls []string, step, avoid int) string {
	if avoid == wrong {
		return names[step] + ": avoid \"" + pitfalls[step] + "\""
	}
	return names[step] + ": do it another way"
}

// showEpisode is the same loop as `episode`, shown attempt by attempt.
func showEpisode(names, pitfalls []string, pulls []int, withLessons bool, capacity, errorRate, maxAttempts int,
	prng *algoviz.Prng, t *algoviz.Tracer) int {
	attempts := t.Table("attempts", []string{}, names)
	var lessons *algoviz.Grid
	if withLessons {
		lessons = t.Table("lessons", []string{}, []string{"attempt"})
	}
	var memory *lessonMemory
	if withLessons {
		memory = newMemory(capacity)
	}
	for attempt := 1; attempt <= maxAttempts; attempt++ {
		t.Set("attempt", attempt)
		choices := scriptedAttempt(pulls, memory, prng)
		row := attempts.AddRow("attempt " + strconv.Itoa(attempt))
		for step := 0; step < len(names); step++ {
			if choices[step] == right {
				attempts.SetText(row, step, "ok")
				attempts.Mark(row, step, "done")
			} else {
				attempts.SetText(row, step, "bad")
				attempts.Mark(row, step, "target")
			}
		}
		step, avoid := evaluate(choices, errorRate, prng)
		if step < 0 {
			t.Note("Attempt " + strconv.Itoa(attempt) + " passes: every step is done the right way")
			return attempt
		}
		attempts.Mark(row, step, "pivot")
		if memory == nil || lessons == nil {
			continue
		}
		lessonRow := lessons.AddRow(lessonText(names, pitfalls, step, avoid))
		lessons.Set(lessonRow, 0, attempt)
		if avoid == right {
			lessons.Mark(lessonRow, 0, "path")
			t.Note("The evaluator blames \"" + names[step] +
				"\", which was done right. The lesson it leaves will push the next attempts into the pitfall " +
				"there")
		}
		for _, dropped := range memory.learn(step, avoid, lessonRow) {
			lessons.Mark(dropped, 0, "frontier")
		}
		t.Set("lessons in memory", memory.size())
	}
	t.Note("None of the " + strconv.Itoa(maxAttempts) + " attempts passes")
	return 0
}

// compare runs many episodes both ways, each pair from the same random draws, and charts the share solved
// within 1, 2, ... attempts. It returns how many episodes each way solved in the end.
func compare(pulls []int, capacity, errorRate, maxAttempts, episodes int, prng *algoviz.Prng,
	chart *algoviz.Plot) (int, int) {
	solvedLessons := make([]int, maxAttempts+1) // solvedLessons[k]: episodes that passed on attempt k
	solvedBlind := make([]int, maxAttempts+1)
	for e := 0; e < episodes; e++ {
		seed := prng.NextInt(1000000000)
		solvedLessons[episode(pulls, true, capacity, errorRate, maxAttempts, algoviz.NewPrng(uint64(seed)))]++
		solvedBlind[episode(pulls, false, capacity, errorRate, maxAttempts, algoviz.NewPrng(uint64(seed)))]++
	}
	withinLessons := 0
	withinBlind := 0
	for k := 1; k <= maxAttempts; k++ {
		withinLessons += solvedLessons[k]
		withinBlind += solvedBlind[k]
		chart.Add("with lessons", float64(k), 100.0*float64(withinLessons)/float64(episodes))
		chart.Add("blind retries", float64(k), 100.0*float64(withinBlind)/float64(episodes))
	}
	return withinLessons, withinBlind
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Done right")
	t.Legend("target", "Pitfall")
	t.Legend("pivot", "Blamed by the evaluator")
	t.Legend("path", "Wrong lesson")
	t.Legend("frontier", "No longer in memory")
	steps := input.Get("steps")
	var names []string
	var pitfalls []string
	pulls := make([]int, steps.Len())
	for i := 0; i < steps.Len(); i++ {
		names = append(names, steps.At(i).Get("name").Str())
		pitfalls = append(pitfalls, steps.At(i).Get("pitfall").Str())
		pulls[i] = steps.At(i).Get("pull").Int()
	}
	withLessons := input.Get("mode").Str() == "lessons"
	capacity := input.Get("capacity").Int()
	errorRate := input.Get("evaluator_error").Int()
	maxAttempts := input.Get("max_attempts").Int()
	episodes := input.Get("episodes").Int()
	seed := uint64(input.Get("seed").Int())
	showEpisode(names, pitfalls, pulls, withLessons, capacity, errorRate, maxAttempts, algoviz.NewPrng(seed), t)
	chart := t.Plot("solved within this many attempts", []string{"with lessons", "blind retries"},
		"attempts", "percent of episodes")
	lessonsSolved, blindSolved := compare(pulls, capacity, errorRate, maxAttempts, episodes, algoviz.NewPrng(seed), chart)
	t.Set("solved with lessons", strconv.Itoa(lessonsSolved)+" of "+strconv.Itoa(episodes))
	t.Set("solved by blind retries", strconv.Itoa(blindSolved)+" of "+strconv.Itoa(episodes))
	t.Note("Over " + strconv.Itoa(episodes) + " episodes of up to " + strconv.Itoa(maxAttempts) +
		" attempts, the loop with lessons solves " + strconv.Itoa(lessonsSolved) + " and blind retries solve " +
		strconv.Itoa(blindSolved) + ". Each pair of episodes starts from the same random draws")
}
