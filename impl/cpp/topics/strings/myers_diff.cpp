// Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
// step right deletes a character of a, a step down inserts a character of b, and a diagonal step
// keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
// every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
// then it walks back through the saved rounds to list the edits.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One step of an edit script: "keep", "delete" or "insert", and the character.
struct Step {
  std::string action;
  char c;
};

// Explore until the corner is reached. Return, for every D tried, the furthest x on each diagonal
// after that round: entry k + offset is diagonal k, where k = x - y.
std::vector<std::vector<int>> shortest_edit(const std::string& a, const std::string& b, TracedGrid& graph,
                                            TracedGrid& furthest, Tracer& t) {
  int n = static_cast<int>(a.size());
  int m = static_cast<int>(b.size());
  int offset = n + m + 1;
  std::vector<int> v(static_cast<std::size_t>(2 * offset + 1), 0);  // v[k + offset]: the furthest x reached on diagonal k
  std::vector<std::vector<int>> history;
  for (int d = 0; d <= n + m; d++) {
    t.set("edits", d);
    for (int k = -d; k <= d; k += 2) {
      // Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
      // whichever gets further.
      int x;
      if (k == -d || (k != d && v[static_cast<std::size_t>(k - 1 + offset)] < v[static_cast<std::size_t>(k + 1 + offset)])) {
        x = v[static_cast<std::size_t>(k + 1 + offset)];  // down: insert b[y - 1]
      } else {
        x = v[static_cast<std::size_t>(k - 1 + offset)] + 1;  // right: delete a[x - 1]
      }
      int y = x - k;
      bool inside = x <= n && y <= m;  // the loop also visits points past the edges, which are not drawn
      if (inside) {
        graph.set(y, x, d);
      }
      while (x < n && y < m && a[static_cast<std::size_t>(x)] == b[static_cast<std::size_t>(y)]) {
        x++;  // a snake: matching characters cost nothing
        y++;
        graph.set(y, x, d);
        graph.mark(y, x, "visited");
      }
      v[static_cast<std::size_t>(k + offset)] = x;
      if (-m <= k && k <= n) {
        furthest.set(0, k + m, x);
      }
      if (x >= n && y >= m) {
        history.push_back(v);
        return history;
      }
    }
    history.push_back(v);
  }
  return history;
}

// Follow the saved rounds from the corner back to the start. Return the edit script in order.
std::vector<Step> walk_back(const std::string& a, const std::string& b, const std::vector<std::vector<int>>& history,
                            TracedGrid& graph) {
  int n = static_cast<int>(a.size());
  int m = static_cast<int>(b.size());
  int offset = n + m + 1;
  std::vector<Step> script;
  int x = n;
  int y = m;
  for (int d = static_cast<int>(history.size()) - 1; d > 0; d--) {
    const std::vector<int>& v = history[static_cast<std::size_t>(d - 1)];
    int k = x - y;
    int previous_k;
    if (k == -d || (k != d && v[static_cast<std::size_t>(k - 1 + offset)] < v[static_cast<std::size_t>(k + 1 + offset)])) {
      previous_k = k + 1;
    } else {
      previous_k = k - 1;
    }
    int previous_x = v[static_cast<std::size_t>(previous_k + offset)];
    int previous_y = previous_x - previous_k;
    while (x > previous_x && y > previous_y) {
      graph.mark(y, x, "path");
      x--;
      y--;
      script.push_back({"keep", a[static_cast<std::size_t>(x)]});
    }
    graph.mark(y, x, "path");
    if (x == previous_x) {
      script.push_back({"insert", b[static_cast<std::size_t>(previous_y)]});
    } else {
      script.push_back({"delete", a[static_cast<std::size_t>(previous_x)]});
    }
    x = previous_x;
    y = previous_y;
  }
  while (x > 0) {  // the snake of round 0 runs back to the start
    graph.mark(y, x, "path");
    x--;
    y--;
    script.push_back({"keep", a[static_cast<std::size_t>(x)]});
  }
  graph.mark(0, 0, "path");
  std::reverse(script.begin(), script.end());
  return script;
}

// One label per row or column: an empty one for the start, then each character.
std::vector<std::string> labels(const std::string& s) {
  std::vector<std::string> out = {""};
  for (char ch : s) {
    out.push_back(std::string(1, ch));
  }
  return out;
}

// The shortest edit script from a to b.
std::vector<Step> diff(const std::string& a, const std::string& b, Tracer& t) {
  TracedGrid graph = t.table("edit graph", labels(b), labels(a));
  std::vector<std::string> diagonals;
  for (int k = -static_cast<int>(b.size()); k <= static_cast<int>(a.size()); k++) {
    diagonals.push_back(std::to_string(k));
  }
  TracedGrid furthest = t.table("furthest x", {"x"}, diagonals);
  TracedText out = t.text("diff", "");
  std::vector<std::vector<int>> history = shortest_edit(a, b, graph, furthest, t);
  std::vector<Step> script = walk_back(a, b, history, graph);
  for (const Step& step : script) {
    int at = out.size();
    if (step.action == "keep") {
      out.append(std::string(" ") + step.c);
    } else if (step.action == "delete") {
      out.append(std::string("-") + step.c);
      out.mark(at, "rejected");
      out.mark(at + 1, "rejected");
    } else {
      out.append(std::string("+") + step.c);
      out.mark(at, "done");
      out.mark(at + 1, "done");
    }
  }
  return script;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Snake");
  t.legend("path", "Shortest edit path");
  t.legend("rejected", "Deleted");
  t.legend("done", "Inserted");
  diff(input["a"].as_string(), input["b"].as_string(), t);
}

ALGOVIZ_TOPIC("strings/myers-diff", run)

}  // namespace
