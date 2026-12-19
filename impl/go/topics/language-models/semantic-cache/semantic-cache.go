// Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
// it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
// embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
// embedding is a plain count of the question's words, and the model is a lookup table: each scripted
// request carries the answer a call would return at that moment. The cache logic is the real mechanism.
package semanticcache

import (
	"slices"
	"strconv"

	"algoviz"
)

const never = -1 // an entry with no time to live does not expire

// splitWords is the words of a text, separated by spaces.
func splitWords(text string) []string {
	var words []string
	word := ""
	for i := 0; i < len(text); i++ {
		ch := text[i]
		if ch == ' ' {
			if len(word) > 0 {
				words = append(words, word)
			}
			word = ""
		} else {
			word += string(ch)
		}
	}
	if len(word) > 0 {
		words = append(words, word)
	}
	return words
}

// embed is a bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in
// the question. A stand-in for a model's embedding, which would also place different words with the
// same meaning close together.
func embed(question string, vocabulary *[]string) []int {
	vector := make([]int, len(*vocabulary))
	for _, word := range splitWords(question) {
		if !slices.Contains(*vocabulary, word) {
			*vocabulary = append(*vocabulary, word)
			vector = append(vector, 0)
		}
		at := slices.Index(*vocabulary, word)
		vector[at]++
	}
	return vector
}

// dot is the dot product. A vector made when fewer words were known is shorter: its missing entries are 0.
func dot(a, b []int) int {
	total := 0
	for k := 0; k < min(len(a), len(b)); k++ {
		total += a[k] * b[k]
	}
	return total
}

// similarity is the cosine of the angle between two count vectors as a whole percentage, rounded down: the
// largest p with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding
// differences.
func similarity(a, b []int) int {
	product := dot(a, b)
	lengths := dot(a, a) * dot(b, b)
	if lengths == 0 {
		return 0
	}
	percent := 0
	for percent < 100 && (percent+1)*(percent+1)*lengths <= 10000*product*product {
		percent++
	}
	return percent
}

// closer: is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines
// by cross-multiplying, so that nothing is rounded. The question's own length is on both sides.
// Both vectors share a word with the question, so neither is empty.
func closer(question, a, b []int) bool {
	dotA := dot(question, a)
	dotB := dot(question, b)
	return dotA*dotA*dot(b, b) > dotB*dotB*dot(a, a)
}

// cache holds stored questions with their vectors and answers. Entry k was stored by request k + 1 and has
// column k of the table.
type cache struct {
	threshold int
	ttl       int
	table     *algoviz.Grid
	columns   []int // the table column of each entry
	vectors   [][]int
	answers   []string
	expires   []int
}

// lookup compares the question with every live entry. Return the entry that is most similar, if its
// similarity reaches the threshold, else -1. Of two equally similar the older wins.
func (c *cache) lookup(row int, vector []int, now int) int {
	best := -1
	for k := 0; k < len(c.vectors); k++ {
		if c.expires[k] != never && c.expires[k] <= now {
			c.table.SetText(row, c.columns[k], "old")
			c.table.Mark(row, c.columns[k], "frontier")
			continue
		}
		c.table.Set(row, c.columns[k], similarity(vector, c.vectors[k]))
		if dot(vector, c.vectors[k]) == 0 {
			continue // no word in common: never a match, whatever the threshold
		}
		if best < 0 || closer(vector, c.vectors[k], c.vectors[best]) {
			best = k
		}
	}
	if best >= 0 && similarity(vector, c.vectors[best]) >= c.threshold {
		return best
	}
	return -1
}

func (c *cache) store(column int, vector []int, answer string, now int) {
	c.columns = append(c.columns, column)
	c.vectors = append(c.vectors, vector)
	c.answers = append(c.answers, answer)
	if c.ttl > 0 {
		c.expires = append(c.expires, now+c.ttl)
	} else {
		c.expires = append(c.expires, never)
	}
}

// serve answers every request, from the cache where it allows. It returns how many calls reached the
// model, how many were saved, and how many of those served a wrong answer.
func serve(requests algoviz.JSON, threshold, ttl int, table *algoviz.Grid, t *algoviz.Tracer) (int, int, int) {
	c := &cache{threshold: threshold, ttl: ttl, table: table}
	var vocabulary []string
	served := requests.Len() // the column that says where each answer came from
	calls := 0
	saved := 0
	wrong := 0
	for i := 0; i < served; i++ {
		question := requests.At(i).Get("question").Str()
		fresh := requests.At(i).Get("answer").Str() // what the model stand-in says if it is called now
		now := requests.At(i).Get("at").Int()
		t.Set("minute", now)
		vector := embed(question, &vocabulary)
		hit := c.lookup(i, vector, now)
		if hit < 0 {
			calls++
			c.store(i, vector, fresh, now)
			table.SetText(i, served, "call")
			table.Mark(i, served, "active")
			t.Set("model calls", calls)
			continue
		}
		saved++
		column := c.columns[hit]
		table.SetText(i, served, "#"+strconv.Itoa(column+1))
		t.Set("calls saved", saved)
		if c.answers[hit] == fresh {
			table.Mark(i, column, "done")
			table.Mark(i, served, "done")
			if saved == 1 {
				t.Note("\"" + question + "\" is " + strconv.Itoa(similarity(vector, c.vectors[hit])) +
					"% similar to stored question " + strconv.Itoa(column+1) + ", at or above the threshold of " +
					strconv.Itoa(threshold) + "%: its answer is served and the model is not called")
			}
		} else {
			wrong++
			table.Mark(i, column, "target")
			table.Mark(i, served, "target")
			t.Set("wrong answers served", wrong)
			t.Note("\"" + question + "\" is served the answer stored for question " + strconv.Itoa(column+1) + ", \"" +
				c.answers[hit] + "\". A call would have said \"" + fresh + "\"")
		}
	}
	return calls, saved, wrong
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("active", "Model called, answer stored")
	t.Legend("done", "Served from the cache")
	t.Legend("target", "Wrong answer served from the cache")
	t.Legend("frontier", "Expired entry")
	requests := input.Get("requests")
	threshold := input.Get("threshold").Int()
	ttl := input.Get("ttl").Int()
	count := requests.Len()
	var rows, cols []string
	for i := 0; i < count; i++ {
		rows = append(rows, strconv.Itoa(i+1)+" "+requests.At(i).Get("question").Str())
		cols = append(cols, strconv.Itoa(i+1))
	}
	cols = append(cols, "answer from")
	table := t.Table("similarity", rows, cols)
	t.Note("Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, " +
		"if that request reached the model and its answer was stored")
	t.Set("threshold (%)", threshold)
	if ttl > 0 {
		t.Set("time to live (minutes)", ttl)
	}
	t.Set("model calls", 0)
	t.Set("calls saved", 0)
	t.Set("wrong answers served", 0)
	calls, saved, wrong := serve(requests, threshold, ttl, table, t)
	if saved == 0 {
		t.Note("Nothing reaches " + strconv.Itoa(threshold) + "%: all " + strconv.Itoa(calls) +
			" requests go to the model and the cache saves nothing")
	} else {
		t.Note(strconv.Itoa(calls) + " of " + strconv.Itoa(count) + " requests reached the model and " +
			strconv.Itoa(saved) + " were answered from the cache, " + strconv.Itoa(wrong) + " of them wrongly")
	}
}
