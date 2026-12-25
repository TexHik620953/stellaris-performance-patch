#pragma once
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
namespace fs = std::filesystem;
struct Timer {
  using Clock = std::chrono::steady_clock;
  fs::path log;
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
    count = 0;
    running = true;
    return "Waiting for BL_MONTH: fast_forward 150";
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
        return stop(buf);
      }
      std::snprintf(buf, sizeof buf, "%d.%02d  |  %d/5  |  %.2f s", y, m, count,
                    seconds);
      result = buf;
    }
    return result;
  }
};
