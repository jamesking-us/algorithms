// Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
// n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
// own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
// with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
// for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
// lookup table that stands in for a model.
package contaminationcheck

import (
	"strconv"

	"algoviz"
)

const (
	fnvOffset uint32 = 2166136261
	fnvPrime  uint32 = 16777619
)

const (
	ngramsCol  = 0 // the columns of the benchmark table
	foundCol   = 1
	shareCol   = 2
	flaggedCol = 3
	passedCol  = 4
)

// splitWords is the words of a text, separated by spaces.
func splitWords(text string) []string {
	var words []string
	i := 0
	for i < len(text) {
		if text[i] == ' ' {
			i++
			continue
		}
		j := i
		for j < len(text) && text[j] != ' ' {
			j++
		}
		words = append(words, text[i:j])
		i = j
	}
	return words
}

// runOfWords is words first .. first + n - 1 with a space between each two: the n-gram as it is shown.
func runOfWords(words []string, first, n int) string {
	shown := words[first]
	for k := first + 1; k < first+n; k++ {
		shown += " " + words[k]
	}
	return shown
}

// ngramKey is the 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit.
func ngramKey(words []string, first, n int) int {
	h := fnvOffset
	for k := first; k < first+n; k++ {
		if k > first {
			h = (h ^ 32) * fnvPrime // the space between two words
		}
		word := words[k]
		for c := 0; c < len(word); c++ {
			h = (h ^ uint32(word[c])) * fnvPrime
		}
	}
	return int(h & 0x7FFFFFFF)
}

// shortForm is the last four hexadecimal digits of a key, to show in the table.
func shortForm(key int) string {
	digits := "0123456789abcdef"
	text := ""
	for shift := 12; shift >= 0; shift -= 4 {
		d := (key >> shift) & 15
		text += digits[d : d+1]
	}
	return text
}

// position is where the key is in its bucket, or -1.
func position(seen *algoviz.Buckets, key int) int {
	bucket := key % seen.Count()
	for i := 0; i < seen.Size(bucket); i++ {
		if seen.PeekKey(bucket, i) == key {
			return i
		}
	}
	return -1
}

// indexCorpus puts the hash of every n-gram of every document into the set. Return how many distinct ones.
func indexCorpus(corpus []string, n int, seen *algoviz.Buckets, t *algoviz.Tracer) int {
	stored := 0
	for d := 0; d < len(corpus); d++ {
		t.Set("reading", "corpus document "+strconv.Itoa(d+1))
		words := splitWords(corpus[d])
		for first := 0; first < len(words)-n+1; first++ {
			key := ngramKey(words, first, n)
			if position(seen, key) < 0 {
				t.Set("n-gram", runOfWords(words, first, n))
				seen.PutLabelled(key%seen.Count(), key, shortForm(key))
				stored++
			}
		}
	}
	return stored
}

// overlap slides a window of n words along the item and looks each n-gram up. It returns how many n-grams
// the item has and how many of them are in the set.
func overlap(text string, n int, seen *algoviz.Buckets, t *algoviz.Tracer) (int, int) {
	words := splitWords(text)
	total := len(words) - n + 1
	found := 0
	for first := 0; first < total; first++ {
		key := ngramKey(words, first, n)
		t.Set("n-gram", runOfWords(words, first, n))
		seen.Probe(key % seen.Count())
		i := position(seen, key)
		if i >= 0 {
			seen.Key(key%seen.Count(), i)
			found++
		}
	}
	return max(total, 0), found
}

// findCanary is the number of the first document that contains the canary string as a word, or 0.
func findCanary(corpus []string, canary string) int {
	for d := 0; d < len(corpus); d++ {
		for _, word := range splitWords(corpus[d]) {
			if word == canary {
				return d + 1
			}
		}
	}
	return 0
}

