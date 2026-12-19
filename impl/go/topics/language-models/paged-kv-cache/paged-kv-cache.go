// A paged key-value cache. The cache memory is cut into fixed-size pages; each request keeps a block table
// that maps its token positions, a page at a time, to whichever physical pages it was given, and free pages wait
// in a free list. A request takes a new page only when its last one is full, so it wastes less than a page,
// where a contiguous reservation sized for the longest possible text wastes the rest of that reservation.
// Requests that start with the same tokens share the pages of that prefix: a page counts its users, and a
// request that wants to write into a shared page first copies it (copy on write). When no page is free, the
// request admitted last is evicted: its pages are freed and it waits to be computed again.
//
// The tokens are words from the input and the replies are scripted: the memory management is the real
// mechanism, there is no model.
package pagedkvcache

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

func wordsOf(text string) []string {
	return strings.Fields(text)
}

type request struct {
	name       string
	arrive     int
	prompt     []string
	reply      []string
	row        int      // its row in the block tables
	tokens     []string // the tokens whose keys and values are in the cache
	written    int      // how many reply tokens it has produced, kept across an eviction
	blocks     []int    // the block table: the physical page of each logical page
	toldToWait bool     // whether a note already said it is waiting for pages
}

func newRequest(spec algoviz.JSON, row int) *request {
	return &request{
		name:   spec.Get("name").Str(),
		arrive: spec.Get("arrive").Int(),
		prompt: wordsOf(spec.Get("prompt").Str()),
		reply:  wordsOf(spec.Get("reply").Str()),
		row:    row,
	}
}

// pagedCache holds pages of pageSize slots, a reference count per page, a free list and a block table per request.
type pagedCache struct {
	t        *algoviz.Tracer
	pageSize int
	pages    *algoviz.Grid
	blocks   *algoviz.Grid
	free     *algoviz.Queue[int]
	refs     []int
	users    [][]string
}

func newPagedCache(t *algoviz.Tracer, pageCount, pageSize int, names []string, maxPages int) *pagedCache {
	c := &pagedCache{t: t, pageSize: pageSize}
	var pageLabels []string
	for p := 0; p < pageCount; p++ {
		pageLabels = append(pageLabels, "page "+strconv.Itoa(p))
	}
	var pageColumns []string
	for s := 0; s < pageSize; s++ {
		pageColumns = append(pageColumns, strconv.Itoa(s+1))
	}
	pageColumns = append(pageColumns, "refs", "used by")
	c.pages = t.Table("pages", pageLabels, pageColumns)
	var blockColumns []string
	for b := 0; b < maxPages; b++ {
		blockColumns = append(blockColumns, strconv.Itoa(b*pageSize+1)+"-"+strconv.Itoa(b*pageSize+pageSize))
	}
	c.blocks = t.Table("block tables", names, blockColumns)
	c.free = t.Queue("free pages")
	c.refs = make([]int, pageCount)
	for p := 0; p < pageCount; p++ {
		c.users = append(c.users, nil)
	}
	for p := 0; p < pageCount; p++ {
		c.free.Push(p)
	}
	return c
}

func (c *pagedCache) pageCount() int {
	return len(c.refs)
}

// showUsers shows how many requests use a page, and which.
func (c *pagedCache) showUsers(page int) {
	c.pages.Set(page, c.pageSize, c.refs[page])
	if c.refs[page] > 1 {
		c.pages.Mark(page, c.pageSize, "visited")
	} else {
		c.pages.Mark(page, c.pageSize, "idle")
	}
	if len(c.users[page]) > 0 {
		c.pages.SetText(page, c.pageSize+1, strings.Join(c.users[page], ","))
	} else {
		c.pages.Clear(page, c.pageSize+1)
	}
}

// take is a page from the front of the free list, now used by the request alone.
func (c *pagedCache) take(r *request) int {
	page := c.free.Pop()
	c.refs[page] = 1
	c.users[page] = []string{r.name}
	c.showUsers(page)
	return page
}

// share adds one more user for a page that holds the same tokens the request starts with.
func (c *pagedCache) share(r *request, page int) {
	c.refs[page]++
	c.users[page] = append(c.users[page], r.name)
	c.showUsers(page)
	r.blocks = append(r.blocks, page)
	c.blocks.Set(r.row, len(r.blocks)-1, page)
	c.blocks.Mark(r.row, len(r.blocks)-1, "visited")
}

