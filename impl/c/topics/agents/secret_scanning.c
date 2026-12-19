// Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or a
// password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
// and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
// English words and identifiers repeat a few letters; random keys do not.
#include "algoviz/topic.h"

static const double LN2 = 0.6931471805599453;
static const char SEPARATORS[] = " \t=:,;\"'()[]{}<>";  // what ends a token
enum { LENGTH = 0, DISTINCT = 1, ENTROPY = 2, PREFIX = 3, FLAGGED = 4 };  // the columns of the table

// Shannon entropy in bits per character: the sum over the distinct characters of -p * log2(p), where p is
// the share of the token's characters that are that one.
static double entropy(const char *token) {
  int counts[256] = {0};
  const size_t size = strlen(token);
  for (const unsigned char *ch = (const unsigned char *)token; *ch; ch++) counts[*ch]++;
  double bits = 0.0;
  for (int code = 0; code < 256; code++) {
    if (counts[code] > 0) {
      const double p = (double)counts[code] / (double)size;
      bits -= p * (av_log(p) / LN2);
    }
  }
  return bits;
}

// How many different characters the token uses.
static int distinct(const char *token) {
  bool seen[256] = {false};
  int count = 0;
  for (const unsigned char *ch = (const unsigned char *)token; *ch; ch++) {
    if (!seen[*ch]) {
      seen[*ch] = true;
      count++;
    }
  }
  return count;
}

static bool is_separator(char ch) { return memchr(SEPARATORS, ch, sizeof SEPARATORS - 1) != NULL; }

typedef struct {
  int start;
  int end;
} Span;

typedef AV_VEC(Span) Spans;

// The tokens of a line as (start, end) positions, end exclusive.
static Spans tokens(const char *line) {
  Spans found = {0};
  const int length = (int)strlen(line);
  int start = -1;
  for (int i = 0; i <= length; i++) {
    if (i < length && !is_separator(line[i])) {
      if (start < 0) start = i;
    } else if (start >= 0) {
      av_push(&found, (Span){start, i});
      start = -1;
    }
  }
  return found;
}

typedef struct {
  const char *const *prefixes;
  int prefix_count;
  int min_length;    // shorter tokens are not looked at
  double threshold;  // bits per character at which a long token is flagged
  AvTracer *t;
  AvText *view;
  AvGrid *table;
  AvStrs flagged;
} Scanner;

static Scanner new_scanner(const char *first_line, const char *const *prefixes, int prefix_count, int min_length,
                           double threshold, AvTracer *t) {
  Scanner scanner = {prefixes, prefix_count, min_length, threshold, t, NULL, NULL, {0}};
  scanner.view = av_text(t, "line", first_line);
  static const char *const no_rows[1] = {NULL};
  static const char *const columns[] = {"length", "distinct", "entropy", "prefix", "flagged"};
  scanner.table = av_table(t, "candidates", no_rows, 0, columns, 5);
  return scanner;
}

// Why the token is flagged ("prefix" or "entropy"), or "pass".
static const char *judge(const Scanner *scanner, const char *token, double bits) {
  for (int k = 0; k < scanner->prefix_count; k++) {
    const char *prefix = scanner->prefixes[k];
    if (strncmp(token, prefix, strlen(prefix)) == 0) return "prefix";
  }
  if (bits >= scanner->threshold) return "entropy";
  return "pass";
}

// Show the line, step through its tokens, and judge each one long enough to be a secret.
static void scan_line(Scanner *scanner, int number, const char *line) {
  av_set(scanner->t, "line number", av_int(number));
  if (number > 1) av_text_splice(scanner->view, 0, av_text_size(scanner->view), line);
  const Spans spans = tokens(line);
  for (int k = 0; k < spans.len; k++) {
    const int start = spans.items[k].start;
    const int end = spans.items[k].end;
    const char *token = av_format("%.*s", end - start, line + start);
    const int length = end - start;
    av_text_range(scanner->view, "token", start, end - 1);
    if (length < scanner->min_length) continue;
    const int row = av_grid_add_row(scanner->table, length <= 10 ? token : av_format("%.8s..", token));
    const double bits = entropy(token);
    av_grid_set(scanner->table, row, LENGTH, length);
    av_grid_set(scanner->table, row, DISTINCT, distinct(token));
    av_grid_set_real(scanner->table, row, ENTROPY, bits);
    const char *reason = judge(scanner, token, bits);
    av_grid_set_text(scanner->table, row, PREFIX, strcmp(reason, "prefix") == 0 ? "yes" : "no");
    if (strcmp(reason, "pass") == 0) {
      av_grid_set_text(scanner->table, row, FLAGGED, "no");
      av_grid_mark(scanner->table, row, FLAGGED, "done");
    } else {
      av_grid_set_text(scanner->table, row, FLAGGED, "yes");
      av_grid_mark(scanner->table, row, FLAGGED, "rejected");
      for (int i = start; i < end; i++) av_text_mark(scanner->view, i, "rejected");
      av_push(&scanner->flagged, token);
      av_set(scanner->t, "flagged", av_int(scanner->flagged.len));
    }
  }
  av_text_range(scanner->view, "token", 0, -1);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Flagged");
  av_legend(t, "done", "Passed");
  const AvJson *line_list = av_get(input, "lines");
  const int line_count = av_len(line_list);
  const char **lines = av_as_strs(line_list);
  const AvJson *prefix_list = av_get(input, "prefixes");
  Scanner scanner = new_scanner(av_at_str(line_list, 0), av_as_strs(prefix_list), av_len(prefix_list),
                                (int)av_get_int(input, "min_length"), av_get_real(input, "threshold"), t);
  av_set(t, "flagged", av_int(0));
  for (int number = 0; number < line_count; number++) scan_line(&scanner, number + 1, lines[number]);
  const int count = scanner.flagged.len;
  if (count == 0) {
    av_note(t, "Nothing is flagged: the commit goes through");
  } else if (count == 1) {
    av_note(t, "1 token is flagged: the commit is stopped until someone looks at it");
  } else {
    av_notef(t, "%d tokens are flagged: the commit is stopped until someone looks at them", count);
  }
}

ALGOVIZ_TOPIC("agents/secret-scanning", run);