// check scores every item and flags those whose share of n-grams found is at least `threshold` percent.
func check(items []algoviz.JSON, n, threshold int, seen *algoviz.Buckets, table *algoviz.Grid, t *algoviz.Tracer) []bool {
	flagged := make([]bool, len(items))
	for i := 0; i < len(items); i++ {
		t.Set("reading", "benchmark item "+strconv.Itoa(i+1))
		total, found := overlap(items[i].Get("text").Str(), n, seen, t)
		table.Set(i, ngramsCol, total)
		table.Set(i, foundCol, found)
		share := 0
		if total > 0 {
			share = 100 * found / total
		}
		table.Set(i, shareCol, share)
		flag := total > 0 && 100*found >= threshold*total
		if flag {
			table.SetText(i, flaggedCol, "flag")
			table.Mark(i, flaggedCol, "target")
		}
		flagged[i] = flag
	}
	return flagged
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("target", "Flagged: overlaps the corpus")
	t.Legend("done", "Passed")
	t.Legend("frontier", "The check got this item wrong")
	n := input.Get("n").Int()
	threshold := input.Get("threshold").Int()
	corpus := input.Get("corpus").Strs()
	items := input.Get("items").Items()
	count := len(items)
	t.Set("n", n)
	seen := t.Buckets("corpus n-grams", input.Get("buckets").Int())
	stored := indexCorpus(corpus, n, seen, t)
	t.Note("The corpus of " + strconv.Itoa(len(corpus)) + " documents has " + strconv.Itoa(stored) + " distinct runs of " +
		strconv.Itoa(n) + " words. Only their hashes are kept: four digits of each are shown")
	var rows []string
	for i := 0; i < count; i++ {
		rows = append(rows, "item "+strconv.Itoa(i+1)+", "+items[i].Get("origin").Str())
	}
	table := t.Table("benchmark", rows, []string{"n-grams", "found", "share %", "flagged", "passed"})
	flagged := check(items, n, threshold, seen, table, t)

	// The stand-in's results on the items the check flagged and on the ones it calls clean.
	flaggedCount := 0
	flaggedPassed := 0
	cleanPassed := 0
	missed := 0
	falseFlags := 0
	for i := 0; i < count; i++ {
		passed := items[i].Get("passed").Int() == 1
		isNew := items[i].Get("origin").Str() == "new"
		if passed {
			table.SetText(i, passedCol, "yes")
			table.Mark(i, passedCol, "done")
		} else {
			table.SetText(i, passedCol, "no")
		}
		if flagged[i] {
			flaggedCount++
			if passed {
				flaggedPassed++
			}
		} else if passed {
			cleanPassed++
		}
		if flagged[i] && isNew {
			falseFlags++
			table.Mark(i, flaggedCol, "frontier")
		}
		if !flagged[i] && !isNew {
			missed++
			table.SetText(i, flaggedCol, "miss")
			table.Mark(i, flaggedCol, "frontier")
		}
	}
	cleanCount := count - flaggedCount
	t.Set("passed, flagged items", strconv.Itoa(flaggedPassed)+" of "+strconv.Itoa(flaggedCount))
	t.Set("passed, other items", strconv.Itoa(cleanPassed)+" of "+strconv.Itoa(cleanCount))
	t.Set("leaked items missed", missed)
	t.Set("new items flagged", falseFlags)
	canary := input.Get("canary").Str()
	if canary != "" {
		document := findCanary(corpus, canary)
		if document > 0 {
			t.Set("canary string", "in document "+strconv.Itoa(document))
			t.Note("The benchmark's canary string " + canary + " is in document " + strconv.Itoa(document) +
				": the benchmark file itself was collected, whatever the overlap scores say")
		} else {
			t.Set("canary string", "not in the corpus")
		}
	}
	if flaggedCount == 0 {
		t.Note("No item shares " + strconv.Itoa(threshold) + "% of its " + strconv.Itoa(n) +
			"-word runs with the corpus. The stand-in passes " + strconv.Itoa(cleanPassed) + " of " +
			strconv.Itoa(cleanCount) + " items")
	} else {
		t.Note("Flagged items: the stand-in passes " + strconv.Itoa(flaggedPassed) + " of " + strconv.Itoa(flaggedCount) +
			". Other items: " + strconv.Itoa(cleanPassed) + " of " + strconv.Itoa(cleanCount) +
			". The second figure is the one to report, as far as the check can be trusted")
	}
}
