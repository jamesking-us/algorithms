// External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.
//
// The data is on a disk and only memorySize values fit in memory at once.
//
// A merge takes up to fanIn runs at a time. It keeps the front value of each in memory and
// uses the slots that are left as an output buffer, so it needs 2 <= fanIn < memorySize.
package externalmergesort

import (
	"slices"
	"strconv"

	"algoviz"
)

// run is the first and last position of a sorted run on a disk.
type run struct {
	first, last int
}

type externalMergeSort struct {
	t *algoviz.Tracer
	n int
	// The data starts on disk A. Each merge pass reads one disk and writes the other.
	disks      [2]*algoviz.Array
	memory     *algoviz.Array
	memorySize int
	fanIn      int
	passes     int
	reads      int // values read from a disk
	writes     int // values written to a disk
}

func newExternalMergeSort(t *algoviz.Tracer, values []int, memorySize, fanIn int) *externalMergeSort {
	s := &externalMergeSort{t: t, n: len(values), memorySize: memorySize, fanIn: fanIn}
	s.disks = [2]*algoviz.Array{t.Array("disk A", values), t.Array("disk B", make([]int, s.n))}
	s.memory = t.Array("memory", make([]int, memorySize))
	s.disks[1].Extent(0, s.n)
	s.memory.Extent(0, memorySize)
	return s
}

// sort sorts the data and returns which disk it ends up on: 0 for A, 1 for B.
func (s *externalMergeSort) sort() int {
	runs := s.makeRuns()
	source := 0
	for len(runs) > 1 {
		runs = s.mergePass(source, runs)
		source = 1 - source
	}
	result := s.disks[source]
	if s.n > 0 {
		result.Range(runName(0), 0, -1)
	}
	for i := 0; i < s.n; i++ {
		result.Mark(i, "done")
	}
	return source
}

// makeRuns is pass 1: read a memory-load at a time, sort it in memory and write it back as a run.
func (s *externalMergeSort) makeRuns() []run {
	s.startPass("read the input one memory-load at a time, sort it, and write it back as a run")
	disk := s.disks[0]
	var runs []run
	for lo := 0; lo < s.n; lo += s.memorySize {
		hi := min(lo+s.memorySize, s.n) - 1
		disk.Range("chunk", lo, hi)
		for i := lo; i <= hi; i++ {
			s.memory.Set(i-lo, disk.Get(i))
		}
		s.reads += hi - lo + 1
		s.showIo()
		insertionSort(s.memory, hi-lo+1)
		for i := lo; i <= hi; i++ {
			disk.Set(i, s.memory.Peek(i-lo))
		}
		s.writes += hi - lo + 1
		s.showIo()
		s.memory.Extent(0, s.memorySize)
		disk.Range(runName(len(runs)), lo, hi)
		runs = append(runs, run{lo, hi})
	}
	if s.n > 0 {
		disk.Range("chunk", 0, -1)
	}
	return runs
}

// mergePass merges the runs on one disk, fanIn at a time, into longer runs on the other. It returns the new runs.
func (s *externalMergeSort) mergePass(source int, runs []run) []run {
	onto := "disk A"
	if source == 0 {
		onto = "disk B"
	}
	s.startPass("merge the runs " + strconv.Itoa(s.fanIn) + " at a time onto " + onto)
	target := s.disks[1-source]
	var merged []run
	for first := 0; first < len(runs); first += s.fanIn {
		count := min(s.fanIn, len(runs)-first)
		merged = append(merged, s.merge(s.disks[source], runs, first, count, target, len(merged)))
	}
	s.disks[source].Extent(0, s.n) // the old runs are no longer needed: their space is free again
	return merged
}

// merge merges runs[first .. first+count-1] of the source into one run at the same positions of the target.
func (s *externalMergeSort) merge(source *algoviz.Array, runs []run, first, count int, target *algoviz.Array, index int) run {
	memory := s.memory
	start := runs[first].first
	end := runs[first+count-1].last
	capacity := s.memorySize - count         // the output buffer is whatever the run fronts leave free
	target.Range(runName(index), start, end) // where the merged run will be
	memory.Range("fronts", 0, count-1)
	memory.Range("output buffer", count, s.memorySize-1)
	nextUnread := make([]int, count)
	for r := 0; r < count; r++ {
		nextUnread[r] = runs[first+r].first
	}
	for r := 0; r < count; r++ { // slot r of memory holds the front value of the r-th of these runs
		s.readFront(source, r, first+r, nextUnread[r], runs[first+r].last)
		nextUnread[r]++
	}
	var live []int // the runs that still have a front value in memory
	for r := 0; r < count; r++ {
		live = append(live, r)
	}
	written := start // where on the target the next value goes
	buffered := 0
	for len(live) > 0 {
		best := live[0]
		for _, r := range live[1:] {
			if memory.Less(r, best) { // strictly smaller, so equal values leave in the order of their runs
				best = r
			}
		}
		memory.Set(count+buffered, memory.Peek(best))
		buffered++
		if nextUnread[best] <= runs[first+best].last {
			s.readFront(source, best, first+best, nextUnread[best], runs[first+best].last)
			nextUnread[best]++
		} else {
			memory.Mark(best, "rejected") // this run is used up
			i := slices.Index(live, best)
			live = slices.Delete(live, i, i+1)
		}
		if buffered == capacity || len(live) == 0 { // the buffer is full, or nothing more is coming: write it out
			for i := 0; i < buffered; i++ {
				target.Set(written+i, memory.Peek(count+i))
			}
			memory.Extent(count, s.memorySize)
			s.writes += buffered
			s.showIo()
			written += buffered
			buffered = 0
		}
	}
	for r := 0; r < count; r++ {
		memory.Mark(r, "idle")
	}
	memory.Range("fronts", 0, -1)
	memory.Range("output buffer", 0, -1)
	memory.Extent(0, s.memorySize)
	return run{start, end}
}

// readFront reads the value at `position` of a run into its slot in memory. The run now starts one further on.
func (s *externalMergeSort) readFront(source *algoviz.Array, slot, run, position, last int) {
	s.memory.Set(slot, source.Get(position))
	s.reads++
	source.Range(runName(run), position+1, last)
}

func (s *externalMergeSort) startPass(what string) {
	s.passes++
	s.t.Set("passes", s.passes)
	s.t.Note("Pass " + strconv.Itoa(s.passes) + ": " + what)
}

func (s *externalMergeSort) showIo() {
	s.t.Set("disk I/O", strconv.Itoa(s.reads)+" read, "+strconv.Itoa(s.writes)+" written")
}

// insertionSort sorts a[0..n-1] in memory. Any in-memory sort will do here.
func insertionSort(a *algoviz.Array, n int) {
	for i := 1; i < n; i++ {
		j := i
		for j > 0 && a.Less(j, j-1) {
			a.Swap(j-1, j)
			j--
		}
	}
}

// runName is what a run is called on screen: "1st run" is the leftmost on its disk.
func runName(index int) string {
	suffixes := []string{"st", "nd", "rd"}
	suffix := "th"
	if index < 3 {
		suffix = suffixes[index]
	}
	return strconv.Itoa(index+1) + suffix + " run"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	values := input.Get("values").Ints()
	newExternalMergeSort(t, values, input.Get("memory").Int(), input.Get("fan_in").Int()).sort()
}
