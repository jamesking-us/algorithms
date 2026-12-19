// Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
// 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
// since the record was last used), importance and relevance, recalls the k best, and marks them as used
// now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
// query's keywords a record has: a stand-in for the similarity of two embeddings.
package agentmemory

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

const (
	lastUsedCol   = 0 // the columns of the table
	recencyCol    = 1
	importanceCol = 2
	relevanceCol  = 3
	totalCol      = 4
)

// recency is 100 for a record used just now, falling by a factor of e every `decay` time units.
func recency(age, decay int) int {
	return int(100.0*fmath.Exp(-float64(age)/float64(decay)) + 0.5)
}

// keywordOverlap is a stand-in for embedding similarity: the percentage of the query's keywords the record has.
func keywordOverlap(query, keywords []string) int {
	if len(query) == 0 {
		return 0
	}
	shared := 0
	for _, word := range query {
		if slices.Contains(keywords, word) {
			shared++
		}
	}
	return 100 * shared / len(query)
}

type memoryStore struct {
	table      *algoviz.Grid
	t          *algoviz.Tracer
	weights    []int // of recency, importance and relevance
	decay      int
	capacity   int
	texts      []string
	lastUsed   []int
	importance []int
	keywords   [][]string
	live       []bool // false once a record has been evicted
	count      int    // live records
	recalled   []int  // the records the last query recalled
}

// score fills in the three components of a record's score for this moment and query; return the total.
func (m *memoryStore) score(record, now int, query []string) int {
	recent := recency(now-m.lastUsed[record], m.decay)
	relevant := keywordOverlap(query, m.keywords[record])
	total := m.weights[0]*recent + m.weights[1]*10*m.importance[record] + m.weights[2]*relevant
	m.table.Set(record, recencyCol, recent)
	m.table.Set(record, relevanceCol, relevant)
	m.table.Set(record, totalCol, total)
	return total
}

// store adds a record, first evicting the lowest-scoring one if the store is full. Return the number of
// the evicted record, or -1.
func (m *memoryStore) store(now int, text string, importance int, keywords []string) int {
	m.clearMarks()
	evicted := -1
	if m.count == m.capacity {
		lowest := 0
		for record := 0; record < len(m.texts); record++ {
			if !m.live[record] {
				continue
			}
			total := m.score(record, now, nil) // nothing is being asked: relevance counts for nothing
			if evicted < 0 || total < lowest {
				evicted = record
				lowest = total
			}
		}
		m.live[evicted] = false
		m.count--
		for column := 0; column <= totalCol; column++ {
			m.table.Mark(evicted, column, "rejected")
		}
		m.t.Note("The store is full: \"" + m.texts[evicted] + "\" has the lowest score (" + strconv.Itoa(lowest) +
			") and is evicted")
	}
	row := m.table.AddRow(text)
	m.texts = append(m.texts, text)
	m.lastUsed = append(m.lastUsed, now)
	m.importance = append(m.importance, importance)
	m.keywords = append(m.keywords, keywords)
	m.live = append(m.live, true)
	m.count++
	m.table.Set(row, lastUsedCol, now)
	m.table.Set(row, importanceCol, 10*importance)
	return evicted
}

// recall scores every record, returns the k best (highest total first, the older record on a tie), and
// marks them as used now.
func (m *memoryStore) recall(now int, query []string, k int) []int {
	m.clearMarks()
	totals := make([]int, len(m.texts))
	for record := 0; record < len(m.texts); record++ {
		if m.live[record] {
			totals[record] = m.score(record, now, query)
		}
	}
	var chosen []int
	for len(chosen) < k && len(chosen) < m.count {
		best := -1
		for record := 0; record < len(m.texts); record++ {
			if m.live[record] && !slices.Contains(chosen, record) && (best < 0 || totals[record] > totals[best]) {
				best = record
			}
		}
		chosen = append(chosen, best)
		m.table.Mark(best, totalCol, "done")
	}
	for _, record := range chosen { // recalling a memory refreshes it
		m.lastUsed[record] = now
		m.table.Set(record, lastUsedCol, now)
	}
	m.recalled = chosen
	return chosen
}

func (m *memoryStore) clearMarks() {
	for _, record := range m.recalled {
		if m.live[record] {
			m.table.Mark(record, totalCol, "idle")
		}
	}
	m.recalled = nil
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Recalled")
	t.Legend("rejected", "Evicted")
	table := t.Table("memory", []string{}, []string{"last used", "recency", "importance", "relevance", "total"})
	weights := input.Get("weights").Ints()
	store := &memoryStore{table: table, t: t, weights: weights, decay: input.Get("decay").Int(),
		capacity: input.Get("capacity").Int()}
	k := input.Get("k").Int()
	t.Set("weights", "recency x"+strconv.Itoa(weights[0])+", importance x"+strconv.Itoa(weights[1])+
		", relevance x"+strconv.Itoa(weights[2]))
	for _, event := range input.Get("events").Items() {
		now := event.Get("time").Int()
		keywords := event.Get("keywords").Strs()
		t.Set("time", now)
		if event.Get("kind").Str() == "store" {
			store.store(now, event.Get("text").Str(), event.Get("importance").Int(), keywords)
			continue
		}
		t.Set("query", strings.Join(keywords, " "))
		recalled := store.recall(now, keywords, k)
		var names []string
		for _, record := range recalled {
			names = append(names, "\""+store.texts[record]+"\"")
		}
		found := "nothing"
		if len(recalled) > 0 {
			found = strings.Join(names, ", ")
		}
		t.Note("Query \"" + event.Get("text").Str() + "\" at time " + strconv.Itoa(now) + " recalls: " + found)
	}
}
