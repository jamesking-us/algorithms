// Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
// A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
// stays where it is; every so often all jobs are boosted back to the top.
package multilevelfeedbackqueue

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

// job is a job: when it arrives, its CPU bursts, and how long it waits for I/O between each two.
type job struct {
	arrival int
	bursts  []int
	io      int
}

// horizon is time enough for every job to finish: the CPU only idles before the last arrival or
// while some job waits for I/O.
func horizon(jobs []job) int {
	total := 0
	for _, j := range jobs {
		total = max(total, j.arrival)
	}
	for _, j := range jobs {
		sum := 0
		for _, b := range j.bursts {
			sum += b
		}
		total += sum + j.io*(len(j.bursts)-1)
	}
	return total
}

// mlfq runs every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
// the queue it was taken from. A boost every boost units (0 for never) lifts every job
// to queue 0. Return each job's completion time.
func mlfq(jobs []job, quanta []int, boost, columns int, t *algoviz.Tracer) []int {
	n := len(jobs)
	levels := len(quanta)
	var names []string
	for j := 0; j < n; j++ {
		names = append(names, "P"+strconv.Itoa(j+1))
	}
	times := []string{}
	for time := 0; time < columns; time++ {
		times = append(times, strconv.Itoa(time))
	}
	gantt := t.Table("gantt", names, times)
	var queues []*algoviz.Queue[int]
	for k := 0; k < levels; k++ {
		queues = append(queues, t.Queue("queue "+strconv.Itoa(k)))
	}
	level := make([]int, n) // the queue each job belongs to
	burst := make([]int, n) // which of its CPU bursts each job is on
	left := make([]int, n)  // units left in the current burst
	for j := 0; j < n; j++ {
		left[j] = jobs[j].bursts[0]
	}
	wake := make([]int, n) // when a job waiting for I/O becomes ready again, or -1
	for j := range wake {
		wake[j] = -1
	}
	completion := make([]int, n)
	time := 0
	finished := 0
	running := -1 // the job on the CPU, or -1
	used := 0     // units of its quantum the running job has used
	for finished < n {
		if boost > 0 && time > 0 && time%boost == 0 {
			t.Note("Time " + strconv.Itoa(time) + ": priority boost, every job goes back to queue 0")
			for k := 1; k < levels; k++ {
				for !queues[k].Empty() {
					lifted := queues[k].Pop()
					queues[0].Push(lifted)
				}
			}
			for j := range level {
				level[j] = 0
			}
			used = 0
		}
		for j := 0; j < n; j++ {
			if jobs[j].arrival == time || wake[j] == time { // arrives, or its I/O is done
				wake[j] = -1
				queues[level[j]].Push(j + 1)
			}
		}
		// A job in a higher queue takes the CPU at once; the running job keeps its queue.
		if running >= 0 {
			for k := 0; k < level[running]; k++ {
				if !queues[k].Empty() {
					t.Note("A job is waiting in queue " + strconv.Itoa(k) + ", above P" + strconv.Itoa(running+1) +
						": preempt P" + strconv.Itoa(running+1))
					queues[level[running]].Push(running + 1)
					running = -1
					break
				}
			}
		}
		if running < 0 {
			for k := 0; k < levels; k++ {
				if !queues[k].Empty() {
					running = queues[k].Pop() - 1
					used = 0
					break
				}
			}
		}
		if running < 0 {
			time++ // every job is waiting for I/O or has not arrived
			continue
		}

		gantt.Set(running, time, level[running])
		gantt.Mark(running, time, "visited")
		left[running]--
		used++
		time++
		j := jobs[running]
		if left[running] == 0 {
			burst[running]++
			if burst[running] == len(j.bursts) {
				gantt.Mark(running, time-1, "done")
				completion[running] = time
				finished++
			} else {
				// It gives up the CPU to wait for I/O, so it stays in its queue.
				left[running] = j.bursts[burst[running]]
				wake[running] = time + j.io
				if burst[running] == 1 {
					t.Note("P" + strconv.Itoa(running+1) + " stops to wait for I/O, so it stays in queue " +
						strconv.Itoa(level[running]))
				}
			}
			running = -1
		} else if used == quanta[level[running]] {
			if level[running] < levels-1 {
				level[running]++
				t.Note("P" + strconv.Itoa(running+1) + " used its whole quantum of " + strconv.Itoa(used) +
					": down to queue " + strconv.Itoa(level[running]))
			}
			queues[level[running]].Push(running + 1)
			running = -1
		}
	}
	return completion
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var jobs []job
	for _, j := range input.Get("jobs").Items() {
		bursts := j.Get("bursts").Ints()
		jobs = append(jobs, job{j.Get("arrival").Int(), bursts, j.Get("io").Int()})
	}
	quanta := input.Get("quanta").Ints()
	boost := input.Get("boost").Int()
	var shown []string
	for _, q := range quanta {
		shown = append(shown, strconv.Itoa(q))
	}
	t.Set("quanta", strings.Join(shown, " "))
	if boost > 0 {
		t.Set("boost every", boost)
	} else {
		t.Set("boost every", "never")
	}
	// A first run that records nothing finds how many time units the chart needs.
	completion := mlfq(jobs, quanta, boost, horizon(jobs), algoviz.Silent())
	end := 0
	if len(completion) > 0 {
		end = slices.Max(completion)
	}
	mlfq(jobs, quanta, boost, end, t)
}
