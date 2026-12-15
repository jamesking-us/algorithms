// Tool search: an agent with a large catalogue of tools can put every tool definition in the
// context up front, or keep only a small search tool there, search the catalogue with the words of
// the task, and load the definitions of the best matches alone.
//
// No language model runs here. The task's own wording is used as the search query, where a real
// agent would write the query itself, and each task names the tool it needs so the result can be
// checked. The token counts are illustrative.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Tool {
  std::string name;
  std::string description;
  int tokens = 0;
};

struct Task {
  std::string query;
  std::string needs;
};

struct Totals {
  int up_front = 0;  // context tokens spent on tool definitions with every tool loaded
  int search = 0;    // the same with tool search
  int served = 0;    // tasks that got the tool they need
};

bool contains(const std::vector<std::string>& words, const std::string& word) {
  return std::find(words.begin(), words.end(), word) != words.end();
}

// The distinct words of a text in order of first appearance, without the ignored ones.
std::vector<std::string> terms(const std::string& text, const std::vector<std::string>& ignore) {
  std::vector<std::string> found;
  std::string word;
  for (std::size_t i = 0; i <= text.size(); i++) {
    if (i < text.size() && text[i] != ' ' && text[i] != '_') {
      word += text[i];
      continue;
    }
    if (!word.empty() && !contains(ignore, word) && !contains(found, word)) {
      found.push_back(word);
    }
    word.clear();
  }
  return found;
}

// The query's words that also appear in the tool's name or description.
std::vector<std::string> shared_terms(const std::vector<std::string>& query, const std::vector<std::string>& tool) {
  std::vector<std::string> shared;
  for (const std::string& word : query) {
    if (contains(tool, word)) shared.push_back(word);
  }
  return shared;
}

// The `top_k` tools with the highest scores above zero, earlier tool first among equals.
std::vector<int> best_matches(const std::vector<int>& scores, int top_k) {
  std::vector<int> order;
  for (int tool = 0; tool < static_cast<int>(scores.size()); tool++) {
    std::size_t at = order.size();
    while (at > 0 && scores[static_cast<std::size_t>(order[at - 1])] < scores[static_cast<std::size_t>(tool)]) {
      at--;
    }
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(at), tool);
  }
  std::vector<int> best;
  for (std::size_t k = 0; k < order.size() && static_cast<int>(k) < top_k; k++) {
    if (scores[static_cast<std::size_t>(order[k])] > 0) best.push_back(order[k]);
  }
  return best;
}

// Serve every task both ways.
Totals compare(const std::vector<Tool>& tools, const std::vector<Task>& tasks, const std::vector<std::string>& ignore,
               int top_k, int search_tool, Tracer& t) {
  std::vector<std::string> names;
  for (const Tool& tool : tools) names.push_back(tool.name);
  std::vector<std::string> numbers;
  for (std::size_t k = 0; k < tasks.size(); k++) numbers.push_back("task " + std::to_string(k + 1));
  std::vector<std::string> columns = {"tokens"};
  columns.insert(columns.end(), numbers.begin(), numbers.end());
  TracedGrid catalogue = t.table("catalogue", names, columns);
  TracedGrid spent = t.table("context tokens", {"all tools up front", "tool search"}, numbers);
  TracedPlot chart = t.plot("tokens per task", {"all tools up front", "tool search"}, "task", "context tokens");
  int up_front = 0;
  for (int k = 0; k < static_cast<int>(tools.size()); k++) {
    catalogue.set(k, 0, tools[static_cast<std::size_t>(k)].tokens);
    up_front += tools[static_cast<std::size_t>(k)].tokens;
  }
  t.set("all definitions", up_front);

  Totals totals;
  for (int c = 0; c < static_cast<int>(tasks.size()); c++) {
    const Task& task = tasks[static_cast<std::size_t>(c)];
    t.set("task", task.query);
    std::vector<std::string> query = terms(task.query, ignore);
    std::vector<int> scores;
    for (int k = 0; k < static_cast<int>(tools.size()); k++) {
      const Tool& tool = tools[static_cast<std::size_t>(k)];
      t.set("tool", tool.name + ": " + tool.description);
      std::vector<std::string> shared = shared_terms(query, terms(tool.name + " " + tool.description, ignore));
      std::string words = "none";
      for (std::size_t w = 0; w < shared.size(); w++) {
        words = w == 0 ? shared[w] : words + " " + shared[w];
      }
      t.set("shared words", words);
      int score = static_cast<int>(shared.size());
      scores.push_back(score);
      catalogue.set(k, c + 1, score);
    }

    std::vector<int> loaded = best_matches(scores, top_k);
    int needed = static_cast<int>(std::find(names.begin(), names.end(), task.needs) - names.begin());
    int cost = search_tool;
    for (int k : loaded) {
      cost += tools[static_cast<std::size_t>(k)].tokens;
      catalogue.mark(k, c + 1, k == needed ? "target" : "done");
    }
    if (std::find(loaded.begin(), loaded.end(), needed) != loaded.end()) {
      totals.served++;
    } else {
      catalogue.mark(needed, c + 1, "rejected");
      if (!loaded.empty()) {
        t.note("Task " + std::to_string(c + 1) + " needs " + task.needs +
               ", but other tools share more words with the task: the wrong definitions are loaded");
      } else {
        t.note("Task " + std::to_string(c + 1) + " needs " + task.needs +
               ", but its description shares no word with the task: nothing is loaded");
      }
    }
    spent.set(0, c, up_front);
    spent.set(1, c, cost);
    chart.add("all tools up front", c + 1, up_front);
    chart.add("tool search", c + 1, cost);
    totals.up_front += up_front;
    totals.search += cost;
  }
  t.set("tool", Json());
  t.set("shared words", Json());
  t.set("tokens up front", totals.up_front);
  t.set("tokens with search", totals.search);
  t.set("right tool loaded", std::to_string(totals.served) + " of " + std::to_string(tasks.size()) + " tasks");
  return totals;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Right tool, loaded");
  t.legend("done", "Loaded");
  t.legend("rejected", "Right tool, missed");
  std::vector<Tool> tools;
  for (const Json& item : input["tools"].as_array()) {
    tools.push_back({item["name"].as_string(), item["description"].as_string(), static_cast<int>(item["tokens"].as_int())});
  }
  std::vector<Task> tasks;
  for (const Json& item : input["tasks"].as_array()) {
    tasks.push_back({item["query"].as_string(), item["needs"].as_string()});
  }
  std::vector<std::string> ignore;
  for (const Json& word : input["ignore"].as_array()) {
    ignore.push_back(word.as_string());
  }
  compare(tools, tasks, ignore, static_cast<int>(input["top_k"].as_int()),
          static_cast<int>(input["search_tool_tokens"].as_int()), t);
}

ALGOVIZ_TOPIC("agents/tool-search", run)

}  // namespace
