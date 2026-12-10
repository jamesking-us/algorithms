// Address translation with a two-level page table and a TLB. A virtual address splits into a
// directory index, a table index and an offset. The TLB, a small cache of recent translations, is
// checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
// holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
// page fault: the operating system takes a free frame, fills the entry and the access is retried.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kPage = 0;  // columns of the TLB
constexpr int kFrame = 1;
constexpr int kLastUse = 2;

// `value` written in binary with exactly `width` digits.
std::string bits(int value, int width) {
  std::string text;
  for (int k = 0; k < width; k++) text += ((value >> (width - 1 - k)) & 1) ? '1' : '0';
  return text;
}

// The number of bits needed to number `count` things.
int width_of(int count) {
  int width = 0;
  while ((1 << width) < count) width++;
  return width;
}

std::vector<std::string> numbered(int count, const std::string& prefix = "") {
  std::vector<std::string> labels;
  for (int k = 0; k < count; k++) labels.push_back(prefix + std::to_string(k));
  return labels;
}

// The virtual address, its bits split into the directory index, the table index and the offset.
TracedText split_address(Tracer& t, int dir_bits, int table_bits, int offset_bits) {
  const int va_width = dir_bits + table_bits + offset_bits;
  TracedText text = t.text("virtual address", std::string(static_cast<std::size_t>(va_width), '0'));
  text.range("directory", 0, dir_bits - 1);
  text.range("table", dir_bits, dir_bits + table_bits - 1);
  text.range("offset", dir_bits + table_bits, va_width - 1);
  return text;
}

class Mmu {
 public:
  Mmu(int dir_bits, int table_bits, int offset_bits, int frames, int tlb_size, Tracer& t)
      : dir_bits_(dir_bits),
        table_bits_(table_bits),
        offset_bits_(offset_bits),
        frame_bits_(width_of(frames)),
        t_(&t),
        virtual_(split_address(t, dir_bits, table_bits, offset_bits)),
        tlb_(t.table("TLB", numbered(tlb_size), {"page", "frame", "last use"})),
        directory_(t.table("directory", numbered(1 << dir_bits), {"table in frame"})),
        tables_(t.table("page tables", numbered(1 << dir_bits, "dir "), numbered(1 << table_bits))),
        memory_(t.table("frames", {"holds"}, numbered(frames))),
        physical_(t.text("physical address", std::string(static_cast<std::size_t>(frame_bits_ + offset_bits), '0'))) {
    physical_.range("frame", 0, frame_bits_ - 1);
    physical_.range("offset", frame_bits_, frame_bits_ + offset_bits - 1);
    // What the tables hold, -1 for an empty entry or slot.
    tlb_page_.assign(static_cast<std::size_t>(tlb_size), -1);
    tlb_last_.assign(static_cast<std::size_t>(tlb_size), 0);
    dir_entry_.assign(static_cast<std::size_t>(1 << dir_bits), -1);
    table_entry_.assign(static_cast<std::size_t>(1 << dir_bits), std::vector<int>(static_cast<std::size_t>(1 << table_bits), -1));
    used_.assign(static_cast<std::size_t>(frames), false);
    used_[0] = true;  // frame 0 holds the directory
    memory_.set_text(0, 0, "dir");
  }

  // The physical address of a virtual address, or -1 if memory has run out.
  int translate(int address, int now) {
    const int offset_mask = (1 << offset_bits_) - 1;
    const int page = address >> offset_bits_;
    const int d = page >> table_bits_;
    const int e = page & ((1 << table_bits_) - 1);
    t_->set("virtual page", page);
    virtual_.splice(0, virtual_.size(), bits(address, virtual_.size()));

    int frame = -1;
    for (int r = 0; r < static_cast<int>(tlb_page_.size()); r++) {  // the TLB compares every entry at once; here, one by one
      if (tlb_page_[at(r)] >= 0 && tlb_.get(r, kPage) == page) {
        frame = tlb_.get(r, kFrame);
        tlb_last_[at(r)] = now;
        tlb_.set(r, kLastUse, now);
        hits_++;
        t_->set("TLB hits", hits_);
        break;
      }
    }
    if (frame < 0) {
      misses_++;
      t_->set("TLB misses", misses_);
      frame = walk(page, d, e);
      if (frame < 0) {
        t_->note("No frame is free: the access fails");
        return -1;
      }
      remember(page, frame, now);
    }

    const int physical = (frame << offset_bits_) | (address & offset_mask);
    physical_.splice(0, physical_.size(), bits(physical, physical_.size()));
    return physical;
  }

