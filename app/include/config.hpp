#pragma once
#include <string>
#include <unordered_map>
namespace mrzh {
class Config {
 public:
  explicit Config(const std::string& path);
  std::string get(const std::string& section, const std::string& key, const std::string& fallback="") const;
  int get_int(const std::string& section, const std::string& key, int fallback) const;
  float get_float(const std::string& section, const std::string& key, float fallback) const;
  bool get_bool(const std::string& section, const std::string& key, bool fallback) const;
 private:
  std::unordered_map<std::string,std::string> values_;
};
}
