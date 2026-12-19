// A paged key-value cache. The cache memory is cut into fixed-size pages; each request keeps a block table
// that maps its token positions, a page at a time, to whichever physical pages it was given, and free pages wait
// in a free list. A request takes a new page only when its last one is full, so it wastes less than a page,
// where a contiguous reservation sized for the longest possible text wastes the rest of that reservation.
// Requests that start with the same tokens share the pages of that prefix: a page counts its users, and a
// request that wants to write into a shared page first copies it (copy on write). When no page is free, the
// request admitted last is evicted: its pages are freed and it waits to be computed again.
//
// The tokens are words from the input and the replies are scripted: the memory management is the real
// mechanism, there is no model.
#include <algorithm>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Words = std::vector<std::string>;

Words words_of(const std::string& text) {
  Words words;
  std::istringstream in(text);
  for (std::string word; in >> word;) words.push_back(word);
  return words;
}

struct Request {
  std::string name;
  int arrive = 0;
  Words prompt;
  Words reply;
  int row = 0;              // its row in the block tables
  Words tokens;             // the tokens whose keys and values are in the cache
  int written = 0;          // how many reply tokens it has produced, kept across an eviction
  std::vector<int> blocks;  // the block table: the physical page of each logical page
  bool told_to_wait = false;  // whether a note already said it is waiting for pages
};

// Pages of `page_size` slots, a reference count per page, a free list and a block table per request.
class PagedCache {
 public:
  PagedCache(Tracer& t, int page_count, int page_size, const std::vector<std::string>& names, int max_pages)
      : t_(&t),
        page_size_(page_size),
        pages_(t.table("pages", page_labels(page_count), page_columns(page_size))),
        blocks_(t.table("block tables", names, block_columns(page_size, max_pages))),
        free_(t.queue("free pages")),
        refs_(static_cast<std::size_t>(page_count), 0),
        users_(static_cast<std::size_t>(page_count)) {
    for (int p = 0; p < page_count; p++) free_.push(p);
  }

  int page_size() const { return page_size_; }
  int page_count() const { return static_cast<int>(refs_.size()); }
  TracedQueue& free_list() { return free_; }

  // Write one token's keys and values. The caller makes sure a page is free if one is needed.
  void append(Request& request, const std::string& token) {
    const int position = static_cast<int>(request.tokens.size());
    const int block = position / page_size_;
    const int slot = position % page_size_;
    if (slot == 0) {
      const int page = take(request);
      request.blocks.push_back(page);
      blocks_.set(request.row, block, page);
    } else if (refs_[static_cast<std::size_t>(request.blocks[static_cast<std::size_t>(block)])] > 1) {
      const int shared = request.blocks[static_cast<std::size_t>(block)];
      const int page = take(request);
      for (int s = 0; s < slot; s++) {
        pages_.set_text(page, s, request.tokens[static_cast<std::size_t>(block * page_size_ + s)]);
      }
      t_->note("Copy on write: " + request.name + " is about to write into page " + std::to_string(shared) + ", which " +
               std::to_string(refs_[static_cast<std::size_t>(shared)] - 1) +
               " other request(s) also use, so it copies the page to page " + std::to_string(page) + " first");
      drop(request, shared);
      request.blocks[static_cast<std::size_t>(block)] = page;
      blocks_.set(request.row, block, page);
      blocks_.mark(request.row, block, "idle");
    }
    const int page = request.blocks[static_cast<std::size_t>(block)];
    request.tokens.push_back(token);
    pages_.set_text(page, slot, token);
  }

  // One more user for a page that holds the same tokens the request starts with.
  void share(Request& request, int page) {
    refs_[static_cast<std::size_t>(page)]++;
    users_[static_cast<std::size_t>(page)].push_back(request.name);
    show_users(page);
    request.blocks.push_back(page);
    const int block = static_cast<int>(request.blocks.size()) - 1;
    blocks_.set(request.row, block, page);
    blocks_.mark(request.row, block, "visited");
  }

  // Whether writing the request's next token needs a free page: a new one, or a private copy.
  bool needs_page(const Request& request) const {
    const int position = static_cast<int>(request.tokens.size());
    if (position % page_size_ == 0) return true;
    return refs_[static_cast<std::size_t>(request.blocks[static_cast<std::size_t>(position / page_size_)])] > 1;
  }

  // Give back every page of a request that finished or was evicted.
  void release(Request& request) {
    for (int block = 0; block < static_cast<int>(request.blocks.size()); block++) {
      drop(request, request.blocks[static_cast<std::size_t>(block)]);
      blocks_.clear(request.row, block);
      blocks_.mark(request.row, block, "idle");
    }
    request.blocks.clear();
    request.tokens.clear();
  }

 private:
  static std::vector<std::string> page_labels(int page_count) {
    std::vector<std::string> labels;
    for (int p = 0; p < page_count; p++) labels.push_back("page " + std::to_string(p));
    return labels;
  }

  static std::vector<std::string> page_columns(int page_size) {
    std::vector<std::string> columns;
    for (int s = 0; s < page_size; s++) columns.push_back(std::to_string(s + 1));
    columns.push_back("refs");
    columns.push_back("used by");
    return columns;
  }