 private:
  static std::size_t at(int i) { return static_cast<std::size_t>(i); }

  // The lowest free frame, now holding `holds`, or -1 if memory is full.
  int free_frame(const std::string& holds) {
    for (int f = 0; f < static_cast<int>(used_.size()); f++) {
      if (!used_[at(f)]) {
        used_[at(f)] = true;
        memory_.set_text(0, f, holds);
        return f;
      }
    }
    return -1;
  }

  void fault(const std::string& what) {
    faults_++;
    t_->set("page faults", faults_);
    t_->note(what);
  }

  // Walk the two levels for a page, filling empty entries. Return its frame, or -1.
  int walk(int page, int d, int e) {
    if (dir_entry_[at(d)] < 0) {
      directory_.get(d, 0);
      fault("Page fault: directory entry " + std::to_string(d) + " is empty, so a frame is found for its page table");
      int table_frame = free_frame("T" + std::to_string(d));
      if (table_frame < 0) return -1;
      dir_entry_[at(d)] = table_frame;
      directory_.set(d, 0, table_frame);
    } else {
      directory_.get(d, 0);
    }
    if (table_entry_[at(d)][at(e)] < 0) {
      tables_.get(d, e);
      fault("Page fault: page " + std::to_string(page) + " is not in memory, so a frame is found for it");
      int frame = free_frame("p" + std::to_string(page));
      if (frame < 0) return -1;
      table_entry_[at(d)][at(e)] = frame;
      tables_.set(d, e, frame);
      return frame;
    }
    return tables_.get(d, e);
  }

  // Put a translation in the TLB: in an empty entry, or over the least recently used one.
  void remember(int page, int frame, int now) {
    int slot = 0;
    for (int r = 0; r < static_cast<int>(tlb_page_.size()); r++) {
      if (tlb_page_[at(r)] < 0) {
        slot = r;
        break;
      }
      if (tlb_last_[at(r)] < tlb_last_[at(slot)]) slot = r;
    }
    tlb_page_[at(slot)] = page;
    tlb_last_[at(slot)] = now;
    tlb_.set(slot, kPage, page);
    tlb_.set(slot, kFrame, frame);
    tlb_.set(slot, kLastUse, now);
  }

  int dir_bits_;
  int table_bits_;
  int offset_bits_;
  int frame_bits_;
  Tracer* t_;
  TracedText virtual_;
  TracedGrid tlb_;
  TracedGrid directory_;
  TracedGrid tables_;
  TracedGrid memory_;
  TracedText physical_;
  std::vector<int> tlb_page_;
  std::vector<int> tlb_last_;
  std::vector<int> dir_entry_;
  std::vector<std::vector<int>> table_entry_;
  std::vector<bool> used_;
  int hits_ = 0;
  int misses_ = 0;
  int faults_ = 0;
};

void run(const Json& input, Tracer& t) {
  Mmu mmu(static_cast<int>(input["dir_bits"].as_int()), static_cast<int>(input["table_bits"].as_int()),
          static_cast<int>(input["offset_bits"].as_int()), static_cast<int>(input["frames"].as_int()),
          static_cast<int>(input["tlb"].as_int()), t);
  int now = 0;
  for (const Json& address : input["accesses"].as_array()) {
    now++;
    t.set("access", now);
    if (mmu.translate(static_cast<int>(address.as_int()), now) < 0) break;
  }
}

ALGOVIZ_TOPIC("systems/page-table-translation", run)

}  // namespace
