#pragma once
#include <map>
#include <string>

namespace nnc {
int replay(const std::string& preset, const std::string& fixture_dir, int sample, bool check,
           const std::string& script, const std::string& shot, const std::map<int, std::string>& shots,
           const std::string& crop_png);
}
