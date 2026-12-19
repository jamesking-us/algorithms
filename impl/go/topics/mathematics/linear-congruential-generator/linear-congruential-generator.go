// Linear congruential generator: pseudo-random numbers from one multiplication, one addition and
// one remainder.
package linearcongruentialgenerator

import "algoviz"

// nextState is the whole generator: each number is computed from the one before it and from
// nothing else. The product is taken in 64 bits, where two numbers below 2^31 cannot overflow.
func nextState(state, multiplier, increment, modulus int) int {
	return (multiplier*state + increment) % modulus
}

// generate generates count numbers after the seed, watching for the first one that comes back. It
// returns the cycle (how many numbers come before it, and how long it is), and false if no number
// came back. The seed must be below the modulus, and the modulus, multiplier and increment below
// 2^31.
func generate(multiplier, increment, modulus, seed, count int, t *algoviz.Tracer) (lead, period int, ok bool) {
	numbers := make([]int, count+1)
	numbers[0] = seed
	sequence := t.Array("sequence", numbers)
	firstSeen := make([]int, modulus) // firstSeen[x]: the position where x first appeared
	for i := range firstSeen {
		firstSeen[i] = -1
	}
	firstSeen[seed] = 0
	// the period stays 0 until a number comes back
	state := seed
	for i := 1; i <= count; i++ {
		state = nextState(state, multiplier, increment, modulus)
		sequence.Set(i, state)
		if period > 0 {
			sequence.Range("repeat", lead+period, i)
		} else if firstSeen[state] < 0 {
			firstSeen[state] = i
			sequence.Range("generated", 0, i)
		} else {
			// The same number again. The next one depends only on this one, so everything repeats.
			lead = firstSeen[state]
			period = i - lead
			sequence.Mark(lead, "active")
			sequence.Mark(i, "active")
			sequence.Range("generated", 0, -1)
			if lead > 0 {
				sequence.Range("lead-in", 0, lead-1)
			}
			sequence.Range("cycle", lead, i-1)
			sequence.Range("repeat", i, i)
			t.Set("period", period)
		}
	}
	return lead, period, period > 0
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	generate(input.Get("multiplier").Int(), input.Get("increment").Int(), input.Get("modulus").Int(),
		input.Get("seed").Int(), input.Get("count").Int(), t)
}
