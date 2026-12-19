// Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
// only when the page was the sole target of its pointers does the directory double.
#include "algoviz/topic.h"

enum { MAX_DEPTH = 4 };  // the directory never grows past 2^4 = 16 slots
static const char page_letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

// The value in base 2, padded with zeros to at least `width` digits.
static const char *binary(int value, int width) {
  const char *digits = "";
  while (value > 0 || (int)strlen(digits) < width) {
    digits = av_format("%c%s", '0' + value % 2, digits);
    value /= 2;
  }
  return digits[0] == '\0' ? "0" : digits;
}

static const char *page_name(int page) { return av_format("%c", page_letters[page]); }

// A set of non-negative integers kept in pages of `capacity` keys each.
//
// The directory has 2^depth slots. Slot s points to the page holding every key whose last
// `depth` bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
// agree with it in their last d bits. The hash of a key is the key itself, so the bits that
// choose a slot are plain to see.
typedef struct {
  AvTracer *t;
  int capacity;
  int depth;   // the global depth: the directory has 2^depth slots
  int *local;  // the local depth of every page
  int used;    // pages A and B to start with; the rest are free
  AvBuckets *directory;
  AvBuckets *pages;
} ExtendibleHashTable;

static ExtendibleHashTable extendible_hash_table(AvTracer *t, int capacity, int pages) {
  const char **names = AV_NEW(const char *, pages);
  for (int page = 0; page < pages; page++) {
    names[page] = page_name(page);
  }
  ExtendibleHashTable table = {t, capacity, 1, AV_NEW(int, pages), 2, NULL, NULL};
  table.directory = av_buckets(t, "directory", 2);
  table.pages = av_labelled_buckets(t, "pages", pages, names);
  table.local[0] = 1;
  table.local[1] = 1;
  for (int slot = 0; slot < 2; slot++) {
    av_buckets_put_value_label(table.directory, slot, slot, 1, page_name(slot));
  }
  av_set(t, "global depth", av_int(table.depth));
  return table;
}

// The directory slot of a key: its last `depth` bits.
static int slot_of(const ExtendibleHashTable *table, int key) { return key % (1 << table->depth); }

// Follow the key's directory slot to its page.
static int locate(ExtendibleHashTable *table, int key) {
  int slot = slot_of(table, key);
  const char *bits = table->depth == 1 ? "bit" : "bits";
  av_set(table->t, "hash",
         av_str(av_format("%d = %s, last %d %s %s -> slot %d", key, binary(key, table->depth), table->depth, bits,
                          binary(slot, table->depth), slot)));
  av_buckets_probe(table->directory, slot);
  int page = av_buckets_peek_key(table->directory, slot, 0);
  av_buckets_probe(table->pages, page);
  return page;
}

// Compare the key with every key in the page.
static bool find_in(ExtendibleHashTable *table, int page, int key) {
  for (int i = 0; i < av_buckets_size(table->pages, page); i++) {
    if (av_buckets_key(table->pages, page, i) == key) {
      return true;
    }
  }
  return false;
}

// Twice as many slots: slot s + 2^depth points where slot s does.
static void double_directory(ExtendibleHashTable *table) {
  int old = 1 << table->depth;
  int *targets = AV_NEW(int, old);
  for (int slot = 0; slot < old; slot++) {
    targets[slot] = av_buckets_peek_key(table->directory, slot, 0);
  }
  table->depth++;
  av_notef(table->t, "The page's local depth equals the global depth: double the directory to %d slots", 2 * old);
  av_buckets_resize(table->directory, 2 * old);
  for (int slot = 0; slot < 2 * old; slot++) {
    int page = targets[slot % old];
    av_buckets_put_value_label(table->directory, slot, page, table->local[page], page_name(page));
  }
  av_set(table->t, "global depth", av_int(table->depth));
}

// Split a full page in two by one more bit of its keys. Returns false if there is no room.
static bool split(ExtendibleHashTable *table, int page) {
  int *local = &table->local[page];
  if (*local == table->depth) {
    if (table->depth == MAX_DEPTH) {
      av_notef(table->t, "Page %s is full and the directory may not grow past %d slots", page_name(page), 1 << MAX_DEPTH);
      return false;
    }
    double_directory(table);
  } else {
    av_notef(table->t, "Page %s has local depth %d, less than the global depth %d: it splits without the directory growing",
             page_name(page), *local, table->depth);
  }
  if (table->used == av_buckets_count(table->pages)) {
    av_notef(table->t, "Page %s is full and there is no free page to split it into", page_name(page));
    return false;
  }
  int fresh = table->used++;
  int bit = *local;  // the bit that now tells the two pages apart
  *local = bit + 1;
  table->local[fresh] = bit + 1;
  av_notef(table->t, "Split page %s: keys with bit %d set move to page %s, and both have local depth %d",
           page_name(page), bit, page_name(fresh), bit + 1);
  int i = 0;
  while (i < av_buckets_size(table->pages, page)) {
    int moving = av_buckets_key(table->pages, page, i);
    if ((moving >> bit) % 2 == 1) {
      av_buckets_remove(table->pages, page, i);
      av_buckets_put(table->pages, fresh, moving);
    } else {
      i++;
    }
  }
  // Of the slots that pointed to the old page, those with the new bit set now point to the new one.
  for (int slot = 0; slot < (1 << table->depth); slot++) {
    if (av_buckets_peek_key(table->directory, slot, 0) == page) {
      if ((slot >> bit) % 2 == 1) {
        av_buckets_remove(table->directory, slot, 0);
        av_buckets_put_value_label(table->directory, slot, fresh, bit + 1, page_name(fresh));
      } else {
        av_buckets_set_value(table->directory, slot, 0, bit + 1);
      }
    }
  }
  return true;
}

static bool contains(ExtendibleHashTable *table, int key) { return find_in(table, locate(table, key), key); }

// Add a key. Returns false if it was already there or there was no room to split.
static bool add(ExtendibleHashTable *table, int key) {
  while (true) {
    int page = locate(table, key);
    if (find_in(table, page, key)) {
      return false;
    }
    if (av_buckets_size(table->pages, page) < table->capacity) {
      av_buckets_put(table->pages, page, key);
      return true;
    }
    if (!split(table, page)) {
      return false;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  ExtendibleHashTable table =
      extendible_hash_table(t, (int)av_get_int(input, "capacity"), (int)av_get_int(input, "pages"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int key = (int)av_at_int(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&table, key);
    } else if (strcmp(name, "contains") == 0) {
      contains(&table, key);
    }
  }
}

ALGOVIZ_TOPIC("hashing/extendible-hashing", run);
