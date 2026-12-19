// Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
// that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
// page whose bit is already clear.
#include "algoviz/topic.h"

// The faults LRU takes on the same references, for comparison. Untraced.
static int lru_faults(const int *references, int count, int frame_count) {
  int *recent = AV_NEW(int, frame_count + 1);  // least recently used first
  int size = 0;
  int faults = 0;
  for (int r = 0; r < count; r++) {
    const int page = references[r];
    int found = -1;
    for (int k = 0; k < size; k++) {
      if (recent[k] == page) {
        found = k;
        break;
      }
    }
    if (found >= 0) {
      for (int k = found; k + 1 < size; k++) recent[k] = recent[k + 1];
      size--;
    } else {
      faults++;
      if (size == frame_count) {
        for (int k = 0; k + 1 < size; k++) recent[k] = recent[k + 1];
        size--;
      }
    }
    recent[size++] = page;
  }
  return faults;
}

// Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
// references can be shown as a string of digits. Return the number of faults.
static int clock_policy(const int *references, int count, int frame_count, AvTracer *t) {
  const char *digits = "";
  for (int r = 0; r < count; r++) digits = av_format("%s%d", digits, references[r]);
  AvText *trace = av_text(t, "references", digits);
  int *zeros = AV_NEW(int, frame_count > 0 ? frame_count : 1);
  AvArray *frames = av_array(t, "frames", zeros, frame_count);
  AvArray *bits = av_array(t, "reference bits", zeros, frame_count);
  av_array_extent(frames, 0, frame_count);  // every frame starts empty
  av_array_extent(bits, 0, frame_count);
  int hand = 0;
  int loaded = 0;
  int faults = 0;
  av_array_pointer(frames, "hand", hand);
  av_array_pointer(bits, "hand", hand);
  for (int now = 0; now < count; now++) {
    av_text_pointer(trace, "now", now);
    int page = av_text_get(trace, now) - '0';
    int frame = -1;
    for (int f = 0; f < loaded; f++) {
      if (av_array_peek(frames, f) == page) {
        frame = f;
        break;
      }
    }
    if (frame >= 0) {
      av_array_set(bits, frame, 1);  // a hit only sets the bit: no list to reorder, unlike LRU
      av_text_mark(trace, now, "target");
      continue;
    }

    faults++;
    av_set(t, "faults", av_int(faults));
    av_text_mark(trace, now, "frontier");
    if (loaded < frame_count) {
      loaded++;  // an empty frame is still free: the hand is on it
    } else {
      while (av_array_get(bits, hand) == 1) {
        av_array_set(bits, hand, 0);  // a second chance: clear the bit and move on
        hand = (hand + 1) % frame_count;
        av_array_pointer(frames, "hand", hand);
        av_array_pointer(bits, "hand", hand);
      }
      av_notef(t, "Evict page %d: its reference bit is clear", av_array_peek(frames, hand));
    }
    av_array_set(frames, hand, page);
    av_array_set(bits, hand, 1);
    hand = (hand + 1) % frame_count;
    av_array_pointer(frames, "hand", hand);
    av_array_pointer(bits, "hand", hand);
  }
  av_text_pointer(trace, "now", -1);
  return faults;
}

static void run(const AvJson *input, AvTracer *t) {
  const int *references = av_as_ints(av_get(input, "references"));
  const int count = av_len(av_get(input, "references"));
  int frame_count = (int)av_get_int(input, "frames");
  av_set(t, "LRU faults", av_int(lru_faults(references, count, frame_count)));
  clock_policy(references, count, frame_count, t);
}

ALGOVIZ_TOPIC("systems/clock-page-replacement", run);
