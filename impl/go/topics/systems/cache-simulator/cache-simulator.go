// A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
// processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
// its set, and when they are all taken the line least recently used is replaced. The same addresses run
// through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
// every miss is classified: compulsory (the block was never read before), capacity (even the fully
// associative cache had evicted it) or conflict (only the set it maps to was too small).
package cachesimulator

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const (
	hits       = 0 // columns of the misses table
	compulsory = 1
	capacity   = 2
	conflict   = 3
)

var states = []string{"done", "frontier", "target", "rejected"} // how each outcome is marked

const (
	tagCol   = 0 // columns of the cache table
	wordsCol = 1
	usedCol  = 2
)

// access is the result of one access: whether it hit, the line that holds the block now, and the
// tag that line held.
type access struct {
	hit     bool
	line    int
	evicted int
}

// cache has lines lines of block words, grouped into sets of ways lines. A block may only go into
// the set numbered (block number mod sets); within the set a miss replaces the line least recently
// used.
type cache struct {
	ways  int
	sets  int
	block int
	tag   []int // line w of set s is line s * ways + w; -1 while it holds nothing
	used  []int // when each line was last used
}

func newCache(lines, ways, block int) *cache {
	c := &cache{ways: ways, sets: lines / ways, block: block, tag: make([]int, lines), used: make([]int, lines)}
	for line := range c.tag {
		c.tag[line] = -1
		c.used[line] = -1
	}
	return c
}

func (c *cache) tagOf(address int) int {
	return address / c.block / c.sets
}

func (c *cache) setOf(address int) int {
	return address / c.block % c.sets
}

func (c *cache) offsetOf(address int) int {
	return address % c.block
}

// access reads the word at address at time now.
func (c *cache) access(address, now int) access {
	wanted := c.tagOf(address)
	first := c.setOf(address) * c.ways
	victim := first
	for line := first; line < first+c.ways; line++ {
		if c.tag[line] == wanted {
			c.used[line] = now
			return access{true, line, -1}
		}
		if c.used[line] < c.used[victim] {
			victim = line // an empty line has never been used, so it goes first
		}
	}
	evicted := c.tag[victim]
	c.tag[victim] = wanted
	c.used[victim] = now
	return access{false, victim, evicted}
}

func lineNames(lines, ways int) []string {
	sets := lines / ways
	var names []string
	for s := 0; s < sets; s++ {
		for w := 0; w < ways; w++ {
			switch {
			case ways == 1:
				names = append(names, "set "+strconv.Itoa(s))
			case sets == 1:
				names = append(names, "way "+strconv.Itoa(w))
			default:
				names = append(names, "set "+strconv.Itoa(s)+" way "+strconv.Itoa(w))
			}
		}
	}
	return names
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Hit")
	t.Legend("frontier", "Compulsory miss")
	t.Legend("target", "Capacity miss")
	t.Legend("rejected", "Conflict miss")
	block := input.Get("block").Int()
	lines := input.Get("lines").Int()
	shownWays := input.Get("ways").Int()
	addresses := input.Get("addresses").Ints()
	associativity := []int{1}
	for associativity[len(associativity)-1] < lines {
		associativity = append(associativity, associativity[len(associativity)-1]*2)
	}
	rows := len(associativity)
	var names []string
	caches := make([]*cache, rows)
	for k := 0; k < rows; k++ {
		ways := associativity[k]
		if ways == 1 {
			names = append(names, "direct-mapped")
		} else {
			names = append(names, strconv.Itoa(ways)+"-way")
		}
		caches[k] = newCache(lines, ways, block)
	}
	shown := slices.Index(associativity, shownWays) // the cache drawn line by line
	var blocks []int
	for _, a := range addresses {
		blocks = append(blocks, a/block)
	}
	slices.Sort(blocks)
	blocks = slices.Compact(blocks)
	var blockNames []string // the blocks the program touches
	for _, number := range blocks {
		blockNames = append(blockNames, "block "+strconv.Itoa(number))
	}
	var offsets []string
	for k := 0; k < block; k++ {
		offsets = append(offsets, "+"+strconv.Itoa(k))
	}
	memory := t.Table("memory", blockNames, offsets)
	for row := range blocks {
		for k := 0; k < block; k++ {
			memory.Set(row, k, blocks[row]*block+k)
		}
	}
	table := t.Table("cache", lineNames(lines, shownWays), []string{"tag", "words", "last use"})
	counts := t.Table("misses", names, []string{"hits", "compulsory", "capacity", "conflict"})
	tally := make([][4]int, rows)
	for row := 0; row < rows; row++ {
		for column := 0; column < 4; column++ {
			counts.Set(row, column, 0)
		}
	}
	seen := map[int]bool{} // blocks read at least once
	var explained [4]bool
	for now, address := range addresses {
		tag := caches[shown].tagOf(address)
		index := caches[shown].setOf(address)
		t.Set("address", strconv.Itoa(address)+" = tag "+strconv.Itoa(tag)+", set "+strconv.Itoa(index)+", offset "+
			strconv.Itoa(caches[shown].offsetOf(address)))
		number := address / block
		firstTime := !seen[number]
		seen[number] = true
		results := make([]access, rows)
		for k := 0; k < rows; k++ {
			results[k] = caches[k].access(address, now)
		}
		held := results[rows-1].hit // did the fully associative cache, the last, still hold the block?
		kinds := make([]int, rows)
		for row := 0; row < rows; row++ {
			var outcome int
			switch {
			case results[row].hit:
				outcome = hits
			case firstTime:
				outcome = compulsory
			case !held:
				outcome = capacity
			default:
				outcome = conflict
			}
			kinds[row] = outcome
			tally[row][outcome]++
			counts.Set(row, outcome, tally[row][outcome])
		}
		result := results[shown]
		kind := kinds[shown]
		if !result.hit {
			table.Set(result.line, tagCol, tag)
			table.SetText(result.line, wordsCol, strconv.Itoa(number*block)+"-"+strconv.Itoa(number*block+block-1))
		}
		table.Set(result.line, usedCol, now)
		table.Mark(result.line, tagCol, states[kind])
		memory.Mark(slices.Index(blocks, number), caches[shown].offsetOf(address), states[kind])
		if kind != hits && !explained[kind] {
			explained[kind] = true
			switch kind {
			case compulsory:
				t.Note("Block " + strconv.Itoa(number) + " has never been read: a compulsory miss brings in all " +
					strconv.Itoa(block) + " words, " + strconv.Itoa(number*block) + " to " + strconv.Itoa(number*block+block-1))
			case capacity:
				t.Note("Block " + strconv.Itoa(number) + " was read before and evicted: even a fully associative cache of " +
					strconv.Itoa(lines) + " lines would have lost it. A capacity miss")
			default:
				t.Note("Block " + strconv.Itoa(number) + " was pushed out of set " + strconv.Itoa(index) +
					" by other blocks that map to it, " +
					"though a fully associative cache of the same size still holds it: a conflict miss. " +
					"It replaces tag " + strconv.Itoa(result.evicted))
			}
		}
	}
	var summary []string
	for row := 0; row < rows; row++ {
		summary = append(summary, names[row]+" "+strconv.Itoa(tally[row][hits]))
	}
	t.Note("Hits out of " + strconv.Itoa(len(addresses)) + ": " + strings.Join(summary, ", "))
}
