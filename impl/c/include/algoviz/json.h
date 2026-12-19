// JSON values: the topic's input, read with av_get and av_at, and values built for events.
#ifndef ALGOVIZ_JSON_H
#define ALGOVIZ_JSON_H

#include <stdbool.h>
#include <stdio.h>

typedef enum { AV_JSON_NULL, AV_JSON_BOOL, AV_JSON_INT, AV_JSON_REAL, AV_JSON_STRING, AV_JSON_ARRAY, AV_JSON_OBJECT } AvJsonKind;

typedef struct AvJson AvJson;
struct AvJson {
  AvJsonKind kind;
  bool boolean;
  long long integer;  // AV_JSON_INT
  double real;        // AV_JSON_REAL
  const char *string; // AV_JSON_STRING
  int count;          // the number of items of an array or members of an object
  int capacity;
  AvJson **items;     // array items, or object values
  const char **keys;  // object keys, in order
};

// Parse JSON text. Stops the run (av_fail) if it is not valid JSON.
AvJson *av_json_parse(const char *text);

// -- reading ------------------------------------------------------------------------------
// Every reader stops the run with a clear message if the value has the wrong type or an index is
// out of range, so a malformed input fails loudly rather than reading garbage.

// The member of an object, or a null value if it is absent.
const AvJson *av_get(const AvJson *object, const char *key);
// Whether the object has the member and it is not null.
bool av_has(const AvJson *object, const char *key);
// Item i of an array.
const AvJson *av_at(const AvJson *array, int i);
// The number of items of an array or members of an object.
int av_len(const AvJson *value);
bool av_is_null(const AvJson *value);

long long av_as_int(const AvJson *value);  // a real number is truncated
double av_as_real(const AvJson *value);    // an integer is converted
const char *av_as_str(const AvJson *value);
bool av_as_bool(const AvJson *value);
// An array of numbers or strings as a C array; the count is av_len(value).
int *av_as_ints(const AvJson *value);
double *av_as_reals(const AvJson *value);
const char **av_as_strs(const AvJson *value);

// Shortcuts: av_get_int(input, "k") is av_as_int(av_get(input, "k")).
long long av_get_int(const AvJson *object, const char *key);
double av_get_real(const AvJson *object, const char *key);
const char *av_get_str(const AvJson *object, const char *key);
bool av_get_bool(const AvJson *object, const char *key);
long long av_at_int(const AvJson *array, int i);
double av_at_real(const AvJson *array, int i);
const char *av_at_str(const AvJson *array, int i);

// -- values for events --------------------------------------------------------------------
// A value written into an event: av_set(t, "round", av_int(round)). Lists are borrowed, not copied,
// and must stay valid until the call returns.

typedef enum {
  AV_VALUE_NULL,
  AV_VALUE_BOOL,
  AV_VALUE_INT,
  AV_VALUE_REAL,
  AV_VALUE_STR,
  AV_VALUE_INTS,
  AV_VALUE_REALS,
  AV_VALUE_STRS,
  AV_VALUE_JSON,
  AV_VALUE_RAW,
} AvValueKind;

typedef struct {
  AvValueKind kind;
  long long i;
  double r;
  const char *s;
  const void *items;
  int count;
} AvValue;

static inline AvValue av_null(void) { return (AvValue){.kind = AV_VALUE_NULL}; }
static inline AvValue av_bool(bool b) { return (AvValue){.kind = AV_VALUE_BOOL, .i = b}; }
static inline AvValue av_int(long long i) { return (AvValue){.kind = AV_VALUE_INT, .i = i}; }
static inline AvValue av_real(double r) { return (AvValue){.kind = AV_VALUE_REAL, .r = r}; }
// A string; NULL is written as null.
static inline AvValue av_str(const char *s) { return s ? (AvValue){.kind = AV_VALUE_STR, .s = s} : av_null(); }
// A list of numbers or strings. An empty list may be NULL (an empty AV_VEC is); it is still a list.
static inline AvValue av_int_list(const int *items, int count) {
  return (AvValue){.kind = AV_VALUE_INTS, .items = items, .count = count};
}
static inline AvValue av_real_list(const double *items, int count) {
  return (AvValue){.kind = AV_VALUE_REALS, .items = items, .count = count};
}
static inline AvValue av_str_list(const char *const *items, int count) {
  return (AvValue){.kind = AV_VALUE_STRS, .items = items, .count = count};
}
// Any JSON value, such as part of the input; NULL is written as null.
static inline AvValue av_json(const AvJson *json) { return json ? (AvValue){.kind = AV_VALUE_JSON, .items = json} : av_null(); }
// JSON text written as it is, for anything else: av_raw(av_format("[[%d,%d]]", a, b)).
static inline AvValue av_raw(const char *text) { return (AvValue){.kind = AV_VALUE_RAW, .s = text}; }

// -- building -----------------------------------------------------------------------------
// For a structure whose spec the Python version builds as a dict, such as a grid with computed
// values: AvJson *spec = av_json_object(); av_json_put(spec, "values", ...); t.grid("g", spec).

AvJson *av_json_object(void);
AvJson *av_json_array(void);
// Set an object's member (replacing one of the same name) or add an item to an array. Returns the
// value as stored, so nested arrays can be filled: AvJson *row = av_json_push(rows, av_json(av_json_array())).
AvJson *av_json_put(AvJson *object, const char *key, AvValue value);
AvJson *av_json_push(AvJson *array, AvValue value);
// A JSON value made from an event value (lists become arrays).
AvJson *av_json_from(AvValue value);

// -- writing ------------------------------------------------------------------------------

// Write a value as JSON. Numbers: integers in decimal; reals as the shortest text that reads back
// as the same double (1 for 1.0, 0.1, 1e-07, 2.5e+20); a real that is not finite stops the run.
void av_write_value(FILE *out, AvValue value);
void av_write_json(FILE *out, const AvJson *json);
void av_write_string(FILE *out, const char *text);
// The text av_write_value writes for a real, into buf (at least 32 bytes).
void av_real_text(char *buf, double x);

// Whether two JSON values are the same: numbers by value (1 equals 1.0), objects regardless of order.
bool av_json_equal(const AvJson *a, const AvJson *b);

#endif
