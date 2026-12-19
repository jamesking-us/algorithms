// Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//
// Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
// and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
// the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
// the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
// company are pulled towards the same context vectors, so their embeddings move together.
package word2vec

import (
	"slices"
	"strings"

	"algoviz"
	"algoviz/fmath"
)

// embeddings holds an embedding and a context vector, each two numbers, for every word of the vocabulary.
type embeddings struct {
	vectors  [][]float64
	contexts [][]float64
}

func newEmbeddings(words int, prng *algoviz.Prng) *embeddings {
	// Small random starting vectors: identical vectors would get identical updates for ever.
	m := &embeddings{}
	for w := 0; w < words; w++ {
		x := prng.NextDouble() - 0.5
		y := prng.NextDouble() - 0.5
		m.vectors = append(m.vectors, []float64{x, y})
	}
	for w := 0; w < words; w++ {
		x := prng.NextDouble() - 0.5
		y := prng.NextDouble() - 0.5
		m.contexts = append(m.contexts, []float64{x, y})
	}
	return m
}

// score is sigmoid(u_context . v_word): the model's belief that context appears near word.
func (m *embeddings) score(word, context int) float64 {
	v := m.vectors[word]
	u := m.contexts[context]
	return fmath.Sigmoid(u[0]*v[0] + u[1]*v[1])
}

// update takes one logistic-regression step on the pair: label 1 for a true neighbour, 0 for a
// negative sample. It moves the context vector now and adds the embedding's share to step.
// Returns the pair's loss.
func (m *embeddings) update(word, context int, label, rate float64, step []float64) float64 {
	p := m.score(word, context)
	errorTerm := p - label // the slope of the cross-entropy with respect to u . v
	v := m.vectors[word]
	u := m.contexts[context]
	step[0] -= rate * errorTerm * u[0]
	step[1] -= rate * errorTerm * u[1]
	u[0] -= rate * errorTerm * v[0]
	u[1] -= rate * errorTerm * v[1]
	if label == 1.0 {
		return -fmath.Log(max(p, 1e-12))
	}
	return -fmath.Log(max(1.0-p, 1e-12))
}

// pairs is every (centre, neighbour) pair within window places of each other in the same sentence, in reading order.
func pairs(sentences [][]int, window int) [][2]int {
	var result [][2]int
	for _, sentence := range sentences {
		for i := range sentence {
			for j := i - window; j <= i+window; j++ {
				if j != i && j >= 0 && j < len(sentence) {
					result = append(result, [2]int{sentence[i], sentence[j]})
				}
			}
		}
	}
	return result
}

// epoch makes one pass over every pair. Returns the average loss per pair.
func epoch(model *embeddings, training [][2]int, corpus []int, negatives int, rate float64,
	plane *algoviz.Plane, points []int, prng *algoviz.Prng) float64 {
	total := 0.0
	for _, pair := range training {
		word := pair[0]
		context := pair[1]
		plane.Pair(points[word], points[context])
		step := []float64{0.0, 0.0}
		total += model.update(word, context, 1.0, rate, step)
		for n := 0; n < negatives; n++ {
			// A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
			sample := corpus[prng.NextInt(len(corpus))]
			if sample != context {
				total += model.update(word, sample, 0.0, rate, step)
			}
		}
		v := model.vectors[word]
		v[0] += step[0]
		v[1] += step[1]
		plane.Move(points[word], v[0], v[1])
	}
	return total / float64(len(training))
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	var vocabulary []string
	var sentences [][]int
	for _, text := range input.Get("sentences").Items() {
		var sentence []int
		for _, token := range strings.Split(text.Str(), " ") {
			if !slices.Contains(vocabulary, token) {
				vocabulary = append(vocabulary, token)
			}
			sentence = append(sentence, slices.Index(vocabulary, token))
		}
		sentences = append(sentences, sentence)
	}
	var corpus []int
	for _, sentence := range sentences {
		corpus = append(corpus, sentence...)
	}
	training := pairs(sentences, input.Get("window").Int())
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	model := newEmbeddings(len(vocabulary), prng)

	plane := t.Plane("embeddings", input.Get("plane"))
	var points []int
	for w := range vocabulary {
		point := plane.AddPoint(model.vectors[w][0], model.vectors[w][1], vocabulary[w], "dot")
		plane.Group(point, input.Get("groups").At(w).Int())
		points = append(points, point)
	}
	chart := t.Plot("loss", []string{"loss"}, "epoch", "loss per pair")
	t.Set("pairs", len(training))
	negatives := input.Get("negatives").Int()
	rate := input.Get("rate").Float()
	epochs := input.Get("epochs").Int()
	every := input.Get("every").Int()
	for e := 1; e <= epochs; e++ {
		loss := epoch(model, training, corpus, negatives, rate, plane, points, prng)
		if e == 1 {
			t.Note("Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs")
			t.Pause() // training goes on, but its steps are no longer recorded
		}
		if e%every == 0 || e == epochs {
			t.Resume()
			t.Set("epoch", e)
			for w := range vocabulary {
				plane.Move(points[w], model.vectors[w][0], model.vectors[w][1])
			}
			chart.Add("loss", float64(e), loss)
			t.Pause()
		}
	}
	t.Resume()
}
