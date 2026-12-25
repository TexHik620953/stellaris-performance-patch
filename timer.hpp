#pragma once
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <vector>
#include <cmath>
namespace fs = std::filesystem;
struct Timer {
  using Clock = std::chrono::steady_clock;
  fs::path log;
  fs::path history;
  std::string requested = "external", version;
  std::string comparison() const {
    if (history.empty() || version == "unknown" || requested == "external" ||
        requested == "unverified" || requested == "standard")
      return {};
    std::ifstream csv(history);
    std::vector<double> base, variant;
    std::string line;
    while (std::getline(csv, line)) {
      std::replace(line.begin(), line.end(), ',', ' ');
      std::istringstream row(line);
      std::string stamp, build, mode;
      int year, month, days;
      double seconds;
      if (!(row >> stamp >> build >> mode >> year >> month >> days >>
            seconds) ||
          build != version || year != (last - 1) / 12 ||
          month != (last - 1) % 12 + 1 || days != 120 ||
          !std::isfinite(seconds) || seconds <= 0)
        continue;
      if (mode == "standard")
        base.push_back(120 / seconds);
      if (mode == requested)
        variant.push_back(120 / seconds);
    }
    if (base.empty() || variant.empty())
      return " | No matched Standard";
    auto median = [](std::vector<double> &a) {
      std::sort(a.begin(), a.end());
      return (a[(a.size() - 1) / 2] + a[a.size() / 2]) / 2;
    };
    std::ostringstream out;
    out << " | " << std::showpos << std::fixed << std::setprecision(1)
        << 100 * (median(variant) / median(base) - 1) << "% vs Std"
        << " (" << variant.size() << "/" << base.size() << ")";
    return out.str();
  }
  bool save(double seconds) {
    if (history.empty())
      return true;
    std::error_code ec;
    fs::create_directories(history.parent_path(), ec);
    if (ec)
      return false;
    std::ofstream out(history, std::ios::app);
    if (!out)
      return false;
    if (out.tellp() == 0)
      out << "unix_time,version,requested_mode,end_year,end_month,days,seconds,"
             "days_per_second\n";
    out << std::time(nullptr) << ',' << version << ',' << requested << ','
        << (last - 1) / 12 << ',' << (last - 1) % 12 + 1 << ",120,"
        << std::fixed << std::setprecision(4) << seconds << ',' << 120 / seconds
        << '\n';
    out.close();
    return bool(out);
  }
  std::streamoff offset = 0;
  int count = 0, last = 0;
  bool running = false;
  Clock::time_point start, previous;
  std::string stop(std::string msg) {
    running = false;
    return msg;
  }
  std::string begin(fs::path p) {
    log = p;
    std::ifstream in(log, std::ios::binary | std::ios::ate);
    if (!in)
      return stop("Cannot open game.log");
    offset = in.tellg();
    in.seekg(0);
    version = "unknown";
    std::string line;
    for (int i = 0; i < 20 && std::getline(in, line); ++i) {
      auto p = line.find("Game Version:");
      auto v = line.rfind(" v");
      int a, b, c;
      if (p != std::string::npos && v != std::string::npos && v > p &&
          std::sscanf(line.c_str() + v + 2, "%4d.%4d.%4d", &a, &b, &c) == 3) {
        version = std::to_string(a) + "." + std::to_string(b) + "." +
                  std::to_string(c);
        break;
      }
    }
    count = 0;
    running = true;
    return "Game " + version + " | Waiting for BL_MONTH: fast_forward 150";
  }
  std::string tick(Clock::time_point now = Clock::now()) {
    if (!running)
      return {};
    std::ifstream in(log, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() < offset)
      return stop("Log reset. Restart measurement.");
    in.seekg(offset);
    std::string line, result;
    while (std::getline(in, line)) {
      if (in.eof())
        break;
      offset = in.tellg();
      auto pos = line.find("BL_MONTH ");
      if (pos == std::string::npos)
        continue;
      int y, m, d;
      if (std::sscanf(line.c_str() + pos, "BL_MONTH %6d.%2d.%2d", &y, &m, &d) !=
              3 ||
          m < 1 || m > 12 || d != 1)
        continue;
      int month = y * 12 + m;
      if (count && (month != last + 1 ||
                    now - previous < std::chrono::milliseconds(100)))
        return stop("Skipped/buffered months. Retry.");
      last = month;
      previous = now;
      if (!count)
        start = now;
      ++count;
      char buf[128];
      double seconds = std::chrono::duration<double>(now - start).count();
      if (count == 5) {
        std::snprintf(buf, sizeof buf, "120 days / %.2f s = %.3f days/s",
                      seconds, 120 / seconds);
        return stop(std::string(buf) +
                    (save(seconds) ? comparison() : " | CSV write failed"));
      }
      std::snprintf(buf, sizeof buf, "%d.%02d  |  %d/5  |  %.2f s", y, m, count,
                    seconds);
      result = buf;
    }
    return result;
  }
};