// drop: the request stops using a page; a page nobody uses goes back on the free list, emptied.
func (c *pagedCache) drop(r *request, page int) {
	c.refs[page]--
	if at := slices.Index(c.users[page], r.name); at >= 0 {
		c.users[page] = slices.Delete(c.users[page], at, at+1)
	}
	if c.refs[page] == 0 {
		for s := 0; s < c.pageSize; s++ {
			c.pages.Clear(page, s)
		}
		c.free.Push(page)
	}
	c.showUsers(page)
}

// needsPage is whether writing the request's next token needs a free page: a new one, or a private copy.
func (c *pagedCache) needsPage(r *request) bool {
	position := len(r.tokens)
	return position%c.pageSize == 0 || c.refs[r.blocks[position/c.pageSize]] > 1
}

// appendToken writes one token's keys and values. The caller makes sure a page is free if one is needed.
func (c *pagedCache) appendToken(r *request, token string) {
	position := len(r.tokens)
	block := position / c.pageSize
	slot := position % c.pageSize
	if slot == 0 {
		fresh := c.take(r)
		r.blocks = append(r.blocks, fresh)
		c.blocks.Set(r.row, block, fresh)
	} else if c.refs[r.blocks[block]] > 1 {
		shared := r.blocks[block]
		cp := c.take(r)
		for s := 0; s < slot; s++ {
			c.pages.SetText(cp, s, r.tokens[block*c.pageSize+s])
		}
		c.t.Note("Copy on write: " + r.name + " is about to write into page " + strconv.Itoa(shared) + ", which " +
			strconv.Itoa(c.refs[shared]-1) + " other request(s) also use, so it copies the page to page " +
			strconv.Itoa(cp) + " first")
		c.drop(r, shared)
		r.blocks[block] = cp
		c.blocks.Set(r.row, block, cp)
		c.blocks.Mark(r.row, block, "idle")
	}
	page := r.blocks[block]
	r.tokens = append(r.tokens, token)
	c.pages.SetText(page, slot, token)
}

// release gives back every page of a request that finished or was evicted.
func (c *pagedCache) release(r *request) {
	for block := 0; block < len(r.blocks); block++ {
		c.drop(r, r.blocks[block])
		c.blocks.Clear(r.row, block)
		c.blocks.Mark(r.row, block, "idle")
	}
	r.blocks = nil
	r.tokens = nil
}

// commonPrefix is how many tokens two token lists start with in common.
func commonPrefix(a, b []string) int {
	n := 0
	for n < len(a) && n < len(b) && a[n] == b[n] {
		n++
	}
	return n
}

// server admits waiting requests while there are pages for them, then lets every running request write one token.
type server struct {
	t              *algoviz.Tracer
	cache          *pagedCache
	chart          *algoviz.Plot
	maxLength      int
	requests       []*request
	waiting        *algoviz.Queue[string]
	running        []*request // in the order they were admitted
	peakPaged      int
	peakContiguous int
}

// find is the request with this name.
func (s *server) find(name string) *request {
	for _, r := range s.requests {
		if r.name == name {
			return r
		}
	}
	panic("no request named " + name)
}

// textOf is everything the request's cache must hold: its prompt and the reply tokens written so far.
func textOf(r *request) []string {
	text := slices.Clone(r.prompt)
	return append(text, r.reply[:r.written]...)
}

// plan is what admitting a request takes: the request it shares pages with (or nil), how many it shares,
// and how many free pages it needs. Only whole pages of a common prefix are shared, or a last page that
// holds nothing but common prefix.
func (s *server) plan(r *request) (*request, int, int) {
	text := textOf(r)
	size := s.cache.pageSize
	var donor *request
	shared := 0
	common := 0
	for _, other := range s.running {
		n := commonPrefix(text, other.tokens)
		pages := n / size
		if n%size != 0 && n == len(other.tokens) {
			pages++
		}
		if pages > shared {
			donor = other
			shared = pages
			common = n
		}
	}
	needed := (len(text)+size-1)/size - shared
	if shared > 0 && common%size != 0 && len(text) > common {
		needed++ // the shared last page will have to be copied before the rest of the prompt is written
	}
	return donor, shared, needed
}

