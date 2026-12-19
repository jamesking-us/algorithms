// Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared
// length from one suffix to the next.
package kasailcparray

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const rowSA, rowLCP = 0, 1 // the rows of the table of sorted suffixes: one column for each place in the order

// sortedSuffixes is the suffix array, by plain comparison of the suffixes: the input to Kasai's
// algorithm, not part of it.
func sortedSuffixes(s string) []int {
	order := make([]int, len(s))
	for i := range order {
		order[i] = i
	}
	slices.SortStableFunc(order, func(a, b int) int { return strings.Compare(s[a:], s[b:]) })
	return order
}

// lcpArray fills row lcp of order: entry k is how many leading characters the suffix in place k
// shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
//
// The suffixes are taken in the order of the text, so that each is the one before with its first
// character removed, and the shared length h carries over less one.
func lcpArray(text *algoviz.Text, order, rank *algoviz.Grid, t *algoviz.Tracer) []int {
	n := text.Len()
	s := text.String()
	suffix := t.Text("suffix", s)        // the suffix at i, whose first character is cut off as i moves on
	neighbour := t.Text("neighbour", "") // the suffix just before it in sorted order
	neighbour.Align(suffix, 0)
	order.Set(rowLCP, 0, 0) // the first suffix has nothing before it
	h := 0
	t.Set("h", h)
	shown := 0 // how many characters the range "first h" covers
	for i := 0; i < n; i++ {
		if i > 0 {
			suffix.Remove(0, 1) // the h - 1 characters still marked are still shared, with the new neighbour too
		}
		text.Pointer("i", i)
		k := rank.Get(0, i)
		j := -1
		if k == 0 {
			h = 0 // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
			text.Pointer("j", j)
			neighbour.Clear()
		} else {
			j = order.Get(rowSA, k-1)
			text.Pointer("j", j)
			neighbour.Splice(0, neighbour.Len(), s[j:])
		}
		if h > 0 || shown > 0 {
			neighbour.Range("first h", 0, h-1) // known to be shared before any comparison
			shown = h
		}
		if k == 0 {
			continue
		}
		for i+h < n && j+h < n && suffix.Equal(h, neighbour, h) {
			suffix.Mark(h, "done")
			h++
		}
		order.Set(rowLCP, k, h)
		if h > 0 {
			h-- // the next suffix keeps all but the first of these characters
		}
		t.Set("h", h)
	}
	text.Pointer("i", -1)
	text.Pointer("j", -1)
	if shown > 0 {
		neighbour.Range("first h", 0, -1)
	}
	var lcp []int
	for k := 0; k < n; k++ {
		lcp = append(lcp, order.Value(rowLCP, k))
	}
	return lcp
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Shared")
	s := input.Get("text").Str()
	n := len(s)
	text := t.Text("text", s)
	var places []string
	var characters []string
	for k := 0; k < n; k++ {
		places = append(places, strconv.Itoa(k))
		characters = append(characters, s[k:k+1])
	}
	order := t.Table("sorted", []string{"sa", "lcp"}, places)
	rank := t.Table("rank", []string{"rank"}, characters)

	// The suffix array is given; its inverse, rank, says where each suffix stands in the order.
	t.Note("The suffix array lists the suffixes in sorted order; rank is its inverse")
	sa := sortedSuffixes(s)
	for k := 0; k < n; k++ {
		order.Set(rowSA, k, sa[k])
	}
	for k := 0; k < n; k++ {
		i := order.Get(rowSA, k)
		rank.Set(0, i, k)
	}

	lcp := lcpArray(text, order, rank, t)

	// Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
	total := n * (n + 1) / 2
	repeated := 0
	for _, value := range lcp {
		repeated += value
	}
	t.Set("distinct substrings", total-repeated)
	t.Note(strconv.Itoa(total) + " substrings counted at every place they start, less the " + strconv.Itoa(repeated) +
		" that lcp says the suffix before already began with: " + strconv.Itoa(total-repeated) + " distinct")
}
