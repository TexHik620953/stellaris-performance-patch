#include "timer.hpp"
#include "steam.hpp"
#include "cores.hpp"
#include <cassert>
int main() {
  auto mask = physicalCores();
#ifdef _WIN32
  if (mask) {
    DWORD_PTR allowed, system;
    assert(GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system));
    assert((mask & allowed) == mask && mask != allowed);
  }
#else
  if (CPU_COUNT(&mask)) {
    CoreMask allowed{};
    assert(sched_getaffinity(0, sizeof allowed, &allowed) == 0);
    assert(CPU_COUNT(&mask) < CPU_COUNT(&allowed));
    assert(sched_setaffinity(0, sizeof mask, &mask) == 0);
    auto limited = physicalCores();
    assert(CPU_COUNT(&limited) == 0);
    assert(sched_setaffinity(0, sizeof allowed, &allowed) == 0);
  }
#endif
  auto dir =
      fs::temp_directory_path() /
      ("spp-" + std::to_string(Timer::Clock::now().time_since_epoch().count()));
  if (!fs::create_directory(dir))
    return 1;
  Timer t;
  auto library = dir / "second drive";
  auto game = library / "steamapps/common/Stellaris" /
#ifdef _WIN32
              "stellaris.exe";
#else
              "stellaris";
#endif
  fs::create_directories(game.parent_path());
  fs::create_directories(dir / "steamapps");
  std::ofstream(game).close();
  std::ofstream(dir / "steamapps/libraryfolders.vdf")
      << "\"path\"\t" << std::quoted(library.u8string()) << "\n";
  assert(discover(dir) == game);
  t.history = dir / "data/results.csv";
  auto f = dir / "game.log";
  std::ofstream(f)
      << "Game Version: Corona Borealis v4.6.2\nBL_MONTH 2607.10.01\n";
  t.begin(f);
  assert(t.version == "4.6.2");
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
  {
    std::ifstream csv(t.history);
    std::string line;
    assert(std::getline(csv, line) && line.find("unix_time") == 0);
    assert(std::getline(csv, line) &&
           line.find(",4.6.2,external,2608,3,120,30.0000,4.0000") !=
               std::string::npos);
    assert(!std::getline(csv, line));
  }
  t.version = "4.6.2";
  t.requested = "jemalloc";
  t.last = 2607 * 12 + 12;
  std::ofstream(t.history, std::ios::app)
      << "1,4.6.2,jemalloc,2607,8,120,27.8885,4.3029\n"
      << "2,4.6.2,jemalloc,2607,12,120,20.5870,5.8289\n"
      << "3,4.6.2,standard,2607,12,120,19.2273,6.2411\n";
  assert(t.comparison().find("-6.6% vs Std (1/1)") != std::string::npos);
  fs::remove_all(dir);
}
