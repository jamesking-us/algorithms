// Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
// it and the text to put in its place. The edit is applied only if the search text occurs exactly
// once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
// which one was meant.
//
// No language model runs here: the edits are scripted, where a real agent's model would write them.
#include "algoviz/topic.h"

typedef struct {
  const char *search;
  const char *replace;
} Edit;

// Where the search text occurs in the file. Stops at the second match: two is already too many.
static AvInts find_matches(AvText *file, AvText *search) {
  const int n = av_text_size(file);
  const int m = av_text_size(search);
  AvInts matches = {0};
  for (int start = 0; start <= n - m; start++) {
    av_text_align(search, file, start);
    int matched = 0;
    while (matched < m && av_text_equal(file, start + matched, search, matched)) {
      matched++;
    }
    if (matched == m) {
      av_push(&matches, start);
      if (matches.len == 2) break;
    }
  }
  return matches;
}

// Replace the one occurrence of the search text. Return where it matched (at most two places are
// reported); the file changes only if that is exactly one place.
static AvInts apply_edit(AvText *file, AvText *search, const char *replacement) {
  const AvInts matches = find_matches(file, search);
  if (matches.len == 1) {
    const int at = matches.items[0];
    av_text_align(search, file, at);
    av_text_splice(file, at, av_text_size(search), replacement);
    for (int i = at; i < at + (int)strlen(replacement); i++) {
      av_text_mark(file, i, "done");
    }
  }
  return matches;
}

// Apply the edits one after another, each to the file the earlier ones left. Return the number of
// matches each edit found (2 stands for two or more).
static int *apply_all(AvText *file, const Edit *edits, int count, AvTracer *t) {
  AvText *search = av_text(t, "search", "");
  AvText *replace = av_text(t, "replace", "");
  int *counts = AV_NEW(int, count);
  int applied = 0;
  for (int k = 0; k < count; k++) {
    const Edit *edit = &edits[k];
    if (k > 0 && counts[k - 1] == 2) {
      av_text_range(file, "first match", 0, -1);  // the refused edit's two matches are no longer shown
      av_text_range(file, "second match", 0, -1);
    }
    av_text_splice(search, 0, av_text_size(search), edit->search);
    av_text_splice(replace, 0, av_text_size(replace), edit->replace);
    const AvInts matches = apply_edit(file, search, edit->replace);
    const char *name = av_format("edit %d", k + 1);
    if (matches.len == 1) {
      applied++;
      av_set(t, name, av_str(av_format("applied at position %d", matches.items[0])));
    } else if (matches.len == 0) {
      av_set(t, name, av_str("refused, no match"));
      av_notef(t,
               "Edit %d: the search text is nowhere in the file. The file is not what the edit was written against, "
               "so the edit is refused and nothing changes",
               k + 1);
    } else {
      av_text_range(file, "first match", matches.items[0], matches.items[0] + av_text_size(search) - 1);
      av_text_range(file, "second match", matches.items[1], matches.items[1] + av_text_size(search) - 1);
      av_set(t, name, av_str("refused, more than one match"));
      av_notef(t,
               "Edit %d: the search text matches at position %d and again at %d, and nothing says which was meant. The "
               "edit is refused and nothing changes",
               k + 1, matches.items[0], matches.items[1]);
    }
    counts[k] = matches.len;
    av_set(t, "edits applied", av_str(av_format("%d of %d", applied, k + 1)));
  }
  return counts;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Replaced");
  AvText *file = av_text(t, "file", av_get_str(input, "file"));
  const AvJson *list = av_get(input, "edits");
  const int count = av_len(list);
  Edit *edits = AV_NEW(Edit, count);
  for (int k = 0; k < count; k++) {
    edits[k] = (Edit){av_get_str(av_at(list, k), "search"), av_get_str(av_at(list, k), "replace")};
  }
  apply_all(file, edits, count, t);
}

ALGOVIZ_TOPIC("agents/search-replace-edit", run);
