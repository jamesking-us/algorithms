// A JSON reader and writer, enough for topic inputs and trace events.
#include "algoviz/json.h"

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "algoviz/memory.h"

static const AvJson null_value = {.kind = AV_JSON_NULL};

static const char *kind_name(AvJsonKind kind) {
  switch (kind) {
    case AV_JSON_NULL: return "null";
    case AV_JSON_BOOL: return "a boolean";
    case AV_JSON_INT: return "an integer";
    case AV_JSON_REAL: return "a real number";
    case AV_JSON_STRING: return "a string";
    case AV_JSON_ARRAY: return "an array";
    default: return "an object";
  }
}

static AvJson *make(AvJsonKind kind) {
  AvJson *value = av_alloc(sizeof(AvJson));
  value->kind = kind;
  return value;
}

static void append(AvJson *container, const char *key, AvJson *value) {
  if (container->count == container->capacity) {
    int capacity = container->capacity < 4 ? 4 : container->capacity * 2;
    AvJson **items = AV_NEW(AvJson *, capacity);
    const char **keys = AV_NEW(const char *, capacity);
    for (int k = 0; k < container->count; k++) {
      items[k] = container->items[k];
      keys[k] = container->keys[k];
    }
    container->items = items;
    container->keys = keys;
    container->capacity = capacity;
  }
  container->keys[container->count] = key;
  container->items[container->count] = value;
  container->count++;
}

// -- parsing ------------------------------------------------------------------------------

typedef struct {
  const char *text;
  size_t pos;
} Parser;

static _Noreturn void parse_error(const Parser *p, const char *why) {
  av_fail("JSON parse error at offset %zu: %s", p->pos, why);
}

static void skip_space(Parser *p) {
  while (p->text[p->pos] == ' ' || p->text[p->pos] == '\n' || p->text[p->pos] == '\t' || p->text[p->pos] == '\r') {
    p->pos++;
  }
}

static char peek(Parser *p) {
  skip_space(p);
  if (p->text[p->pos] == '\0') parse_error(p, "unexpected end");
  return p->text[p->pos];
}

static bool take(Parser *p, char c) {
  if (peek(p) != c) return false;
  p->pos++;
  return true;
}

static void expect_word(Parser *p, const char *word) {
  size_t n = strlen(word);
  if (strncmp(p->text + p->pos, word, n) != 0) parse_error(p, "unexpected token");
  p->pos += n;
}

static unsigned hex4(Parser *p) {
  unsigned code = 0;
  for (int k = 0; k < 4; k++) {
    char c = p->text[p->pos++];
    code <<= 4;
    if (c >= '0' && c <= '9') code |= (unsigned)(c - '0');
    else if (c >= 'a' && c <= 'f') code |= (unsigned)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') code |= (unsigned)(c - 'A' + 10);
    else parse_error(p, "bad \\u escape");
  }
  return code;
}

static size_t put_utf8(char *out, unsigned code) {
  if (code < 0x80) {
    out[0] = (char)code;
    return 1;
  }
  if (code < 0x800) {
    out[0] = (char)(0xC0 | (code >> 6));
    out[1] = (char)(0x80 | (code & 0x3F));
    return 2;
  }
  if (code < 0x10000) {
    out[0] = (char)(0xE0 | (code >> 12));
    out[1] = (char)(0x80 | ((code >> 6) & 0x3F));
    out[2] = (char)(0x80 | (code & 0x3F));
    return 3;
  }
  out[0] = (char)(0xF0 | (code >> 18));
  out[1] = (char)(0x80 | ((code >> 12) & 0x3F));
  out[2] = (char)(0x80 | ((code >> 6) & 0x3F));
  out[3] = (char)(0x80 | (code & 0x3F));
  return 4;
}

