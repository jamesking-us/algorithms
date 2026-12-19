// Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.
//
// Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
// product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
// each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
// so that they do not grow to fit noise:
//
//	p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)
//
// The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.
package matrixfactorization

import (
	"strconv"
	"strings"

	"algoviz"
)

type rating struct {
	user, item int
	value      float64
}

type cell struct {
	user, item int
}

// predict is p_u . q_i, untraced.
func predict(users, items *algoviz.Grid, u, i int) float64 {
	total := 0.0
	for f := 0; f < users.Cols(); f++ {
		total += users.RealValue(u, f) * items.RealValue(i, f)
	}
	return total
}

// sgdStep makes one update from one known rating; returns the error before it.
func sgdStep(users, items *algoviz.Grid, u, i int, value, rate, penalty float64) float64 {
	errorTerm := value - predict(users, items, u, i)
	for f := 0; f < users.Cols(); f++ {
		p := users.RealValue(u, f)
		q := items.RealValue(i, f)
		users.SetReal(u, f, p+rate*(errorTerm*q-penalty*p))
		items.SetReal(i, f, q+rate*(errorTerm*p-penalty*q))
	}
	return errorTerm
}

func meanSquaredError(users, items *algoviz.Grid, known []rating) float64 {
	total := 0.0
	for _, r := range known {
		e := r.value - predict(users, items, r.user, r.item)
		total += e * e
	}
	return total / float64(len(known))
}

// fillGaps writes the prediction into every cell that had no rating.
func fillGaps(ratings, users, items *algoviz.Grid, gaps []cell) {
	for _, g := range gaps {
		ratings.SetReal(g.user, g.item, predict(users, items, g.user, g.item))
	}
}

// factorize trains on the known ratings for a number of epochs. The first epoch is shown in full;
// after that the error is plotted every epoch, and the tables are brought up to date every every
// epochs and at the end.
func factorize(ratings, users, items *algoviz.Grid, chart *algoviz.Plot, t *algoviz.Tracer,
	prng *algoviz.Prng, epochs, every int, rate, penalty float64) float64 {
	var known []rating
	var gaps []cell
	for u := 0; u < ratings.Rows(); u++ {
		for i := 0; i < ratings.Cols(); i++ {
			if ratings.Value(u, i) != 0 {
				known = append(known, rating{u, i, ratings.RealValue(u, i)})
			} else {
				gaps = append(gaps, cell{u, i})
			}
		}
	}
	for _, g := range gaps {
		ratings.Mark(g.user, g.item, "frontier")
	}
	chart.Add("mean squared error", 0, meanSquaredError(users, items, known))
	var order []int
	for k := range known {
		order = append(order, k)
	}
	for epoch := 1; epoch <= epochs; epoch++ {
		if epoch > 1 {
			t.Pause()
		}
		algoviz.Shuffle(prng, order)
		for _, k := range order {
			r := known[k]
			value := ratings.GetReal(r.user, r.item)
			sgdStep(users, items, r.user, r.item, value, rate, penalty)
		}
		t.Resume()
		errorTerm := meanSquaredError(users, items, known)
		chart.Add("mean squared error", float64(epoch), errorTerm)
		if epoch > 1 && epoch%every != 0 && epoch != epochs {
			continue
		}
		if epoch > 1 {
			for u := 0; u < users.Rows(); u++ { // the tables were not shown changing while recording was paused
				for f := 0; f < users.Cols(); f++ {
					users.SetReal(u, f, users.RealValue(u, f))
				}
			}
			for i := 0; i < items.Rows(); i++ {
				for f := 0; f < items.Cols(); f++ {
					items.SetReal(i, f, items.RealValue(i, f))
				}
			}
		}
		t.Set("epoch", epoch)
		t.Set("mean squared error", errorTerm)
		fillGaps(ratings, users, items, gaps)
		if epoch == 1 && epochs > 1 {
			t.Note("Skipping ahead: the tables are shown again every " + strconv.Itoa(every) + " epochs")
		}
	}
	return meanSquaredError(users, items, known)
}

func quoted(names []string) string {
	var out []string
	for _, name := range names {
		out = append(out, "\""+name+"\"")
	}
	return "[" + strings.Join(out, ", ") + "]"
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("frontier", "Predicted")
	names := input.Get("users").Strs()
	titles := input.Get("items").Strs()
	k := input.Get("factors").Int()
	var ratingRows []string
	for _, row := range input.Get("ratings").Items() {
		var cells []string
		for _, r := range row.Items() {
			if r.IsNull() {
				cells = append(cells, "null")
			} else {
				cells = append(cells, strconv.Itoa(r.Int()))
			}
		}
		ratingRows = append(ratingRows, "["+strings.Join(cells, ", ")+"]")
	}
	ratings := t.Grid("ratings", algoviz.MustParseJSON("{\"values\": ["+strings.Join(ratingRows, ", ")+
		"], \"row_labels\": "+quoted(names)+", \"col_labels\": "+quoted(titles)+"}"))
	var factorLabels []string
	for f := 1; f <= k; f++ {
		factorLabels = append(factorLabels, "\"f"+strconv.Itoa(f)+"\"")
	}
	factors := "[" + strings.Join(factorLabels, ", ") + "]"
	prng := algoviz.NewPrng(uint64(input.Get("seed").Int()))
	// Small random starting vectors, users first, then items.
	var start []string
	for r := 0; r < len(names)+len(titles); r++ {
		var row []string
		for f := 0; f < k; f++ {
			row = append(row, strconv.FormatFloat(0.1+0.4*prng.NextDouble(), 'g', -1, 64))
		}
		start = append(start, "["+strings.Join(row, ", ")+"]")
	}
	users := t.Grid("users", algoviz.MustParseJSON("{\"values\": ["+strings.Join(start[:len(names)], ", ")+
		"], \"row_labels\": "+quoted(names)+", \"col_labels\": "+factors+"}"))
	items := t.Grid("items", algoviz.MustParseJSON("{\"values\": ["+strings.Join(start[len(names):], ", ")+
		"], \"row_labels\": "+quoted(titles)+", \"col_labels\": "+factors+"}"))
	chart := t.Plot("training", []string{"mean squared error"}, "epoch", "mean squared error")
	factorize(ratings, users, items, chart, t, prng, input.Get("epochs").Int(), input.Get("every").Int(),
		input.Get("rate").Float(), input.Get("penalty").Float())
}
