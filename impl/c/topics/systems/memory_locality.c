// The same values added up twice: once from an array, once from a linked list. Both walks visit every value
// once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
// a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
// several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
// need a fetch for every node. How many depends on where the nodes are, which the input decides.
#include "algoviz/topic.h"

enum { VALUE, NEXT };  // the first two words of a node; any others are never read here
enum { END = -1 };     // the next address of the last node
enum { WORDS, USED };  // columns of the cache table
enum { HIT, MISS, FULL };  // what has been explained

typedef struct {
  int address;
  int value;
  const char *text;  // how to show it
} Word;

// The words the walks can read, and a fully associative cache of `capacity` lines of `line` words in front.
typedef struct {
  AvTracer *t;
  const Word *contents;  // in order of address
  int count;
  int line;
  int capacity;
  AvInts numbers;  // the lines that hold anything
  AvGrid *grid;
  AvGrid *table;
  AvInts touched;  // addresses that already have a mark
  bool explained[3];
  int *held;  // the line in each slot, -1 while it is empty
  int *used;  // the read that last used each slot
  int reads;
  int hits;
  int misses;
} Memory;

static const char *span(const Memory *m, int number) {
  return av_format("%d-%d", number * m->line, number * m->line + m->line - 1);
}

static void init_memory(Memory *m, const Word *contents, int count, int line, int capacity, AvTracer *t) {
  *m = (Memory){.t = t, .contents = contents, .count = count, .line = line, .capacity = capacity};
  for (int k = 0; k < count; k++) {
    const int number = contents[k].address / line;
    if (!av_ints_contains(&m->numbers, number)) av_push(&m->numbers, number);
  }
  const char **spans = AV_NEW(const char *, m->numbers.len);
  for (int k = 0; k < m->numbers.len; k++) spans[k] = span(m, m->numbers.items[k]);
  const char **offsets = AV_NEW(const char *, line);
  for (int k = 0; k < line; k++) offsets[k] = av_format("+%d", k);
  m->grid = av_table(t, "memory", spans, m->numbers.len, offsets, line);
  for (int k = 0; k < count; k++) {
    const int address = contents[k].address;
    const int row = av_ints_index(&m->numbers, address / line);
    av_grid_set_text(m->grid, row, address % line, contents[k].text);
  }
  const char **slots = AV_NEW(const char *, capacity);
  for (int s = 0; s < capacity; s++) slots[s] = av_format("slot %d", s);
  const char *columns[] = {"words", "last use"};
  m->table = av_table(t, "cache", slots, capacity, columns, 2);
  m->held = AV_NEW(int, capacity);
  m->used = AV_NEW(int, capacity);
  for (int slot = 0; slot < capacity; slot++) {
    m->held[slot] = -1;
    m->used[slot] = -1;
  }
}

// Begin a walk with an empty cache and the counters at zero.
static void start(Memory *m) {
  for (int slot = 0; slot < m->capacity; slot++) {
    if (m->held[slot] != -1) {
      m->held[slot] = -1;
      m->used[slot] = -1;
      av_grid_clear(m->table, slot, WORDS);
      av_grid_clear(m->table, slot, USED);
      av_grid_mark(m->table, slot, WORDS, "idle");
    }
  }
  m->reads = m->hits = m->misses = 0;
  av_set(m->t, "reads", av_int(0));
  av_set(m->t, "hits", av_int(0));
  av_set(m->t, "misses", av_int(0));
}

// Say something the first time it happens.
static void explain(Memory *m, int topic, const char *text) {
  if (!m->explained[topic]) {
    m->explained[topic] = true;
    av_note(m->t, text);
  }
}

// Bring a line into the slot least recently used. Returns the slot.
static int fetch(Memory *m, int number, int row) {
  int slot = 0;
  for (int s = 1; s < m->capacity; s++) {
    if (m->used[s] < m->used[slot]) slot = s;  // an empty slot has never been used, so it goes first
  }
  if (m->held[slot] != -1) {
    explain(m, FULL, av_format("The cache is full: words %s, the least recently used, make room for %s",
                               span(m, m->held[slot]), span(m, number)));
  }
  m->held[slot] = number;
  av_grid_set_text(m->table, slot, WORDS, span(m, number));
  for (int k = 0; k < m->line; k++) {
    const int neighbour = number * m->line + k;
    if (!av_ints_contains(&m->touched, neighbour)) {
      av_push(&m->touched, neighbour);
      av_grid_mark(m->grid, row, k, "visited");
    }
  }
  return slot;
}

static int slot_of(const Memory *m, int number) {
  for (int slot = 0; slot < m->capacity; slot++) {
    if (m->held[slot] == number) return slot;
  }
  return -1;
}

static int value_at(const Memory *m, int address) {
  int k = 0;
  while (m->contents[k].address != address) k++;
  return m->contents[k].value;
}

