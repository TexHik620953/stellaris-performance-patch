#pragma once
#include <vector>
#ifdef _WIN32
#include <windows.h>
using CoreMask = DWORD_PTR;
inline CoreMask physicalCores() {
  DWORD_PTR allowed = 0, system = 0;
  if (GetActiveProcessorGroupCount() != 1 ||
      !GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system))
    return 0;
  DWORD bytes = 0;
  GetLogicalProcessorInformation(nullptr, &bytes);
  using Record = SYSTEM_LOGICAL_PROCESSOR_INFORMATION;
  if (!bytes || bytes % sizeof(Record))
    return 0;
  std::vector<Record> records(bytes / sizeof(Record));
  if (!GetLogicalProcessorInformation(records.data(), &bytes))
    return 0;
  DWORD_PTR selected = 0, seen = 0;
  for (const auto &record : records) {
    if (record.Relationship != RelationProcessorCore)
      continue;
    auto available = allowed & record.ProcessorMask;
    seen |= available;
    selected |= available & (0 - available);
  }
  return seen == allowed && selected != allowed ? selected : 0;
}
#else
#include <sched.h>
#include <fstream>
#include <set>
#include <string>
using CoreMask = cpu_set_t;
inline CoreMask physicalCores() {
  CoreMask allowed{}, selected{};
  if (sched_getaffinity(0, sizeof allowed, &allowed))
    return {};
  std::set<std::string> groups;
  for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
    if (!CPU_ISSET(cpu, &allowed))
      continue;
    std::ifstream file("/sys/devices/system/cpu/cpu" + std::to_string(cpu) +
                       "/topology/thread_siblings_list");
    std::string key;
    if (!(file >> key))
      return {};
    if (groups.insert(key).second)
      CPU_SET(cpu, &selected);
  }
  return CPU_EQUAL(&allowed, &selected) ? CoreMask{} : selected;
}
#endif
