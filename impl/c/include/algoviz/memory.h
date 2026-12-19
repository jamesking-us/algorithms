// Memory for one run of a topic, growable arrays, formatted strings and errors.
//
// Everything a run allocates (traced structures, the parsed input, strings made with av_format,
// the storage of growable arrays and anything from av_alloc) comes from one arena that the runner
// releases after each run. A topic never frees memory: it allocates what it needs and returns.
#ifndef ALGOVIZ_MEMORY_H
#define ALGOVIZ_MEMORY_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

// Zeroed memory that lives until the end of the run.
void *av_alloc(size_t size);

// `count` zeroed elements of a type: int *seen = AV_NEW(int, n);
#define AV_NEW(type, count) ((type *)av_alloc(sizeof(type) * (size_t)(count)))

// A copy of a string, or NULL for NULL.
char *av_strdup(const char *text);

// A string made as printf makes it: av_format("rule %d", k).
char *av_format(const char *format, ...) __attribute__((format(printf, 1, 2)));

// Release everything allocated since the last release. The runner calls this after each run.
void av_release_all(void);

// Stop the run with an error message, as an exception would in the other languages.
_Noreturn void av_fail(const char *format, ...) __attribute__((format(printf, 1, 2)));

// The topic and input named in error messages; set by the runner.
void av_set_context(const char *context);

// A growable array of any type, declared as a type of its own:
//
//     typedef AV_VEC(int) IntVec;            // or use AvInts, AvReals, AvStrs below
//     IntVec seen = {0};                     // empty
//     av_push(&seen, 7);
//     for (int k = 0; k < seen.len; k++) use(seen.items[k]);
//
// Its storage comes from the run's arena, like everything else, so it is never freed. A loop that
// fills a temporary array thousands of times should reuse one (set len to 0) rather than make a new one.
#define AV_VEC(type) \
  struct {           \
    type *items;     \
    int len;         \
    int cap;         \
  }

typedef AV_VEC(int) AvInts;
typedef AV_VEC(double) AvReals;
typedef AV_VEC(const char *) AvStrs;

// Grow a vector's storage to hold at least `need` items; returns the (possibly moved) storage.
void *av_grow_(void *items, int *cap, int need, size_t size);

// Add an item at the end. The item is the last argument, so it may be a compound literal: av_push(&v, (Edge){1, 2}).
#define av_push(v, ...) \
  ((v)->items = av_grow_((v)->items, &(v)->cap, (v)->len + 1, sizeof *(v)->items), (v)->items[(v)->len++] = (__VA_ARGS__))

// Remove and return the last item. To drop it without using it, write v.len-- (a bare av_pop(&v);
// is an unused value, which the build treats as an error).
#define av_pop(v) ((v)->items[--(v)->len])

// The last item.
#define av_last(v) ((v)->items[(v)->len - 1])

// Insert an item before position i (0 <= i <= len).
#define av_insert(v, i, ...)                                                                              \
  ((v)->items = av_grow_((v)->items, &(v)->cap, (v)->len + 1, sizeof *(v)->items),                         \
   memmove(&(v)->items[(i) + 1], &(v)->items[(i)], (size_t)((v)->len - (i)) * sizeof *(v)->items), (v)->len++, \
   (v)->items[(i)] = (__VA_ARGS__))

// Remove the item at position i; later items move up.
#define av_remove(v, i) \
  (memmove(&(v)->items[(i)], &(v)->items[(i) + 1], (size_t)((v)->len - (i) - 1) * sizeof *(v)->items), (v)->len--)

// The position of the first item equal to x, or -1. For AvInts and AvReals.
int av_ints_index(const AvInts *v, int x);
bool av_ints_contains(const AvInts *v, int x);
// The position of the first string equal to s (by strcmp), or -1.
int av_strs_index(const AvStrs *v, const char *s);
bool av_strs_contains(const AvStrs *v, const char *s);

// A copy of a vector's items, so that later pushes to the vector do not change it.
AvInts av_ints_copy(const AvInts *v);

// Sort n items with a qsort-style comparison, keeping items that compare equal in their original
// order, as Python's sorted and list.sort, Java's and C#'s stable sorts do. Never use qsort for a
// sort whose ties are visible: it may put equal items in any order.
void av_sort(void *items, int n, size_t size, int (*compare)(const void *a, const void *b));

// Integer division and remainder as Python's // and % do them: the quotient rounds down and the
// remainder takes the sign of the divisor (-7 // 2 == -4, -7 % 3 == 2). C's / and % round toward zero.
static inline long long av_floordiv(long long a, long long b) {
  long long q = a / b;
  return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}
static inline long long av_mod(long long a, long long b) {
  long long r = a % b;
  return (r != 0 && ((r < 0) != (b < 0))) ? r + b : r;
}

#endif
