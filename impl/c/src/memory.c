// The run's arena, growable arrays, formatted strings and errors.
#include "algoviz/memory.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct Block Block;
struct Block {
  Block *next;
  size_t size;
  size_t used;
  max_align_t data[];
};

static Block *blocks = NULL;
static const char *context = NULL;

enum { BLOCK_SIZE = 1 << 16 };

void *av_alloc(size_t size) {
  size = (size + sizeof(max_align_t) - 1) / sizeof(max_align_t) * sizeof(max_align_t);
  if (size == 0) size = sizeof(max_align_t);
  if (blocks == NULL || blocks->size - blocks->used < size) {
    size_t capacity = size > BLOCK_SIZE ? size : BLOCK_SIZE;
    Block *block = malloc(sizeof(Block) + capacity);
    if (block == NULL) av_fail("out of memory");
    block->next = blocks;
    block->size = capacity;
    block->used = 0;
    blocks = block;
  }
  void *memory = (char *)blocks->data + blocks->used;
  blocks->used += size;
  memset(memory, 0, size);
  return memory;
}

void av_release_all(void) {
  while (blocks != NULL) {
    Block *next = blocks->next;
    free(blocks);
    blocks = next;
  }
}

char *av_strdup(const char *text) {
  if (text == NULL) return NULL;
  size_t n = strlen(text);
  char *copy = av_alloc(n + 1);
  memcpy(copy, text, n + 1);
  return copy;
}

char *av_format(const char *format, ...) {
  va_list args;
  va_start(args, format);
  va_list again;
  va_copy(again, args);
  int n = vsnprintf(NULL, 0, format, args);
  va_end(args);
  if (n < 0) av_fail("bad format string: %s", format);
  char *text = av_alloc((size_t)n + 1);
  vsnprintf(text, (size_t)n + 1, format, again);
  va_end(again);
  return text;
}

void av_set_context(const char *text) { context = text; }

void av_fail(const char *format, ...) {
  fflush(stdout);
  if (context != NULL) fprintf(stderr, "%s: ", context);
  va_list args;
  va_start(args, format);
  vfprintf(stderr, format, args);
  va_end(args);
  fputc('\n', stderr);
  exit(1);
}

void *av_grow_(void *items, int *cap, int need, size_t size) {
  if (need <= *cap) return items;
  int capacity = *cap < 4 ? 4 : *cap;
  while (capacity < need) capacity *= 2;
  void *grown = av_alloc(size * (size_t)capacity);
  if (items != NULL && *cap > 0) memcpy(grown, items, size * (size_t)*cap);
  *cap = capacity;
  return grown;
}

int av_ints_index(const AvInts *v, int x) {
  for (int k = 0; k < v->len; k++) {
    if (v->items[k] == x) return k;
  }
  return -1;
}

bool av_ints_contains(const AvInts *v, int x) { return av_ints_index(v, x) >= 0; }

int av_strs_index(const AvStrs *v, const char *s) {
  for (int k = 0; k < v->len; k++) {
    if (strcmp(v->items[k], s) == 0) return k;
  }
  return -1;
}

bool av_strs_contains(const AvStrs *v, const char *s) { return av_strs_index(v, s) >= 0; }

AvInts av_ints_copy(const AvInts *v) {
  AvInts copy = {0};
  for (int k = 0; k < v->len; k++) av_push(&copy, v->items[k]);
  return copy;
}

// A merge sort: stable, and O(n log n) in every case.
static void merge_sort(unsigned char *items, unsigned char *scratch, int n, size_t size,
                       int (*compare)(const void *, const void *)) {
  if (n < 2) return;
  int half = n / 2;
  merge_sort(items, scratch, half, size, compare);
  merge_sort(items + (size_t)half * size, scratch, n - half, size, compare);
  memcpy(scratch, items, (size_t)n * size);
  int i = 0;
  int j = half;
  for (int k = 0; k < n; k++) {
    // Take from the right half only when it is strictly smaller: ties keep their order.
    bool right = i == half || (j < n && compare(scratch + (size_t)j * size, scratch + (size_t)i * size) < 0);
    memcpy(items + (size_t)k * size, scratch + (size_t)(right ? j++ : i++) * size, size);
  }
}

void av_sort(void *items, int n, size_t size, int (*compare)(const void *a, const void *b)) {
  if (n < 2) return;
  merge_sort(items, av_alloc((size_t)n * size), n, size, compare);
}
