// Address translation with a two-level page table and a TLB. A virtual address splits into a
// directory index, a table index and an offset. The TLB, a small cache of recent translations, is
// checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
// holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
// page fault: the operating system takes a free frame, fills the entry and the access is retried.
#include "algoviz/topic.h"

enum { PAGE = 0, FRAME = 1, LAST_USE = 2 };  // columns of the TLB

// `value` written in binary with exactly `width` digits.
static const char *bits(int value, int width) {
  char *text = AV_NEW(char, width + 1);
  for (int k = 0; k < width; k++) text[k] = ((value >> (width - 1 - k)) & 1) ? '1' : '0';
  return text;
}

// The number of bits needed to number `count` things.
static int width_of(int count) {
  int width = 0;
  while ((1 << width) < count) width++;
  return width;
}

static const char **numbered(int count, const char *prefix) {
  const char **labels = AV_NEW(const char *, count > 0 ? count : 1);
  for (int k = 0; k < count; k++) labels[k] = av_format("%s%d", prefix, k);
  return labels;
}

static const char *zeros(int width) {
  char *text = AV_NEW(char, width + 1);
  memset(text, '0', (size_t)width);
  return text;
}

// The virtual address, its bits split into the directory index, the table index and the offset.
static AvText *split_address(AvTracer *t, int dir_bits, int table_bits, int offset_bits) {
  const int va_width = dir_bits + table_bits + offset_bits;
  AvText *text = av_text(t, "virtual address", zeros(va_width));
  av_text_range(text, "directory", 0, dir_bits - 1);
  av_text_range(text, "table", dir_bits, dir_bits + table_bits - 1);
  av_text_range(text, "offset", dir_bits + table_bits, va_width - 1);
  return text;
}

typedef struct {
  int dir_bits;
  int table_bits;
  int offset_bits;
  int frame_bits;
  AvTracer *t;
  AvText *virtual_address;
  AvGrid *tlb;
  AvGrid *directory;
  AvGrid *tables;
  AvGrid *memory;
  AvText *physical;
  int tlb_size;
  int *tlb_page;
  int *tlb_last;
  int *dir_entry;
  int *table_entry;  // (1 << dir_bits) rows of (1 << table_bits)
  int frames;
  bool *used;
  int hits;
  int misses;
  int faults;
} Mmu;

static Mmu *new_mmu(int dir_bits, int table_bits, int offset_bits, int frames, int tlb_size, AvTracer *t) {
  Mmu *mmu = AV_NEW(Mmu, 1);
  mmu->dir_bits = dir_bits;
  mmu->table_bits = table_bits;
  mmu->offset_bits = offset_bits;
  mmu->frame_bits = width_of(frames);
  mmu->t = t;
  mmu->virtual_address = split_address(t, dir_bits, table_bits, offset_bits);
  const char *tlb_columns[] = {"page", "frame", "last use"};
  mmu->tlb = av_table(t, "TLB", numbered(tlb_size, ""), tlb_size, tlb_columns, 3);
  const char *directory_column[] = {"table in frame"};
  mmu->directory = av_table(t, "directory", numbered(1 << dir_bits, ""), 1 << dir_bits, directory_column, 1);
  mmu->tables = av_table(t, "page tables", numbered(1 << dir_bits, "dir "), 1 << dir_bits, numbered(1 << table_bits, ""),
                         1 << table_bits);
  const char *memory_row[] = {"holds"};
  mmu->memory = av_table(t, "frames", memory_row, 1, numbered(frames, ""), frames);
  mmu->physical = av_text(t, "physical address", zeros(mmu->frame_bits + offset_bits));
  av_text_range(mmu->physical, "frame", 0, mmu->frame_bits - 1);
  av_text_range(mmu->physical, "offset", mmu->frame_bits, mmu->frame_bits + offset_bits - 1);
  // What the tables hold, -1 for an empty entry or slot.
  mmu->tlb_size = tlb_size;
  mmu->tlb_page = AV_NEW(int, tlb_size);
  for (int r = 0; r < tlb_size; r++) mmu->tlb_page[r] = -1;
  mmu->tlb_last = AV_NEW(int, tlb_size);
  mmu->dir_entry = AV_NEW(int, 1 << dir_bits);
  for (int d = 0; d < (1 << dir_bits); d++) mmu->dir_entry[d] = -1;
  const int entries = (1 << dir_bits) * (1 << table_bits);
  mmu->table_entry = AV_NEW(int, entries);
  for (int k = 0; k < entries; k++) mmu->table_entry[k] = -1;
  mmu->frames = frames;
  mmu->used = AV_NEW(bool, frames);
  mmu->used[0] = true;  // frame 0 holds the directory
  av_grid_set_text(mmu->memory, 0, 0, "dir");
  return mmu;
}

