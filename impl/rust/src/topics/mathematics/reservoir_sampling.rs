//! Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance.

use algoviz::prelude::*;

/// Return k items of the stream, read once from front to back, every item equally likely to be among them.
fn reservoir_sample(stream: &TracedArray, k: usize, prng: &mut Prng, t: &Tracer) -> Vec<i64> {
    let mut reservoir = t.array("reservoir", vec![0; k]);
    let mut kept_from: Vec<Option<usize>> = vec![None; k]; // where in the stream each kept item came from, to colour the picture
    for i in 0..stream.size() {
        stream.pointer("item", i);
        let item = stream.get(i);
        let slot = if i < k {
            i // the first k items fill the reservoir
        } else {
            let slot = prng.next_int(i + 1); // one of i + 1 positions: k of them are in the reservoir
            t.set("random position", slot);
            slot
        };
        if slot < k {
            if let Some(from) = kept_from[slot] {
                stream.mark(from, "rejected"); // the item that was there leaves the sample
            }
            reservoir.set(slot, item);
            kept_from[slot] = Some(i);
            stream.mark(i, "path");
        } else {
            stream.mark(i, "rejected");
        }
    }
    stream.pointer("item", -1);
    reservoir.values()[..k.min(stream.size())].to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let stream = t.array("stream", input["stream"].as_i64_vec());
    let mut prng = Prng::new(input["seed"].as_u64());
    reservoir_sample(&stream, input["k"].as_usize(), &mut prng, t);
}
