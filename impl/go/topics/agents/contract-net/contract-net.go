// Contract-net task allocation: a manager announces each task to every worker agent, the workers that
// can do it bid the time at which they would finish it, and the manager awards the task to the earliest
// bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
// with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
// while idle workers steal queued tasks from busy ones.
//
// No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
// differ from what the work really costs it.
package contractnet

import (
	"slices"
	"strconv"

	"algoviz"
)

const manager = 0 // node 0 of the graph; worker w is node w + 1

// worker: cost is ticks per unit of each kind of task, 0 where it lacks the skill; claims is what it
// believes those costs are, and bids with.
type worker struct {
	name   string
	cost   []int
	claims []int
}

func (w worker) can(kind int) bool {
	return w.cost[kind] > 0
}

type task struct {
	kind int
	size int
}

// promisedFinish is when a worker believes it will finish its queue.
func promisedFinish(w worker, tasks []task, queue []int) int {
	total := 0
	for _, i := range queue {
		total += tasks[i].size * w.claims[tasks[i].kind]
	}
	return total
}

func emptyQueues(n int) [][]int {
	queues := make([][]int, n)
	for w := 0; w < n; w++ {
		queues[w] = []int{}
	}
	return queues
}

// roundRobin deals the tasks in turn to the next worker that has the skill. Return each worker's queue.
func roundRobin(workers []worker, tasks []task) [][]int {
	queues := emptyQueues(len(workers))
	turn := 0
	for i := 0; i < len(tasks); i++ {
		for !workers[turn%len(workers)].can(tasks[i].kind) {
			turn++
		}
		queues[turn%len(workers)] = append(queues[turn%len(workers)], i)
		turn++
	}
	return queues
}

// finishTimes is when each worker finishes its queue, at its real costs.
func finishTimes(workers []worker, tasks []task, queues [][]int) []int {
	out := make([]int, len(workers))
	for w := 0; w < len(workers); w++ {
		for _, i := range queues[w] {
			out[w] += tasks[i].size * workers[w].cost[tasks[i].kind]
		}
	}
	return out
}

func maxOf(values []int) int {
	best := values[0]
	for _, v := range values {
		best = max(best, v)
	}
	return best
}

// workStealing deals round robin, then lets a worker whose queue is empty take the last task from the
// longest queue it has the skill for. Return when the last task finishes.
func workStealing(workers []worker, tasks []task) int {
	queues := roundRobin(workers, tasks)
	n := len(workers)
	freeAt := make([]int, n)
	retired := make([]bool, n)
	active := n
	for active > 0 {
		w := -1
		for v := 0; v < n; v++ {
			if !retired[v] && (w < 0 || freeAt[v] < freeAt[w]) {
				w = v
			}
		}
		var taken int
		if len(queues[w]) > 0 {
			taken = queues[w][0]
			queues[w] = slices.Delete(queues[w], 0, 1)
		} else {
			victim := -1
			for v := 0; v < n; v++ {
				queue := queues[v]
				if len(queue) > 0 && workers[w].can(tasks[queue[len(queue)-1]].kind) &&
					(victim < 0 || len(queue) > len(queues[victim])) {
					victim = v
				}
			}
			if victim < 0 {
				retired[w] = true // nothing left that it can do
				active--
				continue
			}
			queue := queues[victim]
			taken = queue[len(queue)-1]
			queues[victim] = queue[:len(queue)-1]
		}
		freeAt[w] += tasks[taken].size * workers[w].cost[tasks[taken].kind]
	}
	return maxOf(freeAt)
}

