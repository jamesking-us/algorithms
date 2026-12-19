// Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
// the ratings give an expected score for each side, from a logistic curve of the rating difference; after
// it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
// a lot, an expected one hardly at all.
package elorating

import (
	"strconv"

	"algoviz"
	"algoviz/fmath"
)

const (
	startRating = 1500.0 // everyone's first rating
	ln10        = 2.302585092994046
	ratingCol   = 0 // the columns of the table
	winsCol     = 1
	lossesCol   = 2
)

// expectedScore is the chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)).
func expectedScore(rating, opponent float64) float64 {
	return 1.0 / (1.0 + fmath.Exp((opponent-rating)/400.0*ln10))
}

// drawnGames is a stand-in for a judge comparing two answers: pick two models at random and let the first
// win with the chance its hidden strength gives it. Return {winner, loser} pairs.
func drawnGames(strengths []int, count int, prng *algoviz.Prng) [][2]int {
	var games [][2]int
	for game := 0; game < count; game++ {
		first := prng.NextInt(len(strengths))
		second := prng.NextInt(len(strengths) - 1)
		if second >= first {
			second++
		}
		chance := expectedScore(float64(strengths[first]), float64(strengths[second]))
		if prng.NextDouble() < chance {
			games = append(games, [2]int{first, second})
		} else {
			games = append(games, [2]int{second, first})
		}
	}
	return games
}

// rate updates the ratings after each {winner, loser} game in turn and returns the final ratings.
func rate(names []string, games [][2]int, k float64, table *algoviz.Grid, chart *algoviz.Plot,
	t *algoviz.Tracer) []float64 {
	ratings := make([]float64, len(names))
	for i := range ratings {
		ratings[i] = startRating
	}
	for model := 0; model < len(names); model++ {
		table.SetReal(model, ratingCol, startRating)
		table.Set(model, winsCol, 0)
		table.Set(model, lossesCol, 0)
		chart.Add(names[model], 0, startRating)
	}
	biggest := 0.0 // the largest single change so far
	for game := 0; game < len(games); game++ {
		winner := games[game][0]
		loser := games[game][1]
		t.Set("game", strconv.Itoa(game+1)+": "+names[winner]+" beats "+names[loser])
		winnerRating := table.GetReal(winner, ratingCol)
		loserRating := table.GetReal(loser, ratingCol)
		expected := expectedScore(winnerRating, loserRating)
		change := k * (1.0 - expected) // the loser's change is k * (0 - (1 - expected)): the same size
		if expected < 0.4 && change > biggest {
			biggest = change
			t.Note("Upset: the ratings gave " + names[winner] + " a " + strconv.Itoa(int(expected*100.0+0.5)) +
				"% chance against " + names[loser] + ", so " + strconv.Itoa(int(change+0.5)) + " points change hands")
		}
		ratings[winner] = winnerRating + change
		ratings[loser] = loserRating - change
		table.SetReal(winner, ratingCol, ratings[winner])
		table.Set(winner, winsCol, table.Value(winner, winsCol)+1)
		table.SetReal(loser, ratingCol, ratings[loser])
		table.Set(loser, lossesCol, table.Value(loser, lossesCol)+1)
		chart.Add(names[winner], float64(game+1), ratings[winner])
		chart.Add(names[loser], float64(game+1), ratings[loser])
	}
	for model := 0; model < len(names); model++ {
		chart.Add(names[model], float64(len(games)), ratings[model]) // carry every line to the right edge
	}
	return ratings
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Leader")
	names := input.Get("models").Strs()
	var games [][2]int
	if input.Has("games") {
		for _, game := range input.Get("games").Items() {
			games = append(games, [2]int{game.At(0).Int(), game.At(1).Int()})
		}
	} else {
		games = drawnGames(input.Get("strengths").Ints(), input.Get("rounds").Int(),
			algoviz.NewPrng(uint64(input.Get("seed").Int())))
	}
	table := t.Table("ratings", names, []string{"rating", "wins", "losses"})
	chart := t.Plot("rating after each game", names, "game", "rating")
	k := input.Get("k").Int()
	t.Set("K", k)
	ratings := rate(names, games, float64(k), table, chart, t)
	best := 0
	for model := 1; model < len(names); model++ {
		if ratings[model] > ratings[best] {
			best = model
		}
	}
	table.Mark(best, ratingCol, "done")
	t.Note("After " + strconv.Itoa(len(games)) + " games " + names[best] + " leads with a rating of " +
		strconv.Itoa(int(ratings[best]+0.5)))
}