// Read one word, through the cache.
static int read_word(Memory *m, int address) {
  const int number = address / m->line;
  const int row = av_ints_index(&m->numbers, number);
  av_grid_get(m->grid, row, address % m->line);
  m->reads++;
  av_set(m->t, "reads", av_int(m->reads));
  if (!av_ints_contains(&m->touched, address)) av_push(&m->touched, address);
  int slot = slot_of(m, number);
  const char *state;
  if (slot >= 0) {
    state = "done";
    m->hits++;
    av_set(m->t, "hits", av_int(m->hits));
    av_grid_mark(m->grid, row, address % m->line, state);
    explain(m, HIT, av_format("Word %d is already in the cache: a hit, with no trip to memory", address));
  } else {
    state = "frontier";
    m->misses++;
    av_set(m->t, "misses", av_int(m->misses));
    av_grid_mark(m->grid, row, address % m->line, state);
    explain(m, MISS, av_format("Word %d is not in the cache: a miss. Memory answers with the whole line, words %s",
                               address, span(m, number)));
    slot = fetch(m, number, row);
  }
  m->used[slot] = m->reads;
  av_grid_set(m->table, slot, USED, m->reads);
  av_grid_mark(m->table, slot, WORDS, state);
  return value_at(m, address);
}

// Element i is at first + i, so the address needs no reading.
static int sum_array(Memory *m, int first, int size, AvPlot *chart, AvTracer *t) {
  int total = 0;
  av_set(t, "sum", av_int(total));
  for (int i = 0; i < size; i++) {
    av_set(t, "address", av_int(first + i));
    total += read_word(m, first + i);
    av_set(t, "sum", av_int(total));
    av_plot_add(chart, "array", i + 1, m->misses);
  }
  return total;
}

// Each node must be read to learn where the next one is.
static int sum_list(Memory *m, int head, AvPlot *chart, AvTracer *t) {
  int total = 0;
  av_set(t, "sum", av_int(total));
  int visited = 0;
  int node = head;
  while (node != END) {
    av_set(t, "address", av_int(node));
    total += read_word(m, node + VALUE);
    av_set(t, "sum", av_int(total));
    node = read_word(m, node + NEXT);
    visited++;
    av_plot_add(chart, "linked list", visited, m->misses);
  }
  return total;
}

static int by_address(const void *a, const void *b) {
  const int x = ((const Word *)a)->address;
  const int y = ((const Word *)b)->address;
  return (x > y) - (x < y);
}

// The array from address 0, and node k of the list at address nodes[k]: size * (1 + node_words) words in all.
static Word *lay_out(const int *values, const int *nodes, int size, int node_words) {
  Word *contents = AV_NEW(Word, size * (1 + node_words));
  int n = 0;
  for (int k = 0; k < size; k++) {
    const char *text = av_format("%d", values[k]);
    const int after = k + 1 < size ? nodes[k + 1] : END;
    contents[n++] = (Word){k, values[k], text};
    contents[n++] = (Word){nodes[k] + VALUE, values[k], text};
    contents[n++] = (Word){nodes[k] + NEXT, after, after == END ? "end" : av_format("→%d", after)};
    for (int extra = 2; extra < node_words; extra++) contents[n++] = (Word){nodes[k] + extra, 0, "other"};
  }
  av_sort(contents, n, sizeof contents[0], by_address);
  return contents;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Hit");
  av_legend(t, "frontier", "Miss");
  av_legend(t, "visited", "Came with the line");
  const AvJson *value_list = av_get(input, "values");
  const int *values = av_as_ints(value_list);
  const int size = av_len(value_list);
  const int *nodes = av_as_ints(av_get(input, "nodes"));
  const int node_words = (int)av_get_int(input, "node_words");
  const int line = (int)av_get_int(input, "line");
  Memory memory;
  init_memory(&memory, lay_out(values, nodes, size, node_words), size * (1 + node_words), line,
              (int)av_get_int(input, "lines"), t);
  const char *series[] = {"array", "linked list"};
  AvPlot *chart = av_plot(t, "misses so far", series, 2, "elements visited", "misses");
  av_plot_add(chart, "array", 0, 0);
  av_plot_add(chart, "linked list", 0, 0);
  start(&memory);
  av_notef(t,
           "Each row of memory is one line: %d words that are fetched together, named by their addresses. "
           "First the array: %d values side by side from address 0",
           line, size);
  const int array_sum = sum_array(&memory, 0, size, chart, t);
  const int array_reads = memory.reads;
  const int array_misses = memory.misses;
  start(&memory);
  const char *unread = node_words > 2 ? ", and the walk does not need the rest" : "";
  av_notef(t,
           "Now the linked list, with the cache empty again: the same %d values in nodes of %d words. "
           "The first word is the value, the second is the address of the next node%s. The first node is at %d",
           size, node_words, unread, nodes[0]);
  const int list_sum = sum_list(&memory, nodes[0], chart, t);
  av_notef(t, "Array: sum %d, reads %d, misses %d. Linked list: sum %d, reads %d, misses %d", array_sum, array_reads,
           array_misses, list_sum, memory.reads, memory.misses);
}

ALGOVIZ_TOPIC("systems/memory-locality", run);