// The lowest free frame, now holding `holds`, or -1 if memory is full.
static int free_frame(Mmu *mmu, const char *holds) {
  for (int f = 0; f < mmu->frames; f++) {
    if (!mmu->used[f]) {
      mmu->used[f] = true;
      av_grid_set_text(mmu->memory, 0, f, holds);
      return f;
    }
  }
  return -1;
}

static void fault(Mmu *mmu, const char *what) {
  mmu->faults++;
  av_set(mmu->t, "page faults", av_int(mmu->faults));
  av_note(mmu->t, what);
}

// Walk the two levels for a page, filling empty entries. Return its frame, or -1.
static int walk(Mmu *mmu, int page, int d, int e) {
  if (mmu->dir_entry[d] < 0) {
    av_grid_get(mmu->directory, d, 0);
    fault(mmu, av_format("Page fault: directory entry %d is empty, so a frame is found for its page table", d));
    const int table_frame = free_frame(mmu, av_format("T%d", d));
    if (table_frame < 0) return -1;
    mmu->dir_entry[d] = table_frame;
    av_grid_set(mmu->directory, d, 0, table_frame);
  } else {
    av_grid_get(mmu->directory, d, 0);
  }
  int *entry = &mmu->table_entry[d * (1 << mmu->table_bits) + e];
  if (*entry < 0) {
    av_grid_get(mmu->tables, d, e);
    fault(mmu, av_format("Page fault: page %d is not in memory, so a frame is found for it", page));
    const int frame = free_frame(mmu, av_format("p%d", page));
    if (frame < 0) return -1;
    *entry = frame;
    av_grid_set(mmu->tables, d, e, frame);
    return frame;
  }
  return av_grid_get(mmu->tables, d, e);
}

// Put a translation in the TLB: in an empty entry, or over the least recently used one.
static void remember(Mmu *mmu, int page, int frame, int now) {
  int slot = 0;
  for (int r = 0; r < mmu->tlb_size; r++) {
    if (mmu->tlb_page[r] < 0) {
      slot = r;
      break;
    }
    if (mmu->tlb_last[r] < mmu->tlb_last[slot]) slot = r;
  }
  mmu->tlb_page[slot] = page;
  mmu->tlb_last[slot] = now;
  av_grid_set(mmu->tlb, slot, PAGE, page);
  av_grid_set(mmu->tlb, slot, FRAME, frame);
  av_grid_set(mmu->tlb, slot, LAST_USE, now);
}

// The physical address of a virtual address, or -1 if memory has run out.
static int translate(Mmu *mmu, int address, int now) {
  const int offset_mask = (1 << mmu->offset_bits) - 1;
  const int page = address >> mmu->offset_bits;
  const int d = page >> mmu->table_bits;
  const int e = page & ((1 << mmu->table_bits) - 1);
  av_set(mmu->t, "virtual page", av_int(page));
  const int va_size = av_text_size(mmu->virtual_address);
  av_text_splice(mmu->virtual_address, 0, va_size, bits(address, va_size));

  int frame = -1;
  for (int r = 0; r < mmu->tlb_size; r++) {  // the TLB compares every entry at once; here, one by one
    if (mmu->tlb_page[r] >= 0 && av_grid_get(mmu->tlb, r, PAGE) == page) {
      frame = av_grid_get(mmu->tlb, r, FRAME);
      mmu->tlb_last[r] = now;
      av_grid_set(mmu->tlb, r, LAST_USE, now);
      mmu->hits++;
      av_set(mmu->t, "TLB hits", av_int(mmu->hits));
      break;
    }
  }
  if (frame < 0) {
    mmu->misses++;
    av_set(mmu->t, "TLB misses", av_int(mmu->misses));
    frame = walk(mmu, page, d, e);
    if (frame < 0) {
      av_note(mmu->t, "No frame is free: the access fails");
      return -1;
    }
    remember(mmu, page, frame, now);
  }

  const int physical = (frame << mmu->offset_bits) | (address & offset_mask);
  const int pa_size = av_text_size(mmu->physical);
  av_text_splice(mmu->physical, 0, pa_size, bits(physical, pa_size));
  return physical;
}

static void run(const AvJson *input, AvTracer *t) {
  Mmu *mmu = new_mmu((int)av_get_int(input, "dir_bits"), (int)av_get_int(input, "table_bits"),
                     (int)av_get_int(input, "offset_bits"), (int)av_get_int(input, "frames"),
                     (int)av_get_int(input, "tlb"), t);
  int now = 0;
  const AvJson *accesses = av_get(input, "accesses");
  for (int k = 0; k < av_len(accesses); k++) {
    now++;
    av_set(t, "access", av_int(now));
    if (translate(mmu, (int)av_at_int(accesses, k), now) < 0) break;
  }
}

ALGOVIZ_TOPIC("systems/page-table-translation", run);