  static std::vector<std::string> block_columns(int page_size, int max_pages) {
    std::vector<std::string> columns;
    for (int b = 0; b < max_pages; b++) {
      columns.push_back(std::to_string(b * page_size + 1) + "-" + std::to_string(b * page_size + page_size));
    }
    return columns;
  }

  // Show how many requests use a page, and which.
  void show_users(int page) {
    const int refs = refs_[static_cast<std::size_t>(page)];
    pages_.set(page, page_size_, refs);
    pages_.mark(page, page_size_, refs > 1 ? "visited" : "idle");
    const std::vector<std::string>& users = users_[static_cast<std::size_t>(page)];
    if (!users.empty()) {
      std::string text;
      for (std::size_t i = 0; i < users.size(); i++) text += (i > 0 ? "," : "") + users[i];
      pages_.set_text(page, page_size_ + 1, text);
    } else {
      pages_.clear(page, page_size_ + 1);
    }
  }

  // A page from the front of the free list, now used by `request` alone.
  int take(const Request& request) {
    const int page = free_.pop();
    refs_[static_cast<std::size_t>(page)] = 1;
    users_[static_cast<std::size_t>(page)] = {request.name};
    show_users(page);
    return page;
  }

  // The request stops using a page; a page nobody uses goes back on the free list, emptied.
  void drop(const Request& request, int page) {
    refs_[static_cast<std::size_t>(page)]--;
    std::vector<std::string>& users = users_[static_cast<std::size_t>(page)];
    users.erase(std::find(users.begin(), users.end(), request.name));
    if (refs_[static_cast<std::size_t>(page)] == 0) {
      for (int s = 0; s < page_size_; s++) pages_.clear(page, s);
      free_.push(page);
    }
    show_users(page);
  }

  Tracer* t_;
  int page_size_;
  TracedGrid pages_;
  TracedGrid blocks_;
  TracedQueue free_;
  std::vector<int> refs_;
  std::vector<std::vector<std::string>> users_;
};

// How many tokens two token lists start with in common.
int common_prefix(const Words& a, const Words& b) {
  std::size_t n = 0;
  while (n < a.size() && n < b.size() && a[n] == b[n]) n++;
  return static_cast<int>(n);
}

// What admitting a request takes: the running request it can share pages with (or null), how many of that
// request's pages it shares, and how many free pages it needs.
struct Plan {
  Request* donor;
  int shared;
  int needed;
};

// Admits waiting requests while there are pages for them, then lets every running request write one token.
class Server {
 public:
  Server(Tracer& t, PagedCache& cache, TracedPlot& chart, int max_length, std::vector<Request>& requests)
      : t_(&t), requests_(&requests), cache_(&cache), chart_(&chart), max_length_(max_length),
        waiting_(t.symbol_queue("waiting")) {}

  int peak_paged() const { return peak_paged_; }
  int peak_contiguous() const { return peak_contiguous_; }

  void serve() {
    bool finished_all = false;
    int step = 0;
    while (!finished_all) {
      t_->set("step", step);
      for (Request& request : *requests_) {
        if (request.arrive == step) waiting_.push(request.name);
      }
      admit();
      decode();
      measure(step);
      step++;
      finished_all = true;
      for (const Request& request : *requests_) {
        if (request.written < static_cast<int>(request.reply.size())) finished_all = false;
      }
    }
  }

 private:
  // The request with this name.
  Request& find(const std::string& name) {
    for (Request& request : *requests_) {
      if (request.name == name) return request;
    }
    throw std::runtime_error("no request named " + name);
  }

  // Everything the request's cache must hold: its prompt and the reply tokens written so far.
  static Words text_of(const Request& request) {
    Words text = request.prompt;
    text.insert(text.end(), request.reply.begin(), request.reply.begin() + request.written);
    return text;
  }

  // Only whole pages of a common prefix are shared, or a last page that holds nothing but common prefix.
  Plan plan(const Request& request) {
    const Words text = text_of(request);
    const int size = cache_->page_size();
    Plan p{nullptr, 0, 0};
    int common = 0;
    for (Request* other : running_) {
      const int n = common_prefix(text, other->tokens);
      int pages = n / size;
      if (n % size != 0 && n == static_cast<int>(other->tokens.size())) pages++;
      if (pages > p.shared) {
        p.donor = other;
        p.shared = pages;
        common = n;
      }
    }
    const int length = static_cast<int>(text.size());
    p.needed = (length + size - 1) / size - p.shared;
    // The shared last page will have to be copied before the rest of the prompt is written.
    if (p.shared > 0 && common % size != 0 && length > common) p.needed++;
    return p;
  }

