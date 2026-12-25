#pragma once
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
namespace fs = std::filesystem;
inline fs::path discover(const fs::path &root) {
  if (!root.is_absolute())
    return {};
  auto check = [](fs::path base) -> fs::path {
    if (!base.is_absolute())
      return {};
    auto p = base / "steamapps/common/Stellaris" /
#ifdef _WIN32
             "stellaris.exe";
#else
             "stellaris";
#endif
    std::error_code ec;
    return fs::is_regular_file(p, ec) ? p : fs::path{};
  };
  auto primary = check(root);
  if (!primary.empty())
    return primary;
  std::ifstream vdf(root / "steamapps/libraryfolders.vdf");
  std::string line, key, value;
  while (std::getline(vdf, line)) {
    std::istringstream row(line);
    if (!(row >> std::quoted(key) >> std::quoted(value)) || key != "path")
      continue;
    auto exe = check(fs::u8path(value));
    if (!exe.empty())
      return exe;
  }
  return {};
}
