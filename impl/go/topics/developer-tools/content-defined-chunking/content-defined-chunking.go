// Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
// so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
// wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
// are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
// fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
// and only the chunk around the edit is new.
package contentdefinedchunking

import (
	"slices"
	"strconv"
	"strings"

	"algoviz"
)

const base = 31       // the rolling hash treats the window as a number written in this base
const modulus = 65521 // and keeps it below this prime

// fnv1a is 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
func fnv1a(text string) uint32 {
	var h uint32 = 2166136261
	for i := 0; i < len(text); i++ {
		h ^= uint32(text[i])
		h *= 16777619
	}
	return h
}

// hex4 is a 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
func hex4(h uint32) string {
	folded := int((h >> 16) ^ (h % 65536))
	digits := "0123456789abcdef"
	var out strings.Builder
	for shift := 12; shift >= 0; shift -= 4 {
		out.WriteByte(digits[(folded>>shift)%16])
	}
	return out.String()
}

// cut ends a chunk: data[start..end). On the strip a bar goes in after it; the strip already holds one
// bar for every earlier chunk.
func cut(strip *algoviz.Text, chunks *[]string, data string, start, end int) {
	strip.Insert(end+len(*chunks), "|")
	*chunks = append(*chunks, data[start:end])
}

// fixedSize cuts every `size` bytes.
func fixedSize(data string, size int, strip *algoviz.Text) []string {
	chunks := []string{}
	start := 0
	for start < len(data) {
		end := min(start+size, len(data))
		cut(strip, &chunks, data, start, end)
		start = end
	}
	return chunks
}

// contentDefined cuts after each byte at which the hash of the last `window` bytes has no bit of `mask`
// set, but never before a chunk has `smallest` bytes, and always when it has `largest`.
func contentDefined(data string, window, mask, smallest, largest int, strip *algoviz.Text, t *algoviz.Tracer) []string {
	chunks := []string{}
	top := 1 // base to the power window - 1: the weight of the byte that leaves the window
	for k := 0; k < window-1; k++ {
		top = (top * base) % modulus
	}
	h := 0
	start := 0
	for i := 0; i < len(data); i++ {
		if i >= window { // the oldest byte leaves the window
			h = (h + modulus - (int(data[i-window])*top)%modulus) % modulus
		}
		h = (h*base + int(data[i])) % modulus // the new byte enters
		strip.Range("window", max(i-window+1, start)+len(chunks), i+len(chunks))
		t.Set("window hash", h)
		length := i + 1 - start
		if length >= largest || (length >= smallest && (h&mask) == 0) || i+1 == len(data) {
			cut(strip, &chunks, data, start, i+1)
			start = i + 1
		}
	}
	strip.Range("window", 0, -1)
	return chunks
}

// storeAgain looks each chunk up in the store by its hash. Return how many bytes are in chunks the store
// does not have, which is what a backup or a transfer of the new version costs.
func storeAgain(chunks []string, stored []uint32, strip *algoviz.Text, t *algoviz.Tracer) int {
	newBytes := 0
	at := 0 // where the chunk starts on the strip
	for _, chunk := range chunks {
		h := fnv1a(chunk)
		t.Set("chunk", chunk)
		t.Set("chunk hash", hex4(h))
		known := slices.Contains(stored, h)
		if !known {
			newBytes += len(chunk)
		}
		for k := 0; k < len(chunk); k++ {
			if known {
				strip.Mark(at+k, "done")
			} else {
				strip.Mark(at+k, "target")
			}
		}
		at += len(chunk) + 1
	}
	return newBytes
}

func newChunks(chunks []string, stored []uint32) int {
	fresh := 0
	for _, chunk := range chunks {
		if !slices.Contains(stored, fnv1a(chunk)) {
			fresh++
		}
	}
	return fresh
}

func hashes(chunks []string) []uint32 {
	stored := []uint32{}
	for _, chunk := range chunks {
		stored = append(stored, fnv1a(chunk))
	}
	return stored
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	t.Legend("done", "Chunk already stored")
	t.Legend("target", "New chunk: has to be stored")
	before := input.Get("before").Str()
	after := input.Get("after").Str()
	size := input.Get("fixed_size").Int()
	window := input.Get("window").Int()
	mask := input.Get("mask").Int()
	smallest := input.Get("min_size").Int()
	largest := input.Get("max_size").Int()
	edited := after != ""
	fixedBefore := t.Text("fixed, before", before)
	var fixedAfter *algoviz.Text
	if edited {
		fixedAfter = t.Text("fixed, after", after)
	}
	contentBefore := t.Text("content, before", before)
	var contentAfter *algoviz.Text
	if edited {
		contentAfter = t.Text("content, after", after)
	}

	chunks := fixedSize(before, size, fixedBefore)
	t.Set("fixed-size chunks", len(chunks))
	fixedCost := 0
	if fixedAfter != nil {
		stored := hashes(chunks)
		again := fixedSize(after, size, fixedAfter)
		fixedCost = storeAgain(again, stored, fixedAfter, t)
		fixedNew := newChunks(again, stored)
		t.Note("Cut every " + strconv.Itoa(size) + " bytes, the store lacks " + strconv.Itoa(fixedNew) + " of the " +
			strconv.Itoa(len(again)) + " chunks of the new version: " + strconv.Itoa(fixedCost) + " of its " +
			strconv.Itoa(len(after)) + " bytes have to be stored again")
	}

	chunks = contentDefined(before, window, mask, smallest, largest, contentBefore, t)
	t.Set("content-defined chunks", len(chunks))
	if contentAfter == nil {
		forced := 0
		shortest := len(before) // no chunk is longer than the data, and with no data both are 0
		longest := 0
		for _, chunk := range chunks {
			if len(chunk) == largest {
				forced++
			}
			shortest = min(shortest, len(chunk))
			longest = max(longest, len(chunk))
		}
		t.Note("The same " + strconv.Itoa(len(before)) + " bytes cut where the data says so: " +
			strconv.Itoa(len(chunks)) + " chunks, between " + strconv.Itoa(shortest) + " and " + strconv.Itoa(longest) +
			" bytes long. Chunks cut only because they reached the largest size allowed, " + strconv.Itoa(largest) +
			": " + strconv.Itoa(forced))
		return
	}
	stored := hashes(chunks)
	again := contentDefined(after, window, mask, smallest, largest, contentAfter, t)
	cost := storeAgain(again, stored, contentAfter, t)
	fresh := newChunks(again, stored)
	t.Note("Cut by content, the store lacks " + strconv.Itoa(fresh) + " of the " + strconv.Itoa(len(again)) +
		" chunks: " + strconv.Itoa(cost) + " of " + strconv.Itoa(len(after)) + " bytes have to be stored again, " +
		"against " + strconv.Itoa(fixedCost) + " with fixed-size chunks")
}