  // Admit waiting requests in order while the free list holds the pages they need.
  void admit() {
    while (!waiting_.empty()) {
      Request& request = find(waiting_.front());
      const Plan p = plan(request);
      const int free = cache_->free_list().size();
      if (p.needed > free) {
        if (!request.told_to_wait) {
          t_->note(request.name + " waits: it needs " + std::to_string(p.needed) + " free page(s) and " +
                   std::to_string(free) + " are free");
          request.told_to_wait = true;
        }
        return;
      }
      request.told_to_wait = false;
      waiting_.pop();
      const Words text = text_of(request);
      for (int block = 0; block < p.shared; block++) cache_->share(request, p.donor->blocks[static_cast<std::size_t>(block)]);
      if (p.shared > 0) {
        const int start = std::min(p.shared * cache_->page_size(), static_cast<int>(p.donor->tokens.size()));
        request.tokens.assign(text.begin(), text.begin() + start);
        t_->note(request.name + " starts with the same " + std::to_string(start) + " tokens as " + p.donor->name +
                 ": it shares " + std::to_string(p.shared) + " page(s) instead of computing them again");
      }
      for (std::size_t i = request.tokens.size(); i < text.size(); i++) cache_->append(request, text[i]);
      running_.push_back(&request);
    }
  }

  // Free pages for `request` by evicting the request admitted last. Returns whether that was `request` itself.
  bool evict(const Request& request) {
    Request* victim = running_.back();
    running_.pop_back();
    t_->note("No page is free: " + victim->name + ", admitted last, is evicted; its pages are freed and it "
             "waits to be computed again");
    cache_->release(*victim);
    waiting_.push(victim->name);
    return victim == &request;
  }

  bool is_running(const Request* request) const {
    return std::find(running_.begin(), running_.end(), request) != running_.end();
  }

  // Every running request writes its next reply token; a request with its whole reply finishes.
  void decode() {
    const std::vector<Request*> order = running_;
    for (Request* request : order) {
      if (!is_running(request)) continue;  // evicted earlier in this step
      bool evicted = false;
      while (!evicted && cache_->needs_page(*request) && cache_->free_list().empty()) evicted = evict(*request);
      if (evicted) continue;
      cache_->append(*request, request->reply[static_cast<std::size_t>(request->written)]);
      request->written++;
      if (request->written == static_cast<int>(request->reply.size())) {
        const int length = static_cast<int>(request->tokens.size());
        const int pages = static_cast<int>(request->blocks.size());
        t_->note(request->name + " is done: " + std::to_string(length) + " tokens in " + std::to_string(pages) +
                 " page(s), " + std::to_string(pages * cache_->page_size() - length) +
                 " slot(s) unused. A contiguous reservation of " + std::to_string(max_length_) + " would leave " +
                 std::to_string(max_length_ - length) + " unused");
        running_.erase(std::find(running_.begin(), running_.end(), request));
        cache_->release(*request);
      }
    }
  }

  void measure(int step) {
    int tokens = 0;
    for (const Request* request : running_) tokens += static_cast<int>(request->tokens.size());
    const int paged = (cache_->page_count() - cache_->free_list().size()) * cache_->page_size();
    const int contiguous = static_cast<int>(running_.size()) * max_length_;
    chart_->add("tokens", step, tokens);
    chart_->add("paged", step, paged);
    chart_->add("contiguous", step, contiguous);
    peak_paged_ = std::max(peak_paged_, paged);
    peak_contiguous_ = std::max(peak_contiguous_, contiguous);
  }

  Tracer* t_;
  std::vector<Request>* requests_;
  PagedCache* cache_;
  TracedPlot* chart_;
  int max_length_;
  TracedSymbolQueue waiting_;
  std::vector<Request*> running_;  // in the order they were admitted
  int peak_paged_ = 0;
  int peak_contiguous_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Shared page");
  const int page_size = static_cast<int>(input["page_size"].as_int());
  const int page_count = static_cast<int>(input["pages"].as_int());
  const int max_length = static_cast<int>(input["max_length"].as_int());
  const Json& specs = input["requests"];
  std::vector<std::string> names;
  std::vector<Request> requests;
  for (int i = 0; i < static_cast<int>(specs.size()); i++) {
    Request request;
    request.name = specs[i]["name"].as_string();
    request.arrive = static_cast<int>(specs[i]["arrive"].as_int());
    request.prompt = words_of(specs[i]["prompt"].as_string());
    request.reply = words_of(specs[i]["reply"].as_string());
    request.row = i;
    names.push_back(request.name);
    requests.push_back(request);
  }
  const int max_pages = (max_length + page_size - 1) / page_size;
  PagedCache cache(t, page_count, page_size, names, max_pages);
  PlotOptions options;
  options.steps = {"tokens", "paged", "contiguous"};
  TracedPlot chart = t.plot("memory", {"tokens", "paged", "contiguous"}, "step", "slots", options);
  chart.reference("pool", page_count * page_size);
  Server server(t, cache, chart, max_length, requests);
  server.serve();
  t.note("At the peak, pages held " + std::to_string(server.peak_paged()) + " slots; contiguous reservations of " +
         std::to_string(max_length) + " would have needed " + std::to_string(server.peak_contiguous()) + " of the " +
         std::to_string(page_count * page_size) + " slots in the pool");
}

ALGOVIZ_TOPIC("language-models/paged-kv-cache", run)

}  // namespace
