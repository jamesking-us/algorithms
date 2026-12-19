// Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
// anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
// keeping a state and a stack of the containers still open, so that after every fragment it can say which
// top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
// exactly where.
#include "algoviz/topic.h"

enum { STATUS = 0, CHARS = 1 };  // the columns of the fields table

typedef enum {
  START,
  FIRST_KEY,
  KEY,
  COLON,
  VALUE,
  FIRST_ITEM,
  AFTER_VALUE,
  STRING,
  ESCAPE,
  UNICODE,
  LITERAL,
  MINUS,
  ZERO,
  INTEGER,
  POINT,
  FRACTION,
  EXPONENT,
  EXPONENT_SIGN,
  EXPONENT_DIGITS,
  END,
} State;

static bool one_of(char ch, const char *set) { return memchr(set, ch, strlen(set)) != NULL; }
static bool is_digit(char ch) { return ch >= '0' && ch <= '9'; }
static bool in_number(State state) { return state >= MINUS && state <= EXPONENT_DIGITS; }

// The states in which a number may stop.
static bool ended_number(State state) {
  return state == ZERO || state == INTEGER || state == FRACTION || state == EXPONENT_DIGITS;
}

typedef AV_VEC(char) Chars;

// A JSON parser that can be fed one character at a time. Its whole memory is the state, the stack of
// open containers and a few counters, so it can stop after any character and go on with the next.
typedef struct {
  AvSymbolStack *stack;  // "{" or "[" for every container still open, innermost on top
  AvGrid *fields;
  AvStrs names;          // the top-level fields: the rows of the table
  AvStrs values;         // each complete value's text, "" until then
  State state;
  Chars text;            // everything received so far
  const char *error;     // what was expected where the input went wrong
  bool is_key;           // the string being read is a key, not a value
  int key_start;
  const char *literal;   // the rest of true, false or null still to come
  int hex_left;          // hexadecimal digits of a unicode escape still to come
  int key_row;           // the row of the top-level key read last
  int field;             // the row of the field whose value is arriving, -1 between values
  int value_start;
  int number_start;
} StreamParser;

// The characters received from `start` to `end` (exclusive), as a string.
static const char *slice(const StreamParser *parser, int start, int end) {
  return av_format("%.*s", end - start, parser->text.items + start);
}

static bool fail(StreamParser *parser, const char *expected) {
  parser->error = expected;
  return false;
}

// A value is complete; `end` is the position just after its last character.
static void end_value(StreamParser *parser, int end) {
  parser->state = AFTER_VALUE;
  if (av_symbol_stack_size(parser->stack) == 1) {
    parser->values.items[parser->field] = slice(parser, parser->value_start, end);
    av_grid_set_text(parser->fields, parser->field, STATUS, "done");
    av_grid_mark(parser->fields, parser->field, STATUS, "done");
    av_grid_set(parser->fields, parser->field, CHARS, end - parser->value_start);
    parser->field = -1;
  }
}

static void end_key(StreamParser *parser, int pos) {
  parser->state = COLON;
  if (av_symbol_stack_size(parser->stack) != 1) return;
  const char *name = slice(parser, parser->key_start, pos);
  parser->key_row = -1;
  for (int row = 0; row < parser->names.len; row++) {
    if (strcmp(parser->names.items[row], name) == 0) parser->key_row = row;
  }
  if (parser->key_row < 0) {  // a field nobody announced
    parser->key_row = av_grid_add_row(parser->fields, name);
    av_push(&parser->names, name);
    av_push(&parser->values, "");
  }
}

static void close_container(StreamParser *parser, int pos) {
  av_symbol_stack_pop(parser->stack);
  if (av_symbol_stack_empty(parser->stack)) {
    parser->state = END;
  } else {
    end_value(parser, pos + 1);
  }
}

static bool begin_value(StreamParser *parser, char ch, int pos) {
  if (av_symbol_stack_size(parser->stack) == 1) {  // directly inside the arguments object: a field's value starts here
    parser->field = parser->key_row;
    parser->value_start = pos;
    parser->values.items[parser->field] = "";
    av_grid_set_text(parser->fields, parser->field, STATUS, "part");
    av_grid_mark(parser->fields, parser->field, STATUS, "active");
  }
  if (ch == '"') {
    parser->is_key = false;
    parser->state = STRING;
  } else if (ch == '{') {
    av_symbol_stack_push(parser->stack, "{");
    parser->state = FIRST_KEY;
  } else if (ch == '[') {
    av_symbol_stack_push(parser->stack, "[");
    parser->state = FIRST_ITEM;
  } else if (ch == '-' || is_digit(ch)) {
    parser->number_start = pos;
    parser->state = ch == '-' ? MINUS : ch == '0' ? ZERO : INTEGER;
  } else if (ch == 't') {
    parser->state = LITERAL;
    parser->literal = "rue";
  } else if (ch == 'f') {
    parser->state = LITERAL;
    parser->literal = "alse";
  } else if (ch == 'n') {
    parser->state = LITERAL;
    parser->literal = "ull";
  } else {
    return fail(parser, "a value");
  }
  return true;
}

