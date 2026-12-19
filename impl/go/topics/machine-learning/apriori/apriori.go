// Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//
// The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
// itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
// k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
// candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
// is reported when its confidence, support(I) / support(A), is high enough.
package apriori

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

func nameOf(itemset []int, items []string) string {
	var names []string
	for _, i := range itemset {
		names = append(names, items[i])
	}
	return strings.Join(names, "")
}

// contains reports whether a transaction holds every item of the set; stops at the first item missing.
func contains(transactions *algoviz.Grid, row int, itemset []int) bool {
	for _, item := range itemset {
		if transactions.Get(row, item) == 0 {
			return false
		}
	}
	return true
}

// candidatesFrom joins two frequent itemsets of size k that agree on all but their last item into one of size k + 1.
func candidatesFrom(frequent [][]int) [][]int {
	var joined [][]int
	for a := range frequent {
		for b := a + 1; b < len(frequent); b++ {
			first := frequent[a]
			second := frequent[b]
			if slices.Equal(first[:len(first)-1], second[:len(second)-1]) {
				candidate := slices.Clone(first)
				candidate = append(candidate, second[len(second)-1])
				joined = append(joined, candidate)
			}
		}
	}
	return joined
}

func indexOf(itemsets [][]int, itemset []int) int {
	return slices.IndexFunc(itemsets, func(s []int) bool { return slices.Equal(s, itemset) })
}

// hasInfrequentSubset is the Apriori test: drop one item at a time; every such subset must have been frequent.
func hasInfrequentSubset(candidate []int, frequent [][]int) bool {
	for skip := range candidate {
		subset := slices.Delete(slices.Clone(candidate), skip, skip+1)
		if indexOf(frequent, subset) < 0 {
			return true
		}
	}
	return false
}

// apriori finds every itemset bought together in at least minSupport transactions, with its
// support, in the order found. Bucket k - 1 collects the frequent itemsets of size k; the last
// bucket collects the rejected candidates.
func apriori(transactions *algoviz.Grid, itemsets *algoviz.Buckets, t *algoviz.Tracer, items []string, minSupport int) ([][]int, []int) {
	rejected := itemsets.Count() - 1
	key := 0 // every candidate gets its own key; the bucket shows its label instead
	var found [][]int
	var supports []int
	var candidates [][]int
	for i := range items {
		candidates = append(candidates, []int{i})
	}
	var previous [][]int // the frequent itemsets one item smaller than the candidates
	size := 1
	for len(candidates) > 0 {
		t.Set("size", size)
		var frequent [][]int
		for _, candidate := range candidates {
			label := nameOf(candidate, items)
			if size > 1 && hasInfrequentSubset(candidate, previous) {
				itemsets.PutLabelled(rejected, key, label) // never counted
				key++
				continue
			}
			bucket := size - 1
			itemsets.PutValueLabelled(bucket, key, 0, label)
			slot := itemsets.Size(bucket) - 1
			support := 0
			for row := 0; row < transactions.Rows(); row++ {
				if contains(transactions, row, candidate) {
					support++
					itemsets.SetValue(bucket, slot, support)
				}
			}
			if support >= minSupport {
				frequent = append(frequent, candidate)
				supports = append(supports, support)
			} else {
				itemsets.Remove(bucket, slot)
				itemsets.PutValueLabelled(rejected, key, support, label)
			}
			key++
		}
		found = append(found, frequent...)
		previous = frequent
		size++
		if size > rejected {
			break // no transaction is longer than this: no bigger itemset can be frequent
		}
		candidates = candidatesFrom(frequent)
	}
	return found, supports
}

// rules finds every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough.
func rules(found [][]int, supports []int, items []string, minConfidence int, board *algoviz.Buckets) int {
	count := 0
	for f, itemset := range found {
		k := len(itemset)
		if k < 2 {
			continue
		}
		for mask := 1; mask < (1<<k)-1; mask++ {
			var given []int
			var then []int
			for i := 0; i < k; i++ {
				if mask&(1<<i) != 0 {
					given = append(given, itemset[i])
				} else {
					then = append(then, itemset[i])
				}
			}
			confidence := supports[f] * 100 / supports[indexOf(found, given)]
			if confidence >= minConfidence {
				board.PutValueLabelled(0, count, confidence, nameOf(given, items)+"->"+nameOf(then, items))
				count++
			}
		}
	}
	return count
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	items := input.Get("items").Strs()
	var rows []string
	var rowLabels []string
	longest := 1
	for _, basket := range input.Get("transactions").Items() {
		bought := basket.Strs()
		var cells []string
		for _, item := range items {
			if slices.Contains(bought, item) {
				cells = append(cells, "1")
			} else {
				cells = append(cells, "null")
			}
		}
		rows = append(rows, "["+strings.Join(cells, ", ")+"]")
		rowLabels = append(rowLabels, "\"T"+strconv.Itoa(len(rowLabels)+1)+"\"")
		longest = max(longest, len(bought))
	}
	var colLabels []string
	for _, item := range items {
		colLabels = append(colLabels, "\""+item+"\"")
	}
	transactions := t.Grid("transactions", algoviz.MustParseJSON("{\"values\": ["+strings.Join(rows, ", ")+
		"], \"row_labels\": ["+strings.Join(rowLabels, ", ")+"], \"col_labels\": ["+strings.Join(colLabels, ", ")+"]}"))
	var labels []string
	for k := 1; k <= longest; k++ {
		labels = append(labels, "size "+strconv.Itoa(k))
	}
	labels = append(labels, "rejected")
	itemsets := t.Buckets("itemsets", len(labels), labels...)
	board := t.Buckets("rules", 1, "confidence %")
	minSupport := input.Get("min_support").Int()
	t.Set("min support", minSupport)
	found, supports := apriori(transactions, itemsets, t, items, minSupport)
	minConfidence := input.Get("min_confidence").Int()
	t.Set("min confidence %", minConfidence)
	rules(found, supports, items, minConfidence, board)
}