static const char *parse_string(Parser *p) {
  p->pos++;  // the opening quote
  size_t start = p->pos;
  size_t end = start;
  while (p->text[end] != '"') {  // the decoded string is never longer than its source
    if (p->text[end] == '\0') parse_error(p, "unterminated string");
    if (p->text[end] == '\\' && p->text[end + 1] != '\0') end++;
    end++;
  }
  char *out = av_alloc(end - start + 1);
  size_t n = 0;
  while (true) {
    char c = p->text[p->pos++];
    if (c == '\0') parse_error(p, "unterminated string");
    if (c == '"') break;
    if (c != '\\') {
      out[n++] = c;
      continue;
    }
    char e = p->text[p->pos++];
    switch (e) {
      case 'n': out[n++] = '\n'; break;
      case 't': out[n++] = '\t'; break;
      case 'r': out[n++] = '\r'; break;
      case 'b': out[n++] = '\b'; break;
      case 'f': out[n++] = '\f'; break;
      case 'u': {
        unsigned code = hex4(p);
        if (code >= 0xD800 && code < 0xDC00 && p->text[p->pos] == '\\' && p->text[p->pos + 1] == 'u') {
          p->pos += 2;
          unsigned low = hex4(p);
          code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        n += put_utf8(out + n, code);
        break;
      }
      case '\0': parse_error(p, "unterminated escape");
      default: out[n++] = e;  // \" \\ \/
    }
  }
  out[n] = '\0';
  return out;
}

static AvJson *parse_value(Parser *p);

static AvJson *parse_number(Parser *p) {
  size_t start = p->pos;
  bool integral = true;
  while (true) {
    char c = p->text[p->pos];
    if (c == '.' || c == 'e' || c == 'E') integral = false;
    else if (!(c == '-' || c == '+' || (c >= '0' && c <= '9'))) break;
    p->pos++;
  }
  if (p->pos == start) parse_error(p, "unexpected character");
  size_t n = p->pos - start;
  char buf[64];
  if (n >= sizeof buf) parse_error(p, "number too long");
  memcpy(buf, p->text + start, n);
  buf[n] = '\0';
  char *end = NULL;
  if (integral) {
    errno = 0;
    long long i = strtoll(buf, &end, 10);
    if (errno == 0 && *end == '\0') {
      AvJson *value = make(AV_JSON_INT);
      value->integer = i;
      return value;
    }
  }
  double d = strtod(buf, &end);
  if (*end != '\0') parse_error(p, "bad number");
  AvJson *value = make(AV_JSON_REAL);
  value->real = d;
  return value;
}

static AvJson *parse_value(Parser *p) {
  char c = peek(p);
  if (c == '{') {
    AvJson *object = make(AV_JSON_OBJECT);
    p->pos++;
    if (take(p, '}')) return object;
    do {
      if (peek(p) != '"') parse_error(p, "expected a key");
      const char *key = parse_string(p);
      if (!take(p, ':')) parse_error(p, "expected ':'");
      append(object, key, parse_value(p));
    } while (take(p, ','));
    if (!take(p, '}')) parse_error(p, "expected '}'");
    return object;
  }
  if (c == '[') {
    AvJson *array = make(AV_JSON_ARRAY);
    p->pos++;
    if (take(p, ']')) return array;
    do {
      append(array, NULL, parse_value(p));
    } while (take(p, ','));
    if (!take(p, ']')) parse_error(p, "expected ']'");
    return array;
  }
  if (c == '"') {
    AvJson *value = make(AV_JSON_STRING);
    value->string = parse_string(p);
    return value;
  }
  if (c == 't') {
    expect_word(p, "true");
    AvJson *value = make(AV_JSON_BOOL);
    value->boolean = true;
    return value;
  }
  if (c == 'f') {
    expect_word(p, "false");
    return make(AV_JSON_BOOL);
  }
  if (c == 'n') {
    expect_word(p, "null");
    return make(AV_JSON_NULL);
  }
  return parse_number(p);
}

AvJson *av_json_parse(const char *text) {
  Parser p = {text, 0};
  AvJson *value = parse_value(&p);
  skip_space(&p);
  if (text[p.pos] != '\0') parse_error(&p, "unexpected trailing text");
  return value;
}

// -- reading ------------------------------------------------------------------------------

static void require(const AvJson *value, AvJsonKind kind) {
  if (value->kind != kind) av_fail("JSON value is %s, not %s", kind_name(value->kind), kind_name(kind));
}

const AvJson *av_get(const AvJson *object, const char *key) {
  require(object, AV_JSON_OBJECT);
  for (int k = 0; k < object->count; k++) {
    if (strcmp(object->keys[k], key) == 0) return object->items[k];
  }
  return &null_value;
}

bool av_has(const AvJson *object, const char *key) { return av_get(object, key)->kind != AV_JSON_NULL; }

const AvJson *av_at(const AvJson *array, int i) {
  require(array, AV_JSON_ARRAY);
  if (i < 0 || i >= array->count) av_fail("index %d is outside a JSON array of %d items", i, array->count);
  return array->items[i];
}

int av_len(const AvJson *value) {
  if (value->kind != AV_JSON_ARRAY && value->kind != AV_JSON_OBJECT) {
    av_fail("JSON value is %s, not an array or object", kind_name(value->kind));
  }
  return value->count;
}

bool av_is_null(const AvJson *value) { return value->kind == AV_JSON_NULL; }

long long av_as_int(const AvJson *value) {
  if (value->kind == AV_JSON_REAL) return (long long)value->real;
  require(value, AV_JSON_INT);
  return value->integer;
}

double av_as_real(const AvJson *value) {
  if (value->kind == AV_JSON_INT) return (double)value->integer;
  require(value, AV_JSON_REAL);
  return value->real;
}

const char *av_as_str(const AvJson *value) {
  require(value, AV_JSON_STRING);
  return value->string;
}

bool av_as_bool(const AvJson *value) {
  require(value, AV_JSON_BOOL);
  return value->boolean;
}

int *av_as_ints(const AvJson *value) {
  int n = av_len(value);
  int *out = AV_NEW(int, n + 1);
  for (int k = 0; k < n; k++) out[k] = (int)av_as_int(av_at(value, k));
  return out;
}

double *av_as_reals(const AvJson *value) {
  int n = av_len(value);
  double *out = AV_NEW(double, n + 1);
  for (int k = 0; k < n; k++) out[k] = av_as_real(av_at(value, k));
  return out;
}

const char **av_as_strs(const AvJson *value) {
  int n = av_len(value);
  const char **out = AV_NEW(const char *, n + 1);
  for (int k = 0; k < n; k++) out[k] = av_as_str(av_at(value, k));
  return out;
}

long long av_get_int(const AvJson *object, const char *key) { return av_as_int(av_get(object, key)); }
double av_get_real(const AvJson *object, const char *key) { return av_as_real(av_get(object, key)); }
const char *av_get_str(const AvJson *object, const char *key) { return av_as_str(av_get(object, key)); }
bool av_get_bool(const AvJson *object, const char *key) { return av_as_bool(av_get(object, key)); }
long long av_at_int(const AvJson *array, int i) { return av_as_int(av_at(array, i)); }
double av_at_real(const AvJson *array, int i) { return av_as_real(av_at(array, i)); }
const char *av_at_str(const AvJson *array, int i) { return av_as_str(av_at(array, i)); }

// -- building -----------------------------------------------------------------------------

AvJson *av_json_object(void) { return make(AV_JSON_OBJECT); }
AvJson *av_json_array(void) { return make(AV_JSON_ARRAY); }

AvJson *av_json_from(AvValue value) {
  AvJson *json;
  switch (value.kind) {
    case AV_VALUE_NULL: return make(AV_JSON_NULL);
    case AV_VALUE_BOOL:
      json = make(AV_JSON_BOOL);
      json->boolean = value.i != 0;
      return json;
    case AV_VALUE_INT:
      json = make(AV_JSON_INT);
      json->integer = value.i;
      return json;
    case AV_VALUE_REAL:
      json = make(AV_JSON_REAL);
      json->real = value.r;
      return json;
    case AV_VALUE_STR:
      json = make(AV_JSON_STRING);
      json->string = av_strdup(value.s);
      return json;
    case AV_VALUE_INTS:
      json = make(AV_JSON_ARRAY);
      for (int k = 0; k < value.count; k++) append(json, NULL, av_json_from(av_int(((const int *)value.items)[k])));
      return json;
    case AV_VALUE_REALS:
      json = make(AV_JSON_ARRAY);
      for (int k = 0; k < value.count; k++) append(json, NULL, av_json_from(av_real(((const double *)value.items)[k])));
      return json;
    case AV_VALUE_STRS:
      json = make(AV_JSON_ARRAY);
      for (int k = 0; k < value.count; k++) {
        append(json, NULL, av_json_from(av_str(((const char *const *)value.items)[k])));
      }
      return json;
    case AV_VALUE_JSON: return (AvJson *)value.items;
    default: return av_json_parse(value.s);
  }
}

AvJson *av_json_put(AvJson *object, const char *key, AvValue value) {
  require(object, AV_JSON_OBJECT);
  AvJson *json = av_json_from(value);
  for (int k = 0; k < object->count; k++) {
    if (strcmp(object->keys[k], key) == 0) {
      object->items[k] = json;
      return json;
    }
  }
  append(object, av_strdup(key), json);
  return json;
}

AvJson *av_json_push(AvJson *array, AvValue value) {
  require(array, AV_JSON_ARRAY);
  AvJson *json = av_json_from(value);
  append(array, NULL, json);
  return json;
}

// -- writing ------------------------------------------------------------------------------

void av_write_string(FILE *out, const char *text) {
  static const char hex[] = "0123456789abcdef";
  putc('"', out);
  for (const unsigned char *c = (const unsigned char *)text; *c != '\0'; c++) {
    switch (*c) {
      case '"': fputs("\\\"", out); break;
      case '\\': fputs("\\\\", out); break;
      case '\n': fputs("\\n", out); break;
      case '\r': fputs("\\r", out); break;
      case '\t': fputs("\\t", out); break;
      default:
        if (*c < 0x20) {
          fputs("\\u00", out);
          putc(hex[*c >> 4], out);
          putc(hex[*c & 15], out);
        } else {
          putc(*c, out);
        }
    }
  }
  putc('"', out);
}

void av_real_text(char *buf, double x) {
  if (!isfinite(x)) av_fail("a number in a trace must be finite, not %g", x);
  // The shortest of 15, 16 and 17 significant digits that reads back as the same double. Any
  // representation with fewer digits is found by %.15g, which drops trailing zeros.
  for (int digits = 15; digits <= 17; digits++) {
    snprintf(buf, 32, "%.*g", digits, x);
    if (strtod(buf, NULL) == x) return;
  }
}

void av_write_json(FILE *out, const AvJson *json) {
  char buf[32];
  switch (json->kind) {
    case AV_JSON_NULL: fputs("null", out); break;
    case AV_JSON_BOOL: fputs(json->boolean ? "true" : "false", out); break;
    case AV_JSON_INT: fprintf(out, "%lld", json->integer); break;
    case AV_JSON_REAL:
      av_real_text(buf, json->real);
      fputs(buf, out);
      break;
    case AV_JSON_STRING: av_write_string(out, json->string); break;
    case AV_JSON_ARRAY:
      putc('[', out);
      for (int k = 0; k < json->count; k++) {
        if (k > 0) putc(',', out);
        av_write_json(out, json->items[k]);
      }
      putc(']', out);
      break;
    case AV_JSON_OBJECT:
      putc('{', out);
      for (int k = 0; k < json->count; k++) {
        if (k > 0) putc(',', out);
        av_write_string(out, json->keys[k]);
        putc(':', out);
        av_write_json(out, json->items[k]);
      }
      putc('}', out);
      break;
  }
}

void av_write_value(FILE *out, AvValue value) {
  char buf[32];
  switch (value.kind) {
    case AV_VALUE_NULL: fputs("null", out); break;
    case AV_VALUE_BOOL: fputs(value.i ? "true" : "false", out); break;
    case AV_VALUE_INT: fprintf(out, "%lld", value.i); break;
    case AV_VALUE_REAL:
      av_real_text(buf, value.r);
      fputs(buf, out);
      break;
    case AV_VALUE_STR: av_write_string(out, value.s); break;
    case AV_VALUE_INTS:
      putc('[', out);
      for (int k = 0; k < value.count; k++) {
        if (k > 0) putc(',', out);
        fprintf(out, "%d", ((const int *)value.items)[k]);
      }
      putc(']', out);
      break;
    case AV_VALUE_REALS:
      putc('[', out);
      for (int k = 0; k < value.count; k++) {
        if (k > 0) putc(',', out);
        av_real_text(buf, ((const double *)value.items)[k]);
        fputs(buf, out);
      }
      putc(']', out);
      break;
    case AV_VALUE_STRS:
      putc('[', out);
      for (int k = 0; k < value.count; k++) {
        if (k > 0) putc(',', out);
        const char *s = ((const char *const *)value.items)[k];
        if (s == NULL) fputs("null", out);
        else av_write_string(out, s);
      }
      putc(']', out);
      break;
    case AV_VALUE_JSON: av_write_json(out, value.items); break;
    case AV_VALUE_RAW: fputs(value.s, out); break;
  }
}

// -- comparing ----------------------------------------------------------------------------

static bool is_number(const AvJson *value) { return value->kind == AV_JSON_INT || value->kind == AV_JSON_REAL; }

bool av_json_equal(const AvJson *a, const AvJson *b) {
  if (is_number(a) && is_number(b)) {
    if (a->kind == AV_JSON_INT && b->kind == AV_JSON_INT) return a->integer == b->integer;
    return av_as_real(a) == av_as_real(b);
  }
  if (a->kind != b->kind) return false;
  switch (a->kind) {
    case AV_JSON_NULL: return true;
    case AV_JSON_BOOL: return a->boolean == b->boolean;
    case AV_JSON_STRING: return strcmp(a->string, b->string) == 0;
    case AV_JSON_ARRAY:
      if (a->count != b->count) return false;
      for (int k = 0; k < a->count; k++) {
        if (!av_json_equal(a->items[k], b->items[k])) return false;
      }
      return true;
    case AV_JSON_OBJECT:
      if (a->count != b->count) return false;
      for (int k = 0; k < a->count; k++) {
        bool found = false;
        for (int j = 0; j < b->count && !found; j++) {
          if (strcmp(a->keys[k], b->keys[j]) == 0) {
            if (!av_json_equal(a->items[k], b->items[j])) return false;
            found = true;
          }
        }
        if (!found) return false;
      }
      return true;
    default: return false;
  }
}
