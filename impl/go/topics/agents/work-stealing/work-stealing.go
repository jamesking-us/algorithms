// Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
// front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
// another worker at random and steals the task at the back of that worker's queue. The same workload is
// then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
// stand-ins: each takes its given number of time units and may spawn further tasks when it ends.
package workstealing

import (
	"strconv"

	"algoviz"
)

// deque is a worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner
// pushes and takes at the other end. Slots count from the right-hand side of the row, so the front of the
// queue is its left-most task.
type deque struct {
	table  *algoviz.Grid
	row    int
	tasks  []int // back first
	back   int   // the slot of the task at the back
	widest int   // the most slots ever in use
}

func (d *deque) isEmpty() bool {
	return len(d.tasks) == 0
}

func (d *deque) column(slot int) int {
	return d.table.Cols() - 1 - slot
}

func (d *deque) pushFront(task int) {
	if len(d.tasks) == 0 {
		d.back = 0 // an empty queue starts again at the edge
	}
	slot := d.back + len(d.tasks)
	d.tasks = append(d.tasks, task)
	d.widest = max(d.widest, slot+1)
	d.table.Set(d.row, d.column(slot), task+1)
}

func (d *deque) takeFront() int {
	task := d.tasks[len(d.tasks)-1]
	d.tasks = d.tasks[:len(d.tasks)-1]
	d.table.Clear(d.row, d.column(d.back+len(d.tasks)))
	return task
}

func (d *deque) stealBack() int {
	d.table.Get(d.row, d.column(d.back)) // the thief looks at the far end of the queue
	d.table.Clear(d.row, d.column(d.back))
	d.back++
	task := d.tasks[0]
	d.tasks = d.tasks[1:]
	return task
}

// workload is the tasks' durations, the tasks each spawns when it ends, each worker's tasks at the start
// (front first), and the seed of the thieves' choices.
type workload struct {
	durations []int
	spawns    [][]int
	start     [][]int
	seed      uint64
}

// finished is the finish time, the number of steals, and the most slots any queue needed.
type finished struct {
	time   int
	steals int
	widest int
}

// simulate runs every task. `mode` is "steal", "none" (a worker with an empty queue stays idle) or "shared"
// (one queue for all, served in order). Time moves in units: in each, the idle workers look for work
// in turn, then every busy worker works one unit.
func simulate(queues, timeline *algoviz.Grid, t *algoviz.Tracer, work workload, mode string,
	prng *algoviz.Prng) finished {
	workers := len(work.start)
	var deques []*deque
	for w := 0; w < workers; w++ {
		deques = append(deques, &deque{table: queues, row: w})
	}
	var shared []int
	left := 0 // tasks not finished yet
	for w := 0; w < workers; w++ {
		tasks := work.start[w]
		if mode == "shared" {
			shared = append(shared, tasks...)
		} else {
			for k := len(tasks) - 1; k >= 0; k-- { // the first task of the list ends up at the front
				deques[w].pushFront(tasks[k])
			}
		}
		left += len(tasks)
	}
	running := make([]int, workers)
	for w := range running {
		running[w] = -1
	}
	remaining := make([]int, workers)
	stolen := make([]bool, workers)
	steals := 0
	misses := 0 // attempts to steal from a worker whose queue was empty
	time := 0
	for left > 0 {
		t.Set("time", time)
		for w := 0; w < workers; w++ {
			if running[w] >= 0 {
				continue
			}
			task := -1
			stolen[w] = false
			if mode == "shared" {
				if len(shared) > 0 {
					task = shared[0]
					shared = shared[1:]
				}
			} else if !deques[w].isEmpty() {
				task = deques[w].takeFront()
			} else if mode == "steal" && workers > 1 {
				victim := prng.NextInt(workers - 1) // any worker but itself
				if victim >= w {
					victim++
				}
				if !deques[victim].isEmpty() {
					task = deques[victim].stealBack()
					stolen[w] = true
					steals++
					t.Set("steals", steals)
				} else {
					misses++
					t.Set("failed steal attempts", misses)
				}
			}
			if task >= 0 {
				running[w] = task
				remaining[w] = work.durations[task]
			}
		}
		for w := 0; w < workers; w++ {
			task := running[w]
			if task < 0 {
				continue
			}
			timeline.Set(w, time, task+1)
			if stolen[w] {
				timeline.Mark(w, time, "frontier")
			} else {
				timeline.Mark(w, time, "done")
			}
			remaining[w]--
			if remaining[w] > 0 {
				continue
			}
			running[w] = -1
			left--
			for _, child := range work.spawns[task] { // subtasks go to the front of the queue of the worker that made them
				left++
				if mode == "shared" {
					shared = append(shared, child)
				} else {
					deques[w].pushFront(child)
				}
			}
		}
		time++
	}
	widest := 0
	for _, d := range deques {
		widest = max(widest, d.widest)
	}
	return finished{time, steals, widest}
}

func blanks(count int) []string {
	return make([]string, count)
}

// dryRun is the same simulation with nothing drawn, in tables large enough for any run: a queue never holds
// more than every task, and some worker is busy in every time unit.
func dryRun(work workload, mode string) finished {
	quiet := algoviz.Silent()
	workers := blanks(len(work.start))
	total := 0
	for _, d := range work.durations {
		total += d
	}
	return simulate(quiet.Table("queues", workers, blanks(len(work.durations))),
		quiet.Table("timeline", workers, blanks(total)), quiet, work, mode, algoviz.NewPrng(work.seed))
}

func lists(items algoviz.JSON) [][]int {
	var out [][]int
	for _, item := range items.Items() {
		out = append(out, item.Ints())
	}
	return out
}

func numbered(name string, count int) []string {
	var labels []string
	for k := 0; k < count; k++ {
		labels = append(labels, name+strconv.Itoa(k+1))
	}
	return labels
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Own task")
	t.Legend("frontier", "Stolen task")
	t.Legend("path", "This run")
	work := workload{input.Get("durations").Ints(), lists(input.Get("spawns")), lists(input.Get("queues")),
		uint64(input.Get("seed").Int())}
	workers := len(work.start)
	sized := dryRun(work, "steal") // how large the two tables must be
	queues := t.Table("queues", numbered("queue ", workers), blanks(sized.widest))
	var units []string
	for s := 0; s < sized.time; s++ {
		units = append(units, strconv.Itoa(s))
	}
	timeline := t.Table("timeline", numbered("worker ", workers), units)
	t.Set("steals", 0)
	t.Set("failed steal attempts", 0)
	stealing := simulate(queues, timeline, t, work, "steal", algoviz.NewPrng(work.seed))
	compare := t.Table("finish time", []string{"work stealing", "no stealing", "one shared queue"}, []string{"time"})
	compare.Set(0, 0, stealing.time)
	compare.Mark(0, 0, "path")
	alone := dryRun(work, "none").time
	compare.Set(1, 0, alone)
	together := dryRun(work, "shared").time
	compare.Set(2, 0, together)
	steals := " steals"
	if stealing.steals == 1 {
		steals = " steal"
	}
	t.Note("With " + strconv.Itoa(stealing.steals) + steals + " the work is done at time " + strconv.Itoa(stealing.time) +
		". Without stealing it takes " + strconv.Itoa(alone) + "; one shared queue takes " + strconv.Itoa(together) +
		", but every take from it is a point where the workers contend")
}
