// MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
// for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
// function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
// sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
// job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
// of a task that is still running, and takes whichever copy finishes first.
package mapreduce

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	inputCol   = 0 // the columns of the tasks table
	perItemCol = 1
	startCol   = 2
	finishCol  = 3
)

// pair is a word and its count.
type pair struct {
	word  string
	count int
}

// fnv1a returns the 32-bit FNV-1a hash of an ASCII string.
func fnv1a(text string) uint32 {
	var h uint32 = 0x811C9DC5
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return h
}

func partition(word string, reducers int) int {
	return int(fnv1a(word) % uint32(reducers))
}

// splitWords splits a document at spaces, dropping empty words at the end as Java's split does.
func splitWords(document string) []string {
	words := strings.Split(document, " ")
	for len(words) > 0 && words[len(words)-1] == "" {
		words = words[:len(words)-1]
	}
	return words
}

type job struct {
	t         *algoviz.Tracer
	documents []string
	maps      int
	split     *algoviz.Text
	shuffle   *algoviz.Buckets
	received  [][]pair // each bucket's pairs
	tasks     *algoviz.Grid
	counts    *algoviz.Grid
	output    []pair
}

func newJob(documents []string, reducers int, t *algoviz.Tracer) *job {
	j := &job{t: t, documents: documents, maps: len(documents)}
	j.split = t.Text("split", "")
	var bucketLabels []string
	for r := 0; r < reducers; r++ {
		bucketLabels = append(bucketLabels, "reducer "+strconv.Itoa(r))
	}
	j.received = make([][]pair, reducers)
	j.shuffle = t.Buckets("shuffle", reducers, bucketLabels...)
	var rowLabels []string
	for m := 0; m < j.maps; m++ {
		rowLabels = append(rowLabels, "M"+strconv.Itoa(m+1))
	}
	for r := 0; r < reducers; r++ {
		rowLabels = append(rowLabels, "R"+strconv.Itoa(r))
	}
	j.tasks = t.Table("tasks", rowLabels, []string{"input", "per item", "start", "finish"})
	j.counts = t.Table("counts", []string{}, []string{"reducer", "count"})
	return j
}

// emit sends a pair to the reducer its word belongs to. Its entry is keyed by the map task.
func (j *job) emit(m int, word string, count int) {
	r := partition(word, j.shuffle.Count())
	j.shuffle.PutValueLabelled(r, m+1, count, word)
	j.received[r] = append(j.received[r], pair{word, count})
}

// mapTask reads one split and emits its pairs. It returns how many pairs left the task.
func (j *job) mapTask(m int, combiner bool) int {
	document := j.documents[m]
	j.split.Clear()
	j.split.Append(document)
	words := splitWords(document)
	var localWords []string // with a combiner: each word once, in order of first appearance
	var localCounts []int
	start := 0
	for _, word := range words {
		j.split.Range("word", start, start+len(word)-1)
		start += len(word) + 1
		if !combiner {
			j.emit(m, word, 1)
		} else if k := slices.Index(localWords, word); k >= 0 {
			localCounts[k]++
		} else {
			localWords = append(localWords, word)
			localCounts = append(localCounts, 1)
		}
	}
	j.split.Range("word", 1, 0)
	if !combiner {
		return len(words)
	}
	for k := range localWords {
		j.emit(m, localWords[k], localCounts[k])
	}
	return len(localWords)
}

// scheduleMaps runs each map task on its own worker for words[m] * speeds[m] ticks. With backup
// tasks, once only one task is still running, the worker that finished first runs a second copy of
// it. It returns the time the map phase ends.
func (j *job) scheduleMaps(words, speeds []int, backup bool) int {
	finish := make([]int, j.maps)
	for m := 0; m < j.maps; m++ {
		finish[m] = words[m] * speeds[m]
	}
	for m := 0; m < j.maps; m++ {
		j.tasks.Set(m, finishCol, finish[m])
	}
	last := 0 // the task still running when every other has finished
	for m := 1; m < j.maps; m++ {
		if finish[m] > finish[last] {
			last = m
		}
	}
	end := finish[last]
	if !backup || j.maps < 2 {
		return end
	}
	launch := 0
	idle := 0 // the worker that has been idle longest
	for m := 0; m < j.maps; m++ {
		if m != last {
			launch = max(launch, finish[m])
		}
		if finish[m] < finish[idle] {
			idle = m
		}
	}
	copied := launch + words[last]*speeds[idle]
	row := j.tasks.AddRow("backup of M" + strconv.Itoa(last+1))
	j.tasks.Set(row, inputCol, words[last])
	j.tasks.Set(row, perItemCol, speeds[idle])
	j.tasks.Set(row, startCol, launch)
	j.tasks.Set(row, finishCol, copied)
	if copied < end {
		j.tasks.Mark(last, finishCol, "rejected")
		j.tasks.Mark(row, finishCol, "done")
		j.t.Note("At tick " + strconv.Itoa(launch) + " only M" + strconv.Itoa(last+1) +
			" is still running: a backup copy on the worker that ran M" + strconv.Itoa(idle+1) + " finishes at " +
			strconv.Itoa(copied) + ", before the original would at " + strconv.Itoa(end) + ", so the original is killed")
		return copied
	}
	j.tasks.Mark(row, finishCol, "rejected")
	j.t.Note("The backup copy of M" + strconv.Itoa(last+1) + " would finish at " + strconv.Itoa(copied) +
		", no sooner than the original: it is wasted work")
	return end
}

