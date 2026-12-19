// Trigram index for code search: to find a string in many files without reading them all, index every
// file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
// occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
// posting lists gives the only files that can match. They are candidates, not answers: each is then read
// to confirm, because the trigrams may all be there without being next to each other.
#include "algoviz/topic.h"

typedef AV_VEC(AvInts) IntsList;

// Every trigram with its posting list, as parallel arrays.
typedef struct {
  AvStrs keys;
  IntsList postings;
} Index;

// The distinct three-character pieces of a text, in order of first appearance.
static AvStrs trigrams(const char *text) {
  AvStrs found = {0};
  const int n = (int)strlen(text);
  for (int i = 0; i + 3 <= n; i++) {
    const char *piece = av_format("%.3s", text + i);
    if (!av_strs_contains(&found, piece)) {
      av_push(&found, piece);
    }
  }
  return found;
}

// The posting list of every trigram: the numbers of the files that contain it, ascending.
static Index build_index(const char *const *contents, int nfiles) {
  Index index = {{0}, {0}};
  for (int file = 0; file < nfiles; file++) {
    const AvStrs pieces = trigrams(contents[file]);
    for (int k = 0; k < pieces.len; k++) {
      int at = av_strs_index(&index.keys, pieces.items[k]);
      if (at < 0) {
        av_push(&index.keys, pieces.items[k]);
        av_push(&index.postings, (AvInts){0});
        at = index.keys.len - 1;
      }
      av_push(&index.postings.items[at], file);
    }
  }
  return index;
}

// The numbers in both of two ascending lists, found by walking the two together.
static AvInts intersect(const AvInts *a, const AvInts *b) {
  AvInts both = {0};
  int i = 0;
  int j = 0;
  while (i < a->len && j < b->len) {
    if (a->items[i] == b->items[j]) {
      av_push(&both, a->items[i]);
      i++;
      j++;
    } else if (a->items[i] < b->items[j]) {
      i++;
    } else {
      j++;
    }
  }
  return both;
}

// Find the files that contain the query. Return the candidates the index gives and, in *matches_out,
// the files of those that really match.
static AvInts search(const char *query, const char *const *contents, int nfiles, const Index *index, AvGrid *lists,
                     AvGrid *files, AvTracer *t, AvInts *matches_out) {
  AvInts candidates = {0};  // without a trigram to look up, every file is a candidate
  for (int file = 0; file < nfiles; file++) {
    av_push(&candidates, file);
  }
  av_set(t, "candidates", av_int(candidates.len));
  const AvStrs pieces = trigrams(query);
  for (int k = 0; k < pieces.len; k++) {
    const char *piece = pieces.items[k];
    const int row = av_grid_add_row(lists, av_format("\"%s\"", piece));
    const int at = av_strs_index(&index->keys, piece);
    const AvInts posting = at < 0 ? (AvInts){0} : index->postings.items[at];
    for (int p = 0; p < posting.len; p++) {
      av_grid_set_text(lists, row, posting.items[p], "x");
    }
    candidates = intersect(&candidates, &posting);
    for (int c = 0; c < candidates.len; c++) {
      av_grid_mark(lists, row, candidates.items[c], "frontier");
    }
    av_set(t, "candidates", av_int(candidates.len));
    if (candidates.len == 0) {
      break;  // no file has every trigram so far: nothing can match
    }
  }
  AvInts matches = {0};
  int scanned = 0;
  av_set(t, "files read", av_int(scanned));
  for (int c = 0; c < candidates.len; c++) {  // confirm each candidate by reading it
    const int file = candidates.items[c];
    av_grid_mark(files, file, 0, "active");
    scanned++;
    av_set(t, "files read", av_int(scanned));
    if (strstr(contents[file], query) != NULL) {
      av_push(&matches, file);
      av_grid_set_text(files, file, 0, "yes");
      av_grid_mark(files, file, 0, "done");
    } else {
      av_grid_set_text(files, file, 0, "no");
      av_grid_mark(files, file, 0, "path");
    }
  }
  *matches_out = matches;
  return candidates;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Still a candidate");
  av_legend(t, "active", "Being read");
  av_legend(t, "done", "Contains the query");
  av_legend(t, "path", "Read for nothing");
  const int nfiles = av_len(av_get(input, "names"));
  const char **names = av_as_strs(av_get(input, "names"));
  const char **contents = av_as_strs(av_get(input, "contents"));
  const char *query = av_get_str(input, "query");
  const Index index = build_index(contents, nfiles);
  av_set(t, "query", av_str(av_format("\"%s\"", query)));
  av_set(t, "trigrams in the index", av_int(index.keys.len));
  const char **rows = AV_NEW(const char *, nfiles + 1);
  for (int f = 0; f < nfiles; f++) {
    rows[f] = av_format("%s: %s", names[f], contents[f]);
  }
  const char *match_column[] = {"match"};
  AvGrid *files = av_table(t, "files", rows, nfiles, match_column, 1);
  static const char *const no_rows[] = {""};
  AvGrid *lists = av_table(t, "posting lists", no_rows, 0, names, nfiles);
  const int length = (int)strlen(query);
  if (length < 3) {
    av_note(t,
            "The query is shorter than three characters and so has no trigram: the index cannot rule out "
            "any file, and every file must be read");
  }
  AvInts matches = {0};
  const AvInts candidates = search(query, contents, nfiles, &index, lists, files, t, &matches);
  if (length >= 3 && matches.len < candidates.len) {
    av_notef(t,
             "%d of the %d candidates had every trigram of the query but not the query: the trigrams were there, just "
             "not side by side",
             candidates.len - matches.len, candidates.len);
  }
  av_notef(t, "%d of %d files match, found by reading %d of them", matches.len, nfiles, candidates.len);
}

ALGOVIZ_TOPIC("developer-tools/trigram-code-search", run);
