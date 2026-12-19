// Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known
// in advance.
package reservoirsampling

import "algoviz"

// reservoirSample returns k items of the stream, read once from front to back, every item equally
// likely to be among them.
func reservoirSample(stream *algoviz.Array, k int, prng *algoviz.Prng, t *algoviz.Tracer) []int {
	reservoir := t.Array("reservoir", make([]int, k))
	keptFrom := make([]int, k) // where in the stream each kept item came from, to colour the picture
	for i := range keptFrom {
		keptFrom[i] = -1
	}
	for i := 0; i < stream.Len(); i++ {
		stream.Pointer("item", i)
		item := stream.Get(i)
		var slot int
		if i < k {
			slot = i // the first k items fill the reservoir
		} else {
			slot = prng.NextInt(i + 1) // one of i + 1 positions: k of them are in the reservoir
			t.Set("random position", slot)
		}
		if slot < k {
			if keptFrom[slot] >= 0 {
				stream.Mark(keptFrom[slot], "rejected") // the item that was there leaves the sample
			}
			reservoir.Set(slot, item)
			keptFrom[slot] = i
			stream.Mark(i, "path")
		} else {
			stream.Mark(i, "rejected")
		}
	}
	stream.Pointer("item", -1)
	return reservoir.Values()[:min(k, stream.Len())]
}

func Run(input algoviz.JSON, t *algoviz.Tracer) {
	reservoirSample(t.Array("stream", input.Get("stream").Ints()), input.Get("k").Int(),
		algoviz.NewPrng(uint64(input.Get("seed").Int())), t)
}