// announce announces every task in order and awards it to the earliest bid. Returns each worker's
// tasks, and the number of messages sent.
func announce(g *algoviz.Graph, bids *algoviz.Grid, workers []worker, tasks []task, names []string,
	capacity int, t *algoviz.Tracer) ([][]int, int) {
	queues := emptyQueues(len(workers))
	promised := make([]int, len(workers)) // when each worker believes it will be done with what it has won
	messages := 0
	for i := 0; i < len(tasks); i++ {
		tk := tasks[i]
		t.Set("announced", names[i])
		g.MarkNode(manager, "active")
		messages += len(workers)
		best := -1
		bestBid := 0
		for w := 0; w < len(workers); w++ {
			wk := workers[w]
			if !wk.can(tk.kind) {
				bids.SetText(i, w, "-")
				continue
			}
			if len(queues[w]) >= capacity {
				bids.SetText(i, w, "busy")
				g.LabelEdge(manager, w+1, "busy")
				messages++
				continue
			}
			bid := promised[w] + tk.size*wk.claims[tk.kind]
			bids.Set(i, w, bid)
			g.LabelEdge(manager, w+1, "bid "+strconv.Itoa(bid))
			messages++
			if best < 0 || bid < bestBid {
				best = w
				bestBid = bid
			}
		}
		if best < 0 { // every worker that could do it is full: give it to the one that will be free first
			for w := 0; w < len(workers); w++ {
				if workers[w].can(tk.kind) && (best < 0 || promised[w] < promised[best]) {
					best = w
				}
			}
			bestBid = promised[best] + tk.size*workers[best].claims[tk.kind]
			t.Note("Every worker that can do " + names[i] + " is busy: the manager waits for " + workers[best].name +
				", the first to free up")
			bids.Set(i, best, bestBid)
		}
		bids.Mark(i, best, "done")
		g.LabelEdge(manager, best+1, "award "+names[i])
		messages++
		queues[best] = append(queues[best], i)
		promised[best] = bestBid
		g.SetValue(best+1, float64(bestBid))
		t.Set("messages", messages)
	}
	g.MarkNode(manager, "done")
	return queues, messages
}

// allocate runs the contract net, then compares it with round robin and work stealing. Return the three
// finishing times of the last task, in that order.
func allocate(g *algoviz.Graph, workers []worker, tasks []task, names []string, capacity int, t *algoviz.Tracer) []int {
	columns := []string{}
	for _, w := range workers {
		columns = append(columns, w.name)
	}
	bids := t.Table("bids", names, columns)
	queues, messages := announce(g, bids, workers, tasks, names, capacity, t)
	actual := finishTimes(workers, tasks, queues)
	for w := 0; w < len(workers); w++ {
		g.SetValue(w+1, float64(actual[w]))
		promised := promisedFinish(workers[w], tasks, queues[w])
		if actual[w] > promised {
			g.MarkNode(w+1, "rejected")
			t.Note(workers[w].name + " promised to finish at " + strconv.Itoa(promised) + " but takes until " +
				strconv.Itoa(actual[w]) + ": its estimates were too low")
		}
	}
	makespans := []int{maxOf(actual), maxOf(finishTimes(workers, tasks, roundRobin(workers, tasks))),
		workStealing(workers, tasks)}
	chart := t.LabelledArray("last task done", makespans, []string{"contract net", "round robin", "work stealing"})
	best := min(makespans[0], min(makespans[1], makespans[2]))
	for k := 0; k < 3; k++ {
		if makespans[k] == best {
			chart.Mark(k, "done")
		}
	}
	t.Note("Last task done at tick " + strconv.Itoa(makespans[0]) + " with the contract net, " +
		strconv.Itoa(makespans[1]) + " round robin, " + strconv.Itoa(makespans[2]) +
		" with work stealing. The contract net sent " + strconv.Itoa(messages) + " messages; dealing sends " +
		strconv.Itoa(len(tasks)))
	return makespans
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Announcing")
	t.Legend("done", "Awarded")
	t.Legend("rejected", "Late")
	kinds := input.Get("kinds").Strs()
	var workers []worker
	for _, spec := range input.Get("workers").Items() {
		cost := spec.Get("cost").Ints()
		claims := cost
		if spec.Has("claims") {
			claims = spec.Get("claims").Ints()
		}
		workers = append(workers, worker{spec.Get("name").Str(), cost, claims})
	}
	var tasks []task
	var names []string
	for _, tk := range input.Get("tasks").Items() {
		kind := tk.Get("kind").Str()
		size := tk.Get("size").Int()
		tasks = append(tasks, task{slices.Index(kinds, kind), size})
		names = append(names, tk.Get("name").Str()+" "+kind+" "+strconv.Itoa(size))
	}
	g := t.Graph("agents", input.Get("graph"))
	allocate(g, workers, tasks, names, input.Get("capacity").Int(), t)
}
