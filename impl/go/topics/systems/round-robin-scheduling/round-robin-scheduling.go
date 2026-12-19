// Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
// goes to the back of the queue.
package roundrobinscheduling

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

// job is a job: when it arrives and how many units of CPU time it needs.
type job struct {
	arrival int
	burst   int
}

// finishTime is when the last job finishes: the CPU idles only while no job has arrived.
func finishTime(jobs []job) int {
	sorted := slices.Clone(jobs)
	slices.SortStableFunc(sorted, func(a, b job) int {
		return cmp.Or(cmp.Compare(a.arrival, b.arrival), cmp.Compare(a.burst, b.burst))
	})
	time := 0
	for _, j := range sorted {
		time = max(time, j.arrival) + j.burst
	}
	return time
}

// admit lets jobs that arrive at this time join the back of the ready queue, in input order.
func admit(jobs []job, time int, ready *algoviz.Queue[int]) {
	for j := 0; j < len(jobs); j++ {
		if jobs[j].arrival == time {
			ready.Push(j + 1)
		}
	}
}

// roundRobin runs every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
// how much work it has left. Return each job's completion time.
func roundRobin(jobs []job, quantum int, t *algoviz.Tracer) []int {
	n := len(jobs)
	var names []string
	for j := 0; j < n; j++ {
		names = append(names, "P"+strconv.Itoa(j+1))
	}
	times := []string{}
	for time := 0; time < finishTime(jobs); time++ {
		times = append(times, strconv.Itoa(time))
	}
	gantt := t.Table("gantt", names, times)
	ready := t.Queue("ready")
	remaining := make([]int, n)
	for j := 0; j < n; j++ {
		remaining[j] = jobs[j].burst
	}
	completion := make([]int, n)
	time := 0
	finished := 0
	last := -1 // the job that ran most recently
	switches := 0
	t.Set("context switches", switches)
	admit(jobs, time, ready)
	for finished < n {
		if ready.Empty() {
			time++ // nothing is ready: the CPU idles
			admit(jobs, time, ready)
			continue
		}
		job := ready.Pop() - 1
		if last >= 0 && last != job {
			switches++ // save one job's registers, load another's
			t.Set("context switches", switches)
		}
		last = job

		slice := min(quantum, remaining[job])
		for unit := 0; unit < slice; unit++ {
			remaining[job]--
			gantt.Set(job, time, remaining[job])
			gantt.Mark(job, time, "visited")
			time++
			admit(jobs, time, ready) // a job arriving now queues ahead of the one being preempted
		}

		if remaining[job] > 0 {
			ready.Push(job + 1) // the quantum is used up: back of the queue
		} else {
			gantt.Mark(job, time-1, "done")
			completion[job] = time
			finished++
		}
	}

	total := 0
	for j := 0; j < n; j++ {
		total += completion[j] - jobs[j].arrival
	}
	t.Set("average turnaround", float64(total)/float64(n))
	return completion
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	quantum := input.Get("quantum").Int()
	t.Set("quantum", quantum)
	var jobs []job
	for _, j := range input.Get("jobs").Items() {
		jobs = append(jobs, job{j.At(0).Int(), j.At(1).Int()})
	}
	roundRobin(jobs, quantum, t)
}
