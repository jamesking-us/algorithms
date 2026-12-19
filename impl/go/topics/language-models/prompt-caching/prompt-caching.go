// Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
// The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
// is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
// next request. An entry that is not read again within the time to live expires.
//
// No language model runs here: the requests are scripted, and a block's text is a short label that
// stands for its content. The prices are illustrative.
package promptcaching

import (
	"strconv"

	"algoviz"
)

const (
	fnvOffset uint32 = 2166136261
	fnvPrime  uint32 = 16777619
)

const (
	keyCol     = 0 // the columns of the cache table
	tokensCol  = 1
	expiresCol = 2
	readsCol   = 3
)

const (
	readRow     = 0 // the rows of the bill
	writtenRow  = 1
	costRow     = 2
	uncachedRow = 3
)

type block struct {
	name, text string
	tokens     int
}

type request struct {
	at     int
	blocks []block
}

type prices struct {
	input, cacheWrite, cacheRead int
}

// fnv1a carries the 32-bit FNV-1a hash h on over the characters of text.
func fnv1a(h uint32, text string) uint32 {
	for _, ch := range text {
		h ^= uint32(ch)
		h *= fnvPrime
	}
	return h
}

// prefixKeys: keys[k] is the hash of blocks 0..k together: change one block and every later key changes.
func prefixKeys(blocks []block) []uint32 {
	var keys []uint32
	h := fnvOffset
	for _, b := range blocks {
		h = fnv1a(h, b.name+":"+b.text+"\n")
		keys = append(keys, h)
	}
	return keys
}

// shortKey gives the last four hexadecimal digits of a key, to show in a cell.
func shortKey(key uint32) string {
	digits := "0123456789abcdef"
	text := ""
	for shift := 12; shift >= 0; shift -= 4 {
		d := (key >> shift) & 15
		text += digits[d : d+1]
	}
	return text
}

// promptCache holds stored prefixes by key. Each lives ttl minutes after it was last written or read.
type promptCache struct {
	ttl     int
	entries *algoviz.Grid
	rowOf   map[uint32]int // key -> row of the live entry
	keys    []uint32       // by row
	expires []int          // by row
	reads   []int          // by row
}

func newPromptCache(ttl int, t *algoviz.Tracer) *promptCache {
	return &promptCache{ttl: ttl, rowOf: map[uint32]int{},
		entries: t.Table("cache", []string{}, []string{"key", "tokens", "expires", "reads"})}
}

// expire drops every entry whose time has run out.
func (c *promptCache) expire(now int) {
	for row := 0; row < len(c.keys); row++ {
		live, ok := c.rowOf[c.keys[row]]
		if ok && live == row && c.expires[row] <= now {
			delete(c.rowOf, c.keys[row])
			c.entries.Mark(row, expiresCol, "rejected")
		}
	}
}

// read tells whether this prefix is stored. Reading it keeps it alive for another ttl.
func (c *promptCache) read(key uint32, now int) bool {
	row, ok := c.rowOf[key]
	if !ok {
		return false
	}
	c.expires[row] = now + c.ttl
	c.reads[row]++
	c.entries.Set(row, expiresCol, c.expires[row])
	c.entries.Set(row, readsCol, c.reads[row])
	return true
}

// write stores a new prefix.
func (c *promptCache) write(key uint32, tokens, now int, label string) {
	row := c.entries.AddRow(label)
	c.rowOf[key] = row
	c.keys = append(c.keys, key)
	c.expires = append(c.expires, now+c.ttl)
	c.reads = append(c.reads, 0)
	c.entries.SetText(row, keyCol, shortKey(key))
	c.entries.Set(row, tokensCol, tokens)
	c.entries.Set(row, expiresCol, now+c.ttl)
	c.entries.Set(row, readsCol, 0)
}

// serve bills every request with the cache. Returns the total cost with it and without it.
func serve(requests []request, p prices, ttl int, t *algoviz.Tracer) (int, int) {
	longest := requests[0].blocks
	for _, r := range requests {
		if len(r.blocks) > len(longest) {
			longest = r.blocks
		}
	}
	var positions []string
	for k := 0; k < len(longest); k++ {
		positions = append(positions, strconv.Itoa(k+1)+" "+longest[k].name)
	}
	var numbers []string
	for c := 0; c < len(requests); c++ {
		numbers = append(numbers, strconv.Itoa(c+1))
	}
	prompt := t.Table("prompt", positions, numbers)
	bill := t.Table("bill", []string{"tokens read", "tokens written", "cost", "cost uncached"}, numbers)
	cache := newPromptCache(ttl, t)
	chart := t.Plot("total cost", []string{"with cache", "without cache"}, "request", "cost")
	total := 0
	totalUncached := 0
	tokensRead := 0
	tokensSent := 0
	for c := 0; c < len(requests); c++ {
		now := requests[c].at
		blocks := requests[c].blocks
		t.Set("minute", now)
		cache.expire(now)
		for k := 0; k < len(blocks); k++ {
			prompt.Set(k, c, blocks[k].tokens)
		}
		keys := prefixKeys(blocks)

		// The longest stored prefix: try the whole request first, then one block fewer each time.
		hit := len(blocks)
		for hit > 0 {
			prompt.Get(hit-1, c)
			if cache.read(keys[hit-1], now) {
				break
			}
			hit--
		}
		read := 0
		written := 0
		for k := 0; k < len(blocks); k++ {
			if k < hit {
				read += blocks[k].tokens
				prompt.Mark(k, c, "done")
			} else {
				written += blocks[k].tokens
				prompt.Mark(k, c, "frontier")
			}
		}
		if hit < len(blocks) {
			cache.write(keys[len(keys)-1], read+written, now, "request "+strconv.Itoa(c+1))
		}
		if hit == 0 && c > 0 {
			t.Note("Request " + strconv.Itoa(c+1) + ": no stored prefix matches, not even the first block alone. " +
				"All " + strconv.Itoa(written) + " tokens are written again")
		}

		cost := read*p.cacheRead + written*p.cacheWrite
		uncached := (read + written) * p.input
		bill.Set(readRow, c, read)
		bill.Set(writtenRow, c, written)
		bill.Set(costRow, c, cost)
		bill.Set(uncachedRow, c, uncached)
		total += cost
		totalUncached += uncached
		tokensRead += read
		tokensSent += read + written
		chart.Add("with cache", float64(c+1), float64(total))
		chart.Add("without cache", float64(c+1), float64(totalUncached))
		t.Set("cache hit rate", strconv.Itoa(100*tokensRead/tokensSent)+"%")
	}
	t.Set("total cost", total)
	t.Set("total cost uncached", totalUncached)
	return total, totalUncached
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Cache read")
	t.Legend("frontier", "Cache write")
	t.Legend("rejected", "Expired")
	var requests []request
	for _, item := range input.Get("requests").Items() {
		var blocks []block
		for _, b := range item.Get("blocks").Items() {
			blocks = append(blocks, block{b.At(0).Str(), b.At(1).Str(), b.At(2).Int()})
		}
		requests = append(requests, request{item.Get("at").Int(), blocks})
	}
	pr := input.Get("prices")
	p := prices{pr.Get("input").Int(), pr.Get("cache_write").Int(), pr.Get("cache_read").Int()}
	serve(requests, p, input.Get("ttl").Int(), t)
}
