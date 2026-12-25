#include "timer.hpp"
#include <cassert>
int main() {
  auto dir =
      fs::temp_directory_path() /
      ("spp-" + std::to_string(Timer::Clock::now().time_since_epoch().count()));
  if (!fs::create_directory(dir))
    return 1;
  Timer t;
  auto f = dir / "game.log";
  std::ofstream(f) << "BL_MONTH 2607.10.01\n";
  t.begin(f);
  auto now = Timer::Clock::now();
  for (auto s : {"2607.11", "2607.12", "2608.01", "2608.02", "2608.03"}) {
    std::ofstream(f, std::ios::app) << "BL_MONTH " << s;
    assert(t.tick(now).empty());
    std::ofstream(f, std::ios::app) << ".01\r\n";
    auto result = t.tick(now);
    if (t.count == 5)
      assert(result.find("4.000 days/s") != std::string::npos);
    now += std::chrono::milliseconds(7500);
  }
  assert(!t.running && t.count == 5);
  t.begin(f);
  std::ofstream(f, std::ios::app)
      << "BL_MONTH 2608.04.01\nBL_MONTH 2608.05.01\n";
  assert(t.tick().find("buffered") != std::string::npos);
  t.begin(f);
  std::ofstream(f).close();
  assert(t.tick().find("reset") != std::string::npos);
  fs::remove_all(dir);
}
