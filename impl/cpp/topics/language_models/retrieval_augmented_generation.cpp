// Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
// a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
// a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int OVERLAP = 0, RANK = 1, TOKENS = 2, PROMPT = 3;
const int PIECE_TOKENS = 0, TOTAL = 1;
const int SOURCE = 0, CORRECT = 1;
const std::vector<std::string> STOPWORDS = {"a",  "an", "the", "is",  "are", "do",  "does", "i",    "my",  "you", "your", "to",
                                            "of", "in", "on",  "for", "and", "how", "what", "when", "can", "it",  "be",   "get"};
const std::string NO_ANSWER = "I do not know.";

bool has(const std::vector<std::string>& list, const std::string& word) {
  return std::find(list.begin(), list.end(), word) != list.end();
}

bool has(const std::vector<int>& list, int item) { return std::find(list.begin(), list.end(), item) != list.end(); }

// The words of a text in lower case, with punctuation taken off.
std::vector<std::string> words(const std::string& text) {
  std::vector<std::string> found;
  std::string word;
  for (char ch : text) {
    if (ch >= 'A' && ch <= 'Z') {
      word += static_cast<char>(ch + 32);
    } else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
      word += ch;
    } else if (ch == ' ' && !word.empty()) {
      found.push_back(word);
      word.clear();
    }
  }
  if (!word.empty()) found.push_back(word);
  return found;
}

// How many whitespace-separated words the text has.
int token_count(const std::string& text) {
  int count = 0;
  bool inside = false;
  for (char ch : text) {
    if (ch != ' ' && !inside) count++;
    inside = ch != ' ';
  }
  return count;
}

// One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark.
std::vector<std::string> split_into_chunks(const std::vector<std::string>& documents) {
  std::vector<std::string> chunks;
  for (const std::string& document : documents) {
    std::string sentence;
    for (char ch : document) {
      if (ch == ' ' && sentence.empty()) continue;
      sentence += ch;
      if (ch == '.' || ch == '?' || ch == '!') {
        chunks.push_back(sentence);
        sentence.clear();
      }
    }
    if (!sentence.empty()) chunks.push_back(sentence);
  }
  return chunks;
}

// How many different words of the question, stopwords aside, occur in the text.
int overlap(const std::vector<std::string>& question, const std::string& text) {
  const std::vector<std::string> text_words = words(text);
  std::vector<std::string> counted;
  for (const std::string& word : question) {
    if (!has(STOPWORDS, word) && !has(counted, word) && has(text_words, word)) counted.push_back(word);
  }
  return static_cast<int>(counted.size());
}

// Do the words of the phrase occur in the text, in a row?
bool contains(const std::string& text, const std::string& phrase) {
  const std::vector<std::string> haystack = words(text);
  const std::vector<std::string> needle = words(phrase);
  if (needle.empty()) return false;
  for (std::size_t start = 0; start + needle.size() <= haystack.size(); start++) {
    if (std::equal(needle.begin(), needle.end(), haystack.begin() + static_cast<std::ptrdiff_t>(start))) return true;
  }
  return false;
}

// The k chunks that share most words with the question, best first. Chunks that share none are left out.
std::vector<int> retrieve(TracedGrid& table, const std::vector<std::string>& question, const std::vector<std::string>& chunks, int k) {
  std::vector<int> scores;
  std::vector<int> ranked;
  for (int c = 0; c < static_cast<int>(chunks.size()); c++) {
    scores.push_back(overlap(question, chunks[c]));
    table.set(c, OVERLAP, scores[c]);
    if (scores[c] == 0) continue;
    int place = static_cast<int>(ranked.size());
    while (place > 0 && scores[c] > scores[ranked[place - 1]]) place--;
    if (place < k) {
      ranked.insert(ranked.begin() + place, c);
      if (static_cast<int>(ranked.size()) > k) ranked.pop_back();
    }
  }
  for (int position = 0; position < static_cast<int>(ranked.size()); position++) {
    table.set(ranked[position], RANK, position + 1);
    table.mark(ranked[position], RANK, "frontier");
  }
  return ranked;
}

// Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.
//
// The instructions and the question always go in, so their tokens are set aside first. A chunk
// goes in whole or not at all. Returns the chunks that went in.
std::vector<int> assemble(Tracer& t, TracedGrid& table, TracedGrid& prompt, const std::string& instructions,
                          const std::string& question, const std::vector<std::string>& chunks, const std::vector<int>& ranked,
                          int budget) {
  int used = token_count(instructions);
  int row = prompt.add_row("instructions");
  prompt.set(row, PIECE_TOKENS, used);
  prompt.set(row, TOTAL, used);
  int room = budget - used - token_count(question);
  t.set("room for chunks", room);
  std::vector<int> included;
  for (int c : ranked) {
    const int cost = token_count(chunks[c]);
    table.set(c, TOKENS, cost);
    if (cost > room) {
      table.set_text(c, PROMPT, "out");
      table.mark(c, PROMPT, "rejected");
      continue;
    }
    room -= cost;
    used += cost;
    included.push_back(c);
    table.set_text(c, PROMPT, "in");
    table.mark(c, PROMPT, "done");
    row = prompt.add_row("C" + std::to_string(c + 1));
    prompt.set(row, PIECE_TOKENS, cost);
    prompt.set(row, TOTAL, used);
    t.set("room for chunks", room);
  }
  used += token_count(question);
  row = prompt.add_row("question");
  prompt.set(row, PIECE_TOKENS, token_count(question));
  prompt.set(row, TOTAL, used);
  return included;
}

// The stand-in for a language model. It knows nothing of its own: it picks the context sentence
// that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any.
int scripted_model(const std::vector<std::string>& context, const std::string& question) {
  const std::vector<std::string> asked = words(question);
  int best = -1;
  int best_score = 0;
  for (int i = 0; i < static_cast<int>(context.size()); i++) {
    const int score = overlap(asked, context[i]);
    if (score > best_score) {
      best = i;
      best_score = score;
    }
  }
  return best;
}

void run(const Json& input, Tracer& t) {
  const std::string question = input["question"].as_string();
  const std::string expected = input["expected"].as_string();
  std::vector<std::string> documents;
  for (const Json& document : input["documents"].as_array()) documents.push_back(document.as_string());
  const std::vector<std::string> chunks = split_into_chunks(documents);
  const int count = static_cast<int>(chunks.size());
  t.legend("target", "Holds the answer");
  t.legend("frontier", "Retrieved");
  t.legend("done", "In the prompt");
  t.legend("rejected", "Left out: no room");
  t.legend("path", "Copied as the reply");
  std::vector<std::string> rows;
  for (int c = 0; c < count; c++) rows.push_back("C" + std::to_string(c + 1) + ": " + chunks[c]);
  TracedGrid table = t.table("chunks", rows, {"overlap", "rank", "tokens", "prompt"});
  TracedGrid prompt = t.table("prompt", {}, {"tokens", "total"});
  const int k = static_cast<int>(input["k"].as_int());
  const int budget = static_cast<int>(input["budget"].as_int());
  t.set("question", question);
  t.set("k", k);
  t.set("token budget", budget);

  // Only the checker knows where the answer is; retrieval and the stand-in do not.
  int needed = -1;
  for (int c = 0; c < count; c++) {
    if (needed < 0 && contains(chunks[c], expected)) {
      needed = c;
      table.mark(c, OVERLAP, "target");
    }
  }

  const std::vector<int> ranked = retrieve(table, words(question), chunks, k);
  const std::vector<int> included =
      assemble(t, table, prompt, input["instructions"].as_string(), question, chunks, ranked, budget);

  std::vector<std::string> context;
  for (int c : included) context.push_back(chunks[c]);
  const int choice = scripted_model(context, question);
  const std::string reply = choice < 0 ? NO_ANSWER : chunks[included[choice]];
  TracedGrid answer = t.table("reply", {}, {"source", "correct"});
  const int row = answer.add_row(reply);
  if (choice >= 0) {
    answer.set_text(row, SOURCE, "C" + std::to_string(included[choice] + 1));
    table.mark(included[choice], PROMPT, "path");
  } else {
    answer.set_text(row, SOURCE, "-");
  }
  const bool correct = choice >= 0 && contains(reply, expected);
  answer.set_text(row, CORRECT, correct ? "yes" : "no");
  if (correct) answer.mark(row, CORRECT, "target");

  const std::string name = "C" + std::to_string(needed + 1);
  if (correct) {
    t.note("Grounded: the reply is copied from C" + std::to_string(included[choice] + 1) +
           ", which is in the prompt and holds the fact");
  } else if (needed < 0) {
    t.note("No chunk of the corpus holds the fact, so nothing retrieved could ground the reply");
  } else if (!has(ranked, needed)) {
    t.note(name + " holds the fact but was not retrieved, so the reply has nothing to ground it");
  } else if (!has(included, needed)) {
    t.note(name + " was retrieved but did not fit the token budget, so the reply has nothing to ground it");
  } else {
    t.note(name + " was in the prompt, but the stand-in copied another sentence that matches the question at least as well");
  }
}

ALGOVIZ_TOPIC("language-models/retrieval-augmented-generation", run)

}  // namespace