// admit admits waiting requests in order while the free list holds the pages they need.
func (s *server) admit() {
	t := s.t
	for !s.waiting.Empty() {
		r := s.find(s.waiting.Front())
		donor, shared, needed := s.plan(r)
		if needed > s.cache.free.Len() {
			if !r.toldToWait {
				t.Note(r.name + " waits: it needs " + strconv.Itoa(needed) + " free page(s) and " +
					strconv.Itoa(s.cache.free.Len()) + " are free")
				r.toldToWait = true
			}
			return
		}
		r.toldToWait = false
		s.waiting.Pop()
		text := textOf(r)
		for block := 0; block < shared; block++ {
			s.cache.share(r, donor.blocks[block])
		}
		if shared > 0 {
			start := min(shared*s.cache.pageSize, len(donor.tokens))
			r.tokens = slices.Clone(text[:start])
			t.Note(r.name + " starts with the same " + strconv.Itoa(start) + " tokens as " + donor.name + ": it shares " +
				strconv.Itoa(shared) + " page(s) instead of computing them again")
		}
		for i := len(r.tokens); i < len(text); i++ {
			s.cache.appendToken(r, text[i])
		}
		s.running = append(s.running, r)
	}
}

// evict frees pages for the request by evicting the request admitted last. Returns whether that was the request itself.
func (s *server) evict(r *request) bool {
	victim := s.running[len(s.running)-1]
	s.running = s.running[:len(s.running)-1]
	s.t.Note("No page is free: " + victim.name + ", admitted last, is evicted; its pages are freed and it " +
		"waits to be computed again")
	s.cache.release(victim)
	s.waiting.Push(victim.name)
	return victim == r
}

// decode: every running request writes its next reply token; a request with its whole reply finishes.
func (s *server) decode() {
	for _, r := range slices.Clone(s.running) {
		if !slices.Contains(s.running, r) {
			continue // evicted earlier in this step
		}
		evicted := false
		for !evicted && s.cache.needsPage(r) && s.cache.free.Empty() {
			evicted = s.evict(r)
		}
		if evicted {
			continue
		}
		s.cache.appendToken(r, r.reply[r.written])
		r.written++
		if r.written == len(r.reply) {
			length := len(r.tokens)
			pages := len(r.blocks)
			s.t.Note(r.name + " is done: " + strconv.Itoa(length) + " tokens in " + strconv.Itoa(pages) + " page(s), " +
				strconv.Itoa(pages*s.cache.pageSize-length) + " slot(s) unused. A contiguous reservation of " +
				strconv.Itoa(s.maxLength) + " would leave " + strconv.Itoa(s.maxLength-length) + " unused")
			at := slices.Index(s.running, r)
			s.running = slices.Delete(s.running, at, at+1)
			s.cache.release(r)
		}
	}
}

func (s *server) measure(step int) {
	tokens := 0
	for _, r := range s.running {
		tokens += len(r.tokens)
	}
	paged := (s.cache.pageCount() - s.cache.free.Len()) * s.cache.pageSize
	contiguous := len(s.running) * s.maxLength
	s.chart.Add("tokens", float64(step), float64(tokens))
	s.chart.Add("paged", float64(step), float64(paged))
	s.chart.Add("contiguous", float64(step), float64(contiguous))
	s.peakPaged = max(s.peakPaged, paged)
	s.peakContiguous = max(s.peakContiguous, contiguous)
}

func (s *server) serve() {
	finishedAll := false
	step := 0
	for !finishedAll {
		s.t.Set("step", step)
		for _, r := range s.requests {
			if r.arrive == step {
				s.waiting.Push(r.name)
			}
		}
		s.admit()
		s.decode()
		s.measure(step)
		step++
		finishedAll = true
		for _, r := range s.requests {
			if r.written < len(r.reply) {
				finishedAll = false
			}
		}
	}
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("visited", "Shared page")
	pageSize := input.Get("page_size").Int()
	pageCount := input.Get("pages").Int()
	maxLength := input.Get("max_length").Int()
	specs := input.Get("requests").Items()
	var names []string
	var requests []*request
	for i := 0; i < len(specs); i++ {
		names = append(names, specs[i].Get("name").Str())
		requests = append(requests, newRequest(specs[i], i))
	}
	maxPages := (maxLength + pageSize - 1) / pageSize
	cache := newPagedCache(t, pageCount, pageSize, names, maxPages)
	chart := t.Plot("memory", []string{"tokens", "paged", "contiguous"}, "step", "slots",
		algoviz.Steps("tokens", "paged", "contiguous"))
	chart.Reference("pool", float64(pageCount*pageSize))
	srv := &server{t: t, cache: cache, chart: chart, maxLength: maxLength, requests: requests,
		waiting: t.SymbolQueue("waiting")}
	srv.serve()
	t.Note("At the peak, pages held " + strconv.Itoa(srv.peakPaged) + " slots; contiguous reservations of " +
		strconv.Itoa(maxLength) + " would have needed " + strconv.Itoa(srv.peakContiguous) + " of the " +
		strconv.Itoa(pageCount*pageSize) + " slots in the pool")
}