// Take the next character of a number if it can be one. A number is an optional minus, then 0 or
// digits that do not start with 0, then optionally a point and digits, then optionally an exponent.
static bool number(StreamParser *parser, char ch) {
  const State state = parser->state;
  const bool digit = is_digit(ch);
  if (state == MINUS) {
    if (!digit) return false;
    parser->state = ch == '0' ? ZERO : INTEGER;
  } else if (state == ZERO || state == INTEGER || state == FRACTION) {
    if (digit && state != ZERO) return true;
    if (ch == '.' && state != FRACTION) {
      parser->state = POINT;
    } else if (ch == 'e' || ch == 'E') {
      parser->state = EXPONENT;
    } else {
      return false;
    }
  } else if (state == POINT) {
    if (!digit) return false;
    parser->state = FRACTION;
  } else if (state == EXPONENT && (ch == '+' || ch == '-')) {
    parser->state = EXPONENT_SIGN;
  } else {  // after the e, after its sign, or among the exponent's digits
    if (!digit) return false;
    parser->state = EXPONENT_DIGITS;
  }
  return true;
}

// Consume one character. False if no JSON object can continue this way.
static bool feed(StreamParser *parser, char ch) {
  const int pos = parser->text.len;
  av_push(&parser->text, ch);
  if (in_number(parser->state)) {
    if (number(parser, ch)) return true;
    if (!ended_number(parser->state)) return fail(parser, "a digit");
    end_value(parser, pos);  // the number ended before this character, which is still to be dealt with
  }
  const State state = parser->state;
  if (state == STRING) {
    if (ch == '"') {
      if (parser->is_key) {
        end_key(parser, pos);
      } else {
        end_value(parser, pos + 1);
      }
    } else if (ch == '\\') {
      parser->state = ESCAPE;
    } else if ((unsigned char)ch < ' ') {
      return fail(parser, "no control character inside a string");
    }
    return true;
  }
  if (state == ESCAPE) {
    if (ch == 'u') {
      parser->state = UNICODE;
      parser->hex_left = 4;
    } else if (one_of(ch, "\"\\/bfnrt")) {
      parser->state = STRING;
    } else {
      return fail(parser, "one of \" \\ / b f n r t u after a backslash");
    }
    return true;
  }
  if (state == UNICODE) {
    if (!one_of(ch, "0123456789abcdefABCDEF")) return fail(parser, "a hexadecimal digit");
    parser->hex_left--;
    if (parser->hex_left == 0) parser->state = STRING;
    return true;
  }
  if (state == LITERAL) {
    if (ch != parser->literal[0]) return fail(parser, av_format("\"%c\"", parser->literal[0]));
    parser->literal++;
    if (parser->literal[0] == '\0') end_value(parser, pos + 1);
    return true;
  }
  if (one_of(ch, " \t\n\r")) return true;  // between tokens, white space means nothing
  if (state == START) {
    if (ch != '{') return fail(parser, "{ to open the arguments");
    av_symbol_stack_push(parser->stack, "{");
    parser->state = FIRST_KEY;
  } else if (state == FIRST_KEY || state == KEY) {
    if (ch == '"') {
      parser->is_key = true;
      parser->key_start = pos + 1;
      parser->state = STRING;
    } else if (ch == '}' && state == FIRST_KEY) {
      close_container(parser, pos);
    } else {
      return fail(parser, state == FIRST_KEY ? "a key in double quotes or }" : "a key in double quotes");
    }
  } else if (state == COLON) {
    if (ch != ':') return fail(parser, ":");
    parser->state = VALUE;
  } else if (state == VALUE || state == FIRST_ITEM) {
    if (ch == ']' && state == FIRST_ITEM) {
      close_container(parser, pos);
    } else {
      return begin_value(parser, ch, pos);
    }
  } else if (state == AFTER_VALUE) {
    const bool in_object = strcmp(av_symbol_stack_top(parser->stack), "{") == 0;
    if (ch == ',') {
      parser->state = in_object ? KEY : VALUE;
    } else if ((ch == '}' && in_object) || (ch == ']' && !in_object)) {
      close_container(parser, pos);
    } else {
      return fail(parser, in_object ? ", or }" : ", or ]");
    }
  } else {  // END
    return fail(parser, "nothing after the closing }");
  }
  return true;
}

