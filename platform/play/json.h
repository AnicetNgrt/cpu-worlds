// Reads JSON. Just enough for the files in this folder.
#pragma once
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
namespace play {
struct Json {
  enum { NOTHING, NUMBER, TEXT, LIST, OBJECT } type = NOTHING;
  double number = 0; std::string text; std::vector<std::pair<std::string, Json>> items;  // a list has empty names
  const Json* find(const std::string& k) const { for (auto& [n, v] : items) if (n == k) return &v; return nullptr; }
  const Json& operator[](const std::string& k) const { if (auto j = find(k)) return *j; throw std::runtime_error("missing \"" + k + "\""); }
  double num(const std::string& k) const { auto& j = (*this)[k]; if (j.type != NUMBER) throw std::runtime_error("\"" + k + "\" must be a number"); return j.number; }
  double num(const std::string& k, double other) const { return find(k) ? num(k) : other; }
  static Json file(const std::string& path) {
    std::ifstream f(path); if (!f) throw std::runtime_error("cannot open " + path);
    std::stringstream s; s << f.rdbuf(); std::string t = s.str(); const char* p = t.c_str();
    try { Json j = value(p); space(p); if (*p) throw std::runtime_error("text after the end"); return j; }
    catch (std::exception& e) { throw std::runtime_error(path + ": " + e.what() + " near character " + std::to_string(p - t.c_str())); }
  }
 private:
  static void space(const char*& p) { while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') p++; }
  static std::string quoted(const char*& p) {
    std::string s; if (*p++ != '"') throw std::runtime_error("expected \"");
    for (; *p != '"'; p++) { if (!*p) throw std::runtime_error("open text"); if (*p == '\\' && !*++p) break; s += *p; }
    p++; return s;
  }
  static Json value(const char*& p) {
    space(p); Json j;
    if (*p == '"') { j.type = TEXT; j.text = quoted(p); return j; }
    if (*p == '{' || *p == '[') {
      bool object = *p++ == '{'; char end = object ? '}' : ']'; j.type = object ? OBJECT : LIST; space(p);
      while (*p != end) {
        std::string name; if (object) { space(p); name = quoted(p); space(p); if (*p++ != ':') throw std::runtime_error("expected :"); }
        j.items.emplace_back(name, value(p)); space(p);
        if (*p == ',') p++; else if (*p != end) throw std::runtime_error("expected , or the end");
      }
      p++; return j;
    }
    char* e; j.number = std::strtod(p, &e); if (e == p) throw std::runtime_error("not a value"); p = e; j.type = NUMBER; return j;
  }
};
}  // namespace play
