// A minimal JSON value, parser and writer. Enough for trace events and topic inputs.
#pragma once

#include <charconv>
#include <concepts>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace algoviz {

class Json {
 public:
  using Array = std::vector<Json>;
  using Object = std::vector<std::pair<std::string, Json>>;  // keeps insertion order

  Json() : v_(nullptr) {}
  Json(std::nullptr_t) : v_(nullptr) {}
  Json(bool b) : v_(b) {}
  template <std::integral T>
    requires(!std::same_as<T, bool>)
  Json(T i) : v_(static_cast<std::int64_t>(i)) {}
  template <std::floating_point T>
  Json(T d) : v_(static_cast<double>(d)) {}
  Json(const char* s) : v_(std::string(s)) {}
  Json(std::string_view s) : v_(std::string(s)) {}
  Json(std::string s) : v_(std::move(s)) {}
  Json(Array a) : v_(std::move(a)) {}
  Json(Object o) : v_(std::move(o)) {}
  template <typename T>
    requires std::constructible_from<Json, T>
  Json(const std::vector<T>& items) : v_(Array(items.begin(), items.end())) {}

  bool is_null() const { return std::holds_alternative<std::nullptr_t>(v_); }
  bool is_number() const { return is<std::int64_t>() || is<double>(); }
  bool is_array() const { return is<Array>(); }
  bool is_object() const { return is<Object>(); }

  bool as_bool() const { return get<bool>("a boolean"); }
  std::int64_t as_int() const {
    if (is<double>()) return static_cast<std::int64_t>(std::get<double>(v_));
    return get<std::int64_t>("an integer");
  }
  double as_double() const {
    if (is<std::int64_t>()) return static_cast<double>(std::get<std::int64_t>(v_));
    return get<double>("a number");
  }
  const std::string& as_string() const { return get<std::string>("a string"); }
  const Array& as_array() const { return get<Array>("an array"); }
  const Object& as_object() const { return get<Object>("an object"); }

  std::size_t size() const { return is<Object>() ? as_object().size() : as_array().size(); }
  const Json& operator[](std::size_t i) const { return as_array().at(i); }
  const Json& operator[](int i) const { return as_array().at(static_cast<std::size_t>(i)); }

  // Member of an object; a null value if the key is absent.
  const Json& operator[](std::string_view key) const {
    static const Json null;
    for (const auto& [k, v] : as_object())
      if (k == key) return v;
    return null;
  }
  const Json& operator[](const char* key) const { return (*this)[std::string_view(key)]; }
  bool contains(std::string_view key) const { return !(*this)[key].is_null(); }

  std::vector<int> as_int_vector() const {
    std::vector<int> out;
    for (const Json& item : as_array()) out.push_back(static_cast<int>(item.as_int()));
    return out;
  }

  std::string dump() const {
    std::string out;
    write(out);
    return out;
  }

  static Json parse(std::string_view text) {
    Parser p{text, 0};
    Json value = p.value();
    p.skip_space();
    if (p.pos != text.size()) p.fail("unexpected trailing text");
    return value;
  }

 private:
  std::variant<std::nullptr_t, bool, std::int64_t, double, std::string, Array, Object> v_;

  template <typename T>
  bool is() const { return std::holds_alternative<T>(v_); }
  template <typename T>
  const T& get(const char* what) const {
    if (!is<T>()) throw std::runtime_error(std::string("JSON value is not ") + what);
    return std::get<T>(v_);
  }

