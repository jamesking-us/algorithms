package algoviz

// Prng is SplitMix64, as specified in spec/trace-v1.md. Every tracer library implements exactly
// this generator, so randomized algorithms make the same choices in every language. Never use
// math/rand in a topic.
type Prng struct {
	state uint64
}

// NewPrng starts a generator from a seed.
func NewPrng(seed uint64) *Prng {
	return &Prng{state: seed}
}

// NextU64 returns the next 64 random bits.
func (p *Prng) NextU64() uint64 {
	p.state += 0x9E3779B97F4A7C15
	z := p.state
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9
	z = (z ^ (z >> 27)) * 0x94D049BB133111EB
	return z ^ (z >> 31)
}

// NextInt returns a uniform-enough integer in [0, bound). bound must be at least 1.
func (p *Prng) NextInt(bound int) int {
	if bound < 1 {
		panic("NextInt needs a bound of at least 1")
	}
	return int(p.NextU64() % uint64(bound))
}

// NextDouble returns a float64 in [0, 1).
func (p *Prng) NextDouble() float64 {
	return float64(p.NextU64()>>11) * (1.0 / 9007199254740992.0)
}

// NextGaussian is approximately standard normal: the sum of twelve uniform numbers, minus six.
func (p *Prng) NextGaussian() float64 {
	total := 0.0
	for k := 0; k < 12; k++ {
		total += p.NextDouble()
	}
	return total - 6.0
}

// Shuffle puts the n items that swap exchanges in random order, as in math/rand:
// for i = n-1 down to 1, swap(i, NextInt(i+1)).
func (p *Prng) Shuffle(n int, swap func(i, j int)) {
	for i := n - 1; i > 0; i-- {
		j := p.NextInt(i + 1)
		swap(i, j)
	}
}

// Shuffle puts a slice in random order: Shuffle(prng, order).
func Shuffle[T any](p *Prng, items []T) {
	p.Shuffle(len(items), func(i, j int) { items[i], items[j] = items[j], items[i] })
}
