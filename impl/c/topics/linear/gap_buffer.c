// Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
// fills the gap, deleting widens it, and moving the cursor carries characters across it.
#include "algoviz/topic.h"

// Characters in slots[0..gap_start-1] come before the cursor, those in slots[gap_end..] after it.
//
// The slots between are the gap, free for typing. Each slot holds one character, stored as its
// character code and shown as the character.
typedef struct {
  AvTracer *t;
  AvBuckets *slots;
  int gap_start;  // the cursor: the first free slot
  int gap_end;    // one past the last free slot
} GapBuffer;

// A character as a one-character string.
static const char *letter(int code) { return av_format("%c", (char)code); }

// The text, untraced.
static const char *to_string(const GapBuffer *buffer) {
  int count = av_buckets_count(buffer->slots);
  char *text = AV_NEW(char, count + 1);
  int n = 0;
  for (int i = 0; i < buffer->gap_start; i++) {
    text[n++] = (char)av_buckets_peek_key(buffer->slots, i, 0);
  }
  for (int i = buffer->gap_end; i < count; i++) {
    text[n++] = (char)av_buckets_peek_key(buffer->slots, i, 0);
  }
  text[n] = '\0';
  return text;
}

// Show the text with a bar at the cursor, and where the gap is.
static void show(GapBuffer *buffer) {
  const char *text = to_string(buffer);
  int cursor = buffer->gap_start;
  av_set(buffer->t, "text", av_str(av_format("%.*s|%s", cursor, text, text + cursor)));
  av_set(buffer->t, "gap",
         av_str(buffer->gap_start < buffer->gap_end ? av_format("%d..%d", buffer->gap_start, buffer->gap_end - 1)
                                                    : "none"));
}

static GapBuffer gap_buffer(AvTracer *t, int capacity, const char *text) {
  GapBuffer buffer = {t, av_buckets(t, "buffer", capacity), (int)strlen(text), capacity};
  for (int i = 0; i < buffer.gap_start; i++) {
    char ch = text[i];
    av_buckets_put_label(buffer.slots, i, ch, letter(ch));
  }
  for (int i = buffer.gap_start; i < buffer.gap_end; i++) {
    av_buckets_mark(buffer.slots, i, "frontier");
  }
  show(&buffer);
  return buffer;
}

// The gap is used up: move to an array twice the size, with the new gap at the cursor.
static void grow(GapBuffer *buffer) {
  int capacity = av_buckets_count(buffer->slots);
  AvInts before = {0};
  AvInts after = {0};
  for (int i = 0; i < buffer->gap_start; i++) {
    av_push(&before, av_buckets_peek_key(buffer->slots, i, 0));
  }
  for (int i = buffer->gap_end; i < capacity; i++) {
    av_push(&after, av_buckets_peek_key(buffer->slots, i, 0));
  }
  av_notef(buffer->t, "The gap is used up: copy the text into %d slots", 2 * capacity);
  capacity *= 2;
  av_buckets_resize(buffer->slots, capacity);
  for (int i = 0; i < before.len; i++) {
    int code = before.items[i];
    av_buckets_put_label(buffer->slots, i, code, letter(code));
  }
  buffer->gap_end = capacity - after.len;
  for (int i = 0; i < after.len; i++) {
    int code = after.items[i];
    av_buckets_put_label(buffer->slots, buffer->gap_end + i, code, letter(code));
  }
  for (int i = buffer->gap_start; i < buffer->gap_end; i++) {
    av_buckets_mark(buffer->slots, i, "frontier");
  }
}

// Type one character at the cursor: it fills the first slot of the gap.
static void insert(GapBuffer *buffer, char ch) {
  if (buffer->gap_start == buffer->gap_end) {
    grow(buffer);
  }
  av_buckets_put_label(buffer->slots, buffer->gap_start, ch, letter(ch));
  av_buckets_mark(buffer->slots, buffer->gap_start, "idle");
  buffer->gap_start++;
}

// Delete the character before the cursor: its slot joins the gap. Nothing is moved.
static void backspace(GapBuffer *buffer) {
  if (buffer->gap_start == 0) {
    return;
  }
  buffer->gap_start--;
  av_buckets_remove(buffer->slots, buffer->gap_start, 0);
  av_buckets_mark(buffer->slots, buffer->gap_start, "frontier");
}

// Put the cursor before character `position`, carrying each character it passes across the gap.
static void move_to(GapBuffer *buffer, int position) {
  while (buffer->gap_start > position) {
    // Left: the character before the gap moves to the far end of the gap.
    buffer->gap_start--;
    buffer->gap_end--;
    int code = av_buckets_peek_key(buffer->slots, buffer->gap_start, 0);
    av_buckets_remove(buffer->slots, buffer->gap_start, 0);
    av_buckets_put_label(buffer->slots, buffer->gap_end, code, letter(code));
    av_buckets_mark(buffer->slots, buffer->gap_end, "idle");
    av_buckets_mark(buffer->slots, buffer->gap_start, "frontier");
  }
  while (buffer->gap_start < position) {
    // Right: the character after the gap moves to its near end.
    int code = av_buckets_peek_key(buffer->slots, buffer->gap_end, 0);
    av_buckets_remove(buffer->slots, buffer->gap_end, 0);
    av_buckets_put_label(buffer->slots, buffer->gap_start, code, letter(code));
    av_buckets_mark(buffer->slots, buffer->gap_start, "idle");
    av_buckets_mark(buffer->slots, buffer->gap_end, "frontier");
    buffer->gap_start++;
    buffer->gap_end++;
  }
}

// The number of characters in the text.
static int length(const GapBuffer *buffer) {
  return av_buckets_count(buffer->slots) - (buffer->gap_end - buffer->gap_start);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Gap");
  GapBuffer buffer = gap_buffer(t, (int)av_get_int(input, "capacity"), av_get_str(input, "text"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "insert") == 0) {
      for (const char *ch = av_at_str(operation, 1); *ch != '\0'; ch++) {
        insert(&buffer, *ch);
      }
    } else if (strcmp(name, "backspace") == 0) {
      int count = (int)av_at_int(operation, 1);
      for (int j = 0; j < count; j++) {
        backspace(&buffer);
      }
    } else if (strcmp(name, "move") == 0) {
      int position = (int)av_at_int(operation, 1);
      move_to(&buffer, position < length(&buffer) ? position : length(&buffer));
    }
    show(&buffer);
  }
}

ALGOVIZ_TOPIC("linear/gap-buffer", run);