typedef struct {
  const char *outcome;  // "complete", "cut off" or "malformed"
  AvStrs names;
  AvStrs values;        // "" for a field that is not complete
  int bad;              // the position of the character that was rejected, -1 if none was
} Parsed;

// Feed the fragments to a parser and report how it ended.
static Parsed parse_stream(const AvStrs *fragments, const AvStrs *names, AvTracer *t) {
  int width = 1;
  for (int k = 0; k < fragments->len; k++) {
    const int size = (int)strlen(fragments->items[k]);
    if (width < size) width = size;
  }
  const char **columns = AV_NEW(const char *, width);
  for (int c = 0; c < width; c++) columns[c] = av_format("%d", c + 1);
  static const char *const no_rows[1] = {NULL};
  AvGrid *stream = av_table(t, "stream", no_rows, 0, columns, width);
  AvSymbolStack *stack = av_symbol_stack(t, "open containers");
  static const char *const field_columns[] = {"status", "chars"};
  AvGrid *fields = av_table(t, "fields", names->len > 0 ? names->items : no_rows, names->len, field_columns, 2);
  for (int row = 0; row < names->len; row++) av_grid_set_text(fields, row, STATUS, "-");
  StreamParser parser = {.stack = stack, .fields = fields, .state = START, .key_row = -1, .field = -1, .error = ""};
  for (int row = 0; row < names->len; row++) {
    av_push(&parser.names, names->items[row]);
    av_push(&parser.values, "");
  }
  bool warned = false;
  for (int k = 0; k < fragments->len; k++) {
    const char *fragment = fragments->items[k];
    const int size = (int)strlen(fragment);
    const int row = av_grid_add_row(stream, av_format("fragment %d", k + 1));
    for (int c = 0; c < size; c++) av_grid_set_text(stream, row, c, av_format("%c", fragment[c]));
    for (int c = 0; c < size; c++) {
      const char ch = fragment[c];
      if (!feed(&parser, ch)) {
        av_grid_mark(stream, row, c, "rejected");
        const int bad = parser.text.len - 1;
        if (parser.field >= 0) {
          av_grid_set_text(fields, parser.field, STATUS, "bad");
          av_grid_mark(fields, parser.field, STATUS, "rejected");
        }
        av_notef(t, "Malformed at character %d: \"%c\" where the parser expected %s. The call is rejected", bad + 1, ch,
                 parser.error);
        return (Parsed){"malformed", parser.names, parser.values, bad};
      }
      av_grid_mark(stream, row, c, "visited");
    }
    int complete = 0;
    for (int v = 0; v < parser.values.len; v++) {
      if (parser.values.items[v][0] != '\0') complete++;
    }
    av_set(t, "complete fields", av_int(complete));
    if (parser.field >= 0) av_grid_set(fields, parser.field, CHARS, parser.text.len - parser.value_start);
    if (ended_number(parser.state) && k + 1 < fragments->len && !warned) {
      warned = true;
      av_notef(t,
               "The fragment ends with the number %s, but more digits may follow: a number is complete only when the "
               "character after it arrives",
               slice(&parser, parser.number_start, parser.text.len));
    }
  }
  if (parser.state == END) {
    av_note(t, "The closing } arrived: every field is complete and the call can run");
    return (Parsed){"complete", parser.names, parser.values, -1};
  }
  if (parser.field >= 0) {
    av_grid_set_text(fields, parser.field, STATUS, "cut");
    av_grid_mark(fields, parser.field, STATUS, "rejected");
  }
  const char *usable = "";
  for (int row = 0; row < parser.names.len; row++) {
    if (parser.values.items[row][0] == '\0') continue;
    usable = av_format("%s%s%s", usable, usable[0] != '\0' ? ", " : "", parser.names.items[row]);
  }
  const char *cut = parser.field >= 0
                        ? av_format("\"%s\" was cut short and must be discarded", parser.names.items[parser.field])
                        : "it ends between fields";
  const int open = av_symbol_stack_size(stack);
  av_notef(t, "The stream stopped with %d %s open: %s. Complete: %s", open, open == 1 ? "container" : "containers", cut,
           usable[0] == '\0' ? "nothing" : usable);
  return (Parsed){"cut off", parser.names, parser.values, -1};
}

static AvStrs strings(const AvJson *list) {
  AvStrs out = {0};
  for (int k = 0; k < av_len(list); k++) av_push(&out, av_at_str(list, k));
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Read");
  av_legend(t, "active", "Arriving");
  av_legend(t, "done", "Complete");
  av_legend(t, "rejected", "Rejected");
  const AvStrs fragments = strings(av_get(input, "fragments"));
  const AvStrs names = strings(av_get(input, "fields"));
  parse_stream(&fragments, &names, t);
}

ALGOVIZ_TOPIC("agents/streaming-json-parser", run);