// reduce sorts reducer r's pairs by word and adds up each word's counts, one tick per pair. It
// returns when it finishes.
func (j *job) reduce(r, start int) int {
	pairs := j.received[r]
	n := len(pairs)
	row := j.maps + r
	j.shuffle.Probe(r)
	j.tasks.Set(row, startCol, start)
	j.tasks.Set(row, finishCol, start+n)
	order := make([]int, n)
	for i := range order {
		order[i] = i
	}
	for i := 1; i < n; i++ { // insertion sort by word: stable, so equal words keep their order
		k := i
		for k > 0 && pairs[order[k-1]].word > pairs[order[k]].word {
			order[k-1], order[k] = order[k], order[k-1]
			k--
		}
	}
	k := 0
	for k < n {
		word := pairs[order[k]].word
		total := 0
		for k < n && pairs[order[k]].word == word {
			j.shuffle.Key(r, order[k])
			total += pairs[order[k]].count
			k++
		}
		out := j.counts.AddRow(word)
		j.counts.Set(out, 0, r)
		j.counts.Set(out, 1, total)
		j.output = append(j.output, pair{word, total})
	}
	j.shuffle.Mark(r, "done")
	return start + n
}

// count counts the words of the documents. It returns (word, count) for every word, reducer by
// reducer, each reducer's words in sorted order.
func count(documents []string, reducers int, combiner bool, speeds []int, backup bool, t *algoviz.Tracer) []pair {
	j := newJob(documents, reducers, t)
	words := make([]int, len(documents))
	allWords := 0
	for m := range words {
		words[m] = len(splitWords(documents[m]))
		allWords += words[m]
	}
	shuffled := 0
	for m := 0; m < j.maps; m++ {
		t.Set("task", "M"+strconv.Itoa(m+1))
		j.tasks.Set(m, inputCol, words[m])
		j.tasks.Set(m, perItemCol, speeds[m])
		j.tasks.Set(m, startCol, 0)
		shuffled += j.mapTask(m, combiner)
		t.Set("pairs shuffled", shuffled)
	}
	t.Set("task", nil)
	if combiner {
		t.Note("With the combiner " + strconv.Itoa(shuffled) + " pairs cross the network; without it there would be " +
			strconv.Itoa(allWords))
	}
	mapEnd := j.scheduleMaps(words, speeds, backup)
	t.Set("map phase ends", mapEnd)
	heaviest := 0
	for r := 0; r < reducers; r++ {
		j.tasks.Set(j.maps+r, inputCol, len(j.received[r]))
		j.tasks.Set(j.maps+r, perItemCol, 1)
		if len(j.received[r]) > len(j.received[heaviest]) {
			heaviest = r
		}
	}
	if 2*len(j.received[heaviest])*reducers > 3*shuffled { // more than half as much again as its fair share
		t.Note("Reducer " + strconv.Itoa(heaviest) + " receives " + strconv.Itoa(len(j.received[heaviest])) + " of the " +
			strconv.Itoa(shuffled) + " pairs: the job must wait for it")
	}
	jobEnd := mapEnd
	for r := 0; r < reducers; r++ {
		jobEnd = max(jobEnd, j.reduce(r, mapEnd))
	}
	t.Set("job ends", jobEnd)
	return j.output
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Reduced")
	t.Legend("rejected", "Killed")
	count(input.Get("documents").Strs(), input.Get("reducers").Int(), input.Get("combiner").Bool(),
		input.Get("speeds").Ints(), input.Get("backup").Bool(), t)
}
