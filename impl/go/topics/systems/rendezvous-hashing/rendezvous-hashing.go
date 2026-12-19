// Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
// and belongs to the server with the highest score. When a server leaves, only its own keys move,
// each to its runner-up; when one joins, it takes only the keys on which it now scores highest.
package rendezvoushashing

import (
	"slices"
	"strconv"

	"algoviz"
)

type rendezvousHashing struct {
	t       *algoviz.Tracer
	servers []string // every server that may ever be up: its number is its place here
	keys    []string
	scores  *algoviz.Grid
	holders *algoviz.Buckets
	up      []bool
	left    []bool // has left at some time, so its column is struck out
	owner   []int
}

func newRendezvousHashing(t *algoviz.Tracer, servers, keys []string) *rendezvousHashing {
	h := &rendezvousHashing{t: t, servers: servers, keys: keys, scores: t.Table("scores", keys, servers),
		holders: t.Buckets("servers", len(servers), servers...), up: make([]bool, len(servers)),
		left: make([]bool, len(servers)), owner: make([]int, len(keys))}
	for k := range h.owner {
		h.owner[k] = -1
	}
	return h
}

// hashOf returns a 32-bit number computed from every letter of the text, then scrambled so that
// texts differing in one letter get unrelated numbers.
func hashOf(text string) uint32 {
	var h uint32
	for i := 0; i < len(text); i++ {
		h = h*37 + uint32(text[i]) // uint32 arithmetic wraps at 32 bits
	}
	h ^= h >> 16
	h *= 0x85EBCA6B
	h ^= h >> 13
	h *= 0xC2B2AE35
	h ^= h >> 16
	return h
}

// score returns the weight of a key on a server: a hash of the two names together, from 0 to 999.
func score(key, server string) int {
	return int(hashOf(key+"@"+server) % 1000)
}

// place scores key k on every server that is up and gives it to the highest. Ties go to the
// earlier server.
func (h *rendezvousHashing) place(k int) int {
	best := -1
	bestScore := -1
	for s := range h.servers {
		if h.up[s] {
			value := score(h.keys[k], h.servers[s])
			h.scores.Set(k, s, value)
			if value > bestScore {
				best = s
				bestScore = value
			}
		}
	}
	h.assign(k, best)
	return best
}

// assign moves key k to server s: out of its old server's list, into the new one's.
func (h *rendezvousHashing) assign(k, s int) {
	old := h.owner[k]
	if old >= 0 {
		if h.up[old] {
			h.scores.Mark(k, old, "idle") // a server that has gone keeps its column struck out
		}
		for i := 0; i < h.holders.Size(old); i++ {
			if h.holders.PeekKey(old, i) == k {
				h.holders.Remove(old, i)
				break
			}
		}
	}
	h.owner[k] = s
	h.scores.Mark(k, s, "done")
	h.holders.PutLabelled(s, k, h.keys[k])
}

// leave takes a server away. Each of its keys goes to the best of the servers still up, read from
// the scores already known; no other key moves. It returns how many keys moved.
func (h *rendezvousHashing) leave(s int) int {
	h.up[s] = false
	h.left[s] = true
	for k := range h.keys {
		h.scores.Mark(k, s, "rejected")
	}
	moved := 0
	for k := range h.keys {
		if h.owner[k] != s {
			continue
		}
		best := -1
		bestScore := -1
		for other := range h.servers {
			if h.up[other] {
				value := h.scores.Get(k, other)
				if value > bestScore {
					best = other
					bestScore = value
				}
			}
		}
		h.assign(k, best)
		moved++
	}
	return moved
}

// join brings a server up. It scores every key, and takes a key only where it beats the key's
// present owner. It returns how many keys moved.
func (h *rendezvousHashing) join(s int) int {
	h.up[s] = true
	moved := 0
	for k := range h.keys {
		if h.left[s] {
			h.scores.Mark(k, s, "idle")
		}
		value := score(h.keys[k], h.servers[s])
		h.scores.Set(k, s, value)
		current := h.scores.Get(k, h.owner[k])
		if value > current || (value == current && s < h.owner[k]) {
			h.assign(k, s)
			moved++
		}
	}
	h.left[s] = false
	return moved
}

// lookup finds a key's server as a client would: the highest score among the servers that are up.
func (h *rendezvousHashing) lookup(k int) int {
	best := -1
	bestScore := -1
	for s := range h.servers {
		if h.up[s] {
			value := h.scores.Get(k, s)
			if value > bestScore {
				best = s
				bestScore = value
			}
		}
	}
	h.t.Note(h.keys[k] + " scores " + strconv.Itoa(bestScore) + " on " + h.servers[best] +
		", higher than on any other server that is up")
	return best
}

func (h *rendezvousHashing) countUp() int {
	count := 0
	for _, on := range h.up {
		if on {
			count++
		}
	}
	return count
}

// movedByModulo returns how many keys would change server under hash mod servers when the number
// of servers changes.
func (h *rendezvousHashing) movedByModulo(before, after int) int {
	moved := 0
	for _, key := range h.keys {
		hash := hashOf(key)
		if hash%uint32(before) != hash%uint32(after) {
			moved++
		}
	}
	return moved
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Highest score: owner")
	t.Legend("rejected", "Server gone")
	servers := input.Get("servers").Strs()
	keys := input.Get("keys").Strs()
	hrw := newRendezvousHashing(t, servers, keys)
	for _, name := range input.Get("up").Items() {
		hrw.up[slices.Index(servers, name.Str())] = true
	}
	for k := range keys {
		hrw.place(k)
	}
	for _, operation := range input.Get("operations").Items() {
		op := operation.At(0).Str()
		what := operation.At(1).Str()
		before := hrw.countUp()
		if op == "leave" && hrw.up[slices.Index(servers, what)] && before > 1 {
			moved := hrw.leave(slices.Index(servers, what))
			modulo := hrw.movedByModulo(before, before-1)
			t.Note(strconv.Itoa(moved) + " of " + strconv.Itoa(len(keys)) + " keys moved off " + what +
				". Under hash mod servers, going from " + strconv.Itoa(before) + " to " + strconv.Itoa(before-1) +
				" would move " + strconv.Itoa(modulo))
		} else if op == "join" && !hrw.up[slices.Index(servers, what)] {
			moved := hrw.join(slices.Index(servers, what))
			modulo := hrw.movedByModulo(before, before+1)
			t.Note(strconv.Itoa(moved) + " of " + strconv.Itoa(len(keys)) + " keys moved to " + what +
				". Under hash mod servers, going from " + strconv.Itoa(before) + " to " + strconv.Itoa(before+1) +
				" would move " + strconv.Itoa(modulo))
		} else if op == "lookup" {
			hrw.lookup(slices.Index(keys, what))
		}
	}
}
