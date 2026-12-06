#include "config.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <stdexcept>
namespace mrzh {
namespace {
std::string trim(std::string value) {
  const auto first=std::find_if_not(value.begin(),value.end(),[](unsigned char c){return std::isspace(c);});
  const auto last=std::find_if_not(value.rbegin(),value.rend(),[](unsigned char c){return std::isspace(c);}).base();
  return first<last ? std::string(first,last) : std::string{};
}}
Config::Config(const std::string& path) {
  std::ifstream input(path); if(!input) throw std::runtime_error("cannot open config: "+path);
  std::string section,line;
  while(std::getline(input,line)){
    line=trim(line); if(line.empty()||line[0]=='#'||line[0]==';') continue;
    if(line.front()=='['&&line.back()==']'){section=trim(line.substr(1,line.size()-2));continue;}
    const auto separator=line.find('='); if(separator==std::string::npos) continue;
    values_[section+"."+trim(line.substr(0,separator))]=trim(line.substr(separator+1));
  }
}
std::string Config::get(const std::string& section,const std::string& key,const std::string& fallback) const { const auto it=values_.find(section+"."+key); return it==values_.end()?fallback:it->second; }
int Config::get_int(const std::string& s,const std::string& k,int fallback) const { const auto v=get(s,k); return v.empty()?fallback:std::stoi(v); }
float Config::get_float(const std::string& s,const std::string& k,float fallback) const { const auto v=get(s,k); return v.empty()?fallback:std::stof(v); }
bool Config::get_bool(const std::string& s,const std::string& k,bool fallback) const { auto v=get(s,k); if(v.empty()) return fallback; std::transform(v.begin(),v.end(),v.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));}); return v=="true"||v=="1"||v=="yes"||v=="on"; }
void Config::set(const std::string& section,const std::string& key,const std::string& value){values_[section+"."+key]=value;}
void Config::save(const std::string& path) const {
  std::ofstream output(path); if(!output) throw std::runtime_error("cannot save config: "+path);
  std::string active_section;
  for(const auto& [compound,value]:values_){
    const auto separator=compound.find('.'); const std::string section=compound.substr(0,separator),key=compound.substr(separator+1);
    if(section!=active_section){if(!active_section.empty())output<<'\n';output<<'['<<section<<"]\n";active_section=section;}
    output<<key<<" = "<<value<<'\n';
  }
}
}
