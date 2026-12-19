// CPU scheduling: first come first served, shortest job first and shortest remaining time
// first, run on the same jobs and drawn as one Gantt chart.
package cpuscheduling

import (
	"cmp"
	"slices"
	"strconv"

	"algoviz"
)

var policies = []string{"FCFS", "SJF", "SRTF"}

// job is a job: when it arrives and how many units of CPU time it needs.
type job struct {
	arrival int
	burst   int
}

// finishTime is when the last job finishes. None of the three policies idles while a job is waiting,
// so it is the same for all of them.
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

// priority is the key the ready queue is ordered by: what each policy means by "next".
func priority(policy string, arrival, burst, remaining int) int {
	switch policy {
	case "FCFS":
		return arrival
	case "SJF":
		return burst
	default:
		return remaining
	}
}

// schedule runs every job to completion under policy number row, one time unit at a time, writing
// the job that holds the CPU into that row of the Gantt chart and each job's times into that
// column of the two tables. Return each job's waiting time.
func schedule(jobs []job, row int, gantt, waiting, turnarounds *algoviz.Grid, ready *algoviz.PriorityQueue[int],
	t *algoviz.Tracer) []int {
	policy := policies[row]
	n := len(jobs)
	remaining := make([]int, n)
	for j := 0; j < n; j++ {
		remaining[j] = jobs[j].burst
	}
	waits := make([]int, n)
	time := 0
	running := -1 // the job on the CPU, or -1
	finished := 0
	for finished < n {
		for j := 0; j < n; j++ {
			if jobs[j].arrival == time { // job j arrives: it joins the ready queue
				ready.Push(j+1, float64(priority(policy, jobs[j].arrival, jobs[j].burst, remaining[j])))
			}
		}
		// Only SRTF takes the CPU away from a running job, and only for strictly less work left.
		if running >= 0 && policy == "SRTF" && !ready.Empty() && ready.MinPriority() < float64(remaining[running]) {
			t.Note("The front of the ready queue needs " + strconv.Itoa(int(ready.MinPriority())) + " units, fewer than the " +
				strconv.Itoa(remaining[running]) + " P" + strconv.Itoa(running+1) + " has left: preempt P" +
				strconv.Itoa(running+1))
			ready.Push(running+1, float64(remaining[running]))
			running = -1
		}
		if running < 0 && !ready.Empty() {
			running = ready.Pop() - 1
		}
		if running < 0 {
			time++ // nothing has arrived: the CPU idles
			continue
		}

		gantt.Set(row, time, running+1)
		gantt.Mark(row, time, "visited")
		remaining[running]--
		time++
		if remaining[running] == 0 {
			turnaround := time - jobs[running].arrival
			waits[running] = turnaround - jobs[running].burst // time spent ready but not running
			gantt.Mark(row, time-1, "done")
			waiting.Set(running, row, waits[running])
			turnarounds.Set(running, row, turnaround)
			finished++
			running = -1
		}
	}
	sum := 0
	for _, w := range waits {
		sum += w
	}
	t.Set(policy+" average wait", float64(sum)/float64(n))
	return waits
}

// compare schedules the jobs under each policy in turn. Return the waiting times, one array per policy.
func compare(jobs []job, t *algoviz.Tracer) [][]int {
	n := len(jobs)
	var described []string
	var names []string
	for j := 0; j < n; j++ {
		described = append(described, "P"+strconv.Itoa(j+1)+" arrives at "+strconv.Itoa(jobs[j].arrival)+", needs "+
			strconv.Itoa(jobs[j].burst))
		names = append(names, "P"+strconv.Itoa(j+1))
	}
	waiting := t.Table("waiting time", described, policies)
	turnarounds := t.Table("turnaround time", names, policies)
	times := []string{}
	for time := 0; time < finishTime(jobs); time++ {
		times = append(times, strconv.Itoa(time))
	}
	gantt := t.Table("gantt", policies, times)
	ready := t.PriorityQueue("ready")

	var waits [][]int
	explanations := []string{
		"First come, first served: the ready queue is ordered by arrival time",
		"Shortest job first: ordered by burst length, and a running job is never interrupted",
		"Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
	}
	for row := 0; row < len(policies); row++ {
		t.Note(explanations[row])
		waits = append(waits, schedule(jobs, row, gantt, waiting, turnarounds, ready, t))
	}
	return waits
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var jobs []job
	for _, j := range input.Get("jobs").Items() {
		jobs = append(jobs, job{j.At(0).Int(), j.At(1).Int()})
	}
	compare(jobs, t)
}