  static void write_string(std::string& out, std::string_view s) {
    out += '"';
    for (unsigned char c : s) {
      switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
          if (c < 0x20) {
            static const char* hex = "0123456789abcdef";
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 15];
          } else {
            out += static_cast<char>(c);
          }
      }
    }
    out += '"';
  }

  void write(std::string& out) const {
    if (is_null()) {
      out += "null";
    } else if (is<bool>()) {
      out += std::get<bool>(v_) ? "true" : "false";
    } else if (is<std::int64_t>()) {
      out += std::to_string(std::get<std::int64_t>(v_));
    } else if (is<double>()) {
      char buf[32];
      auto end = std::to_chars(buf, buf + sizeof buf, std::get<double>(v_)).ptr;  // shortest round-trip
      out.append(buf, end);
    } else if (is<std::string>()) {
      write_string(out, std::get<std::string>(v_));
    } else if (is<Array>()) {
      out += '[';
      bool first = true;
      for (const Json& item : std::get<Array>(v_)) {
        if (!first) out += ',';
        first = false;
        item.write(out);
      }
      out += ']';
    } else {
      out += '{';
      bool first = true;
      for (const auto& [key, value] : std::get<Object>(v_)) {
        if (!first) out += ',';
        first = false;
        write_string(out, key);
        out += ':';
        value.write(out);
      }
      out += '}';
    }
  }

  struct Parser {
    std::string_view text;
    std::size_t pos;

    [[noreturn]] void fail(const char* why) const {
      throw std::runtime_error(std::string("JSON parse error at offset ") + std::to_string(pos) + ": " + why);
    }
    void skip_space() {
      while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\n' || text[pos] == '\t' || text[pos] == '\r')) ++pos;
    }
    char peek() {
      skip_space();
      if (pos >= text.size()) fail("unexpected end");
      return text[pos];
    }
    bool take(char c) {
      if (peek() != c) return false;
      ++pos;
      return true;
    }
    void expect(std::string_view word) {
      if (text.substr(pos, word.size()) != word) fail("unexpected token");
      pos += word.size();
    }

    Json value() {
      char c = peek();
      if (c == '{') return object();
      if (c == '[') return array();
      if (c == '"') return Json(string());
      if (c == 't') { expect("true"); return Json(true); }
      if (c == 'f') { expect("false"); return Json(false); }
      if (c == 'n') { expect("null"); return Json(nullptr); }
      return number();
    }

    Json object() {
      Object members;
      ++pos;
      if (take('}')) return Json(std::move(members));
      do {
        if (peek() != '"') fail("expected a key");
        std::string key = string();
        if (!take(':')) fail("expected ':'");
        members.emplace_back(std::move(key), value());
      } while (take(','));
      if (!take('}')) fail("expected '}'");
      return Json(std::move(members));
    }

    Json array() {
      Array items;
      ++pos;
      if (take(']')) return Json(std::move(items));
      do {
        items.push_back(value());
      } while (take(','));
      if (!take(']')) fail("expected ']'");
      return Json(std::move(items));
    }

    std::string string() {
      std::string out;
      ++pos;
      while (true) {
        if (pos >= text.size()) fail("unterminated string");
        char c = text[pos++];
        if (c == '"') return out;
        if (c != '\\') { out += c; continue; }
        if (pos >= text.size()) fail("unterminated escape");
        char e = text[pos++];
        switch (e) {
          case 'n': out += '\n'; break;
          case 't': out += '\t'; break;
          case 'r': out += '\r'; break;
          case 'b': out += '\b'; break;
          case 'f': out += '\f'; break;
          case 'u': {
            unsigned code = 0;
            auto r = std::from_chars(text.data() + pos, text.data() + pos + 4, code, 16);
            if (r.ptr != text.data() + pos + 4) fail("bad \\u escape");
            pos += 4;
            if (code < 0x80) {
              out += static_cast<char>(code);
            } else if (code < 0x800) {
              out += static_cast<char>(0xC0 | (code >> 6));
              out += static_cast<char>(0x80 | (code & 0x3F));
            } else {
              out += static_cast<char>(0xE0 | (code >> 12));
              out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
              out += static_cast<char>(0x80 | (code & 0x3F));
            }
            break;
          }
          default: out += e;  // \" \\ \/
        }
      }
    }

    Json number() {
      std::size_t start = pos;
      bool integral = true;
      while (pos < text.size()) {
        char c = text[pos];
        if (c == '.' || c == 'e' || c == 'E') integral = false;
        else if (!(c == '-' || c == '+' || (c >= '0' && c <= '9'))) break;
        ++pos;
      }
      const char* first = text.data() + start;
      const char* last = text.data() + pos;
      if (first == last) fail("unexpected character");
      if (integral) {
        std::int64_t i = 0;
        if (std::from_chars(first, last, i).ptr == last) return Json(i);
      }
      double d = 0;
      if (std::from_chars(first, last, d).ptr != last) fail("bad number");
      return Json(d);
    }
  };
};

}  // namespace algoviz
