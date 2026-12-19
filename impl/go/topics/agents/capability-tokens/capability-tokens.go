// Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
// caveats and one signature. The service signs the identifier with a root key only it knows, and each
// caveat added after that is signed with the previous signature as the key. Anyone holding a token can
// add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
// would need the signature from before it, which the token no longer carries. To check a request the
// service recomputes the chain from its root key, compares the result with the token's signature, and
// then requires every caveat to hold.
//
// The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
// message authentication code: the chaining is the real mechanism, the hash is not.
package capabilitytokens

import (
	"fmt"
	"strconv"
	"strings"

	"algoviz"
)

const (
	chainCol   = 0
	serviceCol = 1
	checkCol   = 2 // the columns of the token table
)

// request is a request; drop is the caveat the holder removes before presenting the token, or -1.
type request struct {
	op   string
	path string
	time int
	drop int
}

// fnv1a is the 32-bit FNV-1a hash.
func fnv1a(text string) uint32 {
	var h uint32 = 0x811C9DC5
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return h
}

// mac is the stand-in for HMAC(key, message).
func mac(key uint32, message string) uint32 {
	return fnv1a(fmt.Sprintf("%08x", key) + ":" + message)
}

// shortForm is a signature folded to four hex digits for display.
func shortForm(signature uint32) string {
	return fmt.Sprintf("%04x", (signature>>16)^(signature&0xFFFF))
}

// holds tells whether the request satisfies the caveat. A caveat the service does not understand fails.
func holds(caveat string, r request) bool {
	space := strings.IndexByte(caveat, ' ')
	kind := caveat
	value := ""
	if space >= 0 {
		kind = caveat[:space]
		value = caveat[space+1:]
	}
	switch kind {
	case "path":
		return strings.HasPrefix(r.path, value)
	case "op":
		return r.op == value
	case "expires":
		limit, err := strconv.Atoi(value)
		if err != nil {
			panic(err)
		}
		return r.time < limit
	default:
		return false
	}
}

type token struct {
	table      *algoviz.Grid
	identifier string
	caveats    []string
	signature  uint32
}

// newToken: the service mints a token, the identifier signed with the root key. Row 0 of the table is
// the identifier and row k + 1 caveat k.
func newToken(table *algoviz.Grid, rootKey uint32, identifier string, t *algoviz.Tracer) *token {
	tk := &token{table: table, identifier: identifier, signature: mac(rootKey, identifier)}
	row := table.AddRow("id " + identifier)
	table.SetText(row, chainCol, shortForm(tk.signature))
	t.Note("The service signs the identifier " + identifier + " with its root key")
	return tk
}

// attenuate adds a caveat, signed with the current signature as the key. No root key is needed.
func (tk *token) attenuate(caveat string) {
	tk.signature = mac(tk.signature, caveat)
	tk.caveats = append(tk.caveats, caveat)
	row := tk.table.AddRow(caveat)
	tk.table.SetText(row, chainCol, shortForm(tk.signature))
}

// verify: the service recomputes the chain over the caveats presented (all but the dropped one) and
// compares it with the signature, then checks each caveat against the request.
func verify(tk *token, rootKey uint32, r request, t *algoviz.Tracer) bool {
	table := tk.table
	n := len(tk.caveats)
	expected := mac(rootKey, tk.identifier)
	table.SetText(0, serviceCol, shortForm(expected))
	last := 0
	for k := 0; k < n; k++ {
		if k == r.drop {
			table.Clear(k+1, serviceCol)
			table.SetText(k+1, checkCol, "removed")
			table.Mark(k+1, checkCol, "rejected")
			continue
		}
		expected = mac(expected, tk.caveats[k])
		table.SetText(k+1, serviceCol, shortForm(expected))
		last = k + 1
	}
	if expected != tk.signature {
		table.Mark(last, serviceCol, "rejected")
		for k := 0; k < n; k++ {
			if k != r.drop { // no caveat is looked at
				table.Clear(k+1, checkCol)
				table.Mark(k+1, checkCol, "idle")
			}
		}
		t.Note("The service's chain ends in " + shortForm(expected) + " but the token carries " +
			shortForm(tk.signature) + ": the caveats have been altered, so the request is denied")
		return false
	}
	table.Mark(last, serviceCol, "done")
	var failed []string
	for k := 0; k < n; k++ {
		caveat := tk.caveats[k]
		if holds(caveat, r) {
			table.SetText(k+1, checkCol, "holds")
			table.Mark(k+1, checkCol, "done")
		} else {
			table.SetText(k+1, checkCol, "fails")
			table.Mark(k+1, checkCol, "rejected")
			failed = append(failed, "'"+caveat+"'")
		}
	}
	if len(failed) == 0 {
		t.Note("The signature matches and every caveat holds: allowed")
	} else {
		verb := " fail"
		if len(failed) == 1 {
			verb = " fails"
		}
		t.Note("The signature matches, but " + strings.Join(failed, " and ") + verb + ": denied")
	}
	return len(failed) == 0
}

// capability mints a token, attenuates it with the caveats in order, and checks each request. A request
// may present the token with one caveat removed. Return whether each was allowed.
func capability(rootKey uint32, identifier string, caveats, addedBy []string, requests []request,
	t *algoviz.Tracer) []bool {
	table := t.Table("token", []string{}, []string{"chain", "service", "check"})
	tk := newToken(table, rootKey, identifier, t)
	holder := "service"
	for k := 0; k < len(caveats); k++ {
		if addedBy[k] != holder {
			holder = addedBy[k]
			t.Note("The token passes to the " + holder + ", which can add caveats with the signature alone")
		}
		tk.attenuate(caveats[k])
	}
	t.Set("signature", shortForm(tk.signature))
	var results []bool
	for _, r := range requests {
		t.Set("request", r.op+" "+r.path+" at "+strconv.Itoa(r.time))
		if r.drop >= 0 {
			t.Note("The holder deletes the caveat '" + caveats[r.drop] +
				"' and presents the rest with the same signature")
		}
		results = append(results, verify(tk, rootKey, r, t))
	}
	return results
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Holds")
	t.Legend("rejected", "Fails")
	var caveats []string
	var addedBy []string
	for _, c := range input.Get("caveats").Items() {
		caveats = append(caveats, c.Get("caveat").Str())
		addedBy = append(addedBy, c.Get("by").Str())
	}
	var requests []request
	for _, r := range input.Get("requests").Items() {
		drop := -1
		if r.Has("drop") {
			drop = r.Get("drop").Int()
		}
		requests = append(requests, request{r.Get("op").Str(), r.Get("path").Str(), r.Get("time").Int(), drop})
	}
	capability(uint32(input.Get("root_key").Int()), input.Get("id").Str(), caveats, addedBy, requests, t)
}
