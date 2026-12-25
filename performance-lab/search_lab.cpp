// Standalone lookup on contiguous 32-bit modifier IDs. No writes or caching.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <emmintrin.h>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using Id = int32_t;
static size_t scalar(const Id *ids, size_t n, Id key) {
  for (size_t i = 0; i < n; ++i)
    if (ids[i] == key)
      return i;
  return n;
}
static size_t packed(const Id *ids, size_t n, Id key) {
  size_t i = 0;
  auto target = _mm_set1_epi32(key);
  for (; n - i >= 4; i += 4) {
    auto four = _mm_loadu_si128(reinterpret_cast<const __m128i *>(ids + i));
    auto hits = _mm_movemask_epi8(_mm_cmpeq_epi32(four, target));
    if (hits)
      return i + __builtin_ctz(static_cast<unsigned>(hits)) / 4;
  }
  for (; i < n; ++i)
    if (ids[i] == key)
      return i;
  return n;
}
static volatile size_t sink;
template <auto lookup>
double timeSearch(const std::vector<Id> &ids, const std::vector<Id> &queries) {
  auto start = std::chrono::steady_clock::now();
  size_t sum = 0;
  for (int r = 0; r < 8; ++r)
    for (auto key : queries)
      sum += lookup(ids.data(), ids.size(), key);
  sink = sum;
  return std::chrono::duration<double, std::nano>(
             std::chrono::steady_clock::now() - start)
             .count() /
         (8 * queries.size());
}
int main() {
  std::mt19937 rng(331);
  for (size_t n = 0; n <= 256; ++n) {
    for (size_t offset = 0; offset < 4; ++offset) {
      std::vector<Id> buf(offset + n + 1);
      auto ids = buf.data() + offset;
      for (size_t i = 0; i < n; ++i)
        ids[i] = Id(rng() % 64) - 32;
      ids[n] = INT32_MAX;
      for (Id k = -33; k <= 33; ++k)
        if (scalar(ids, n, k) != packed(ids, n, k))
          throw std::runtime_error("first match");
      if (packed(ids, n, INT32_MAX) != n)
        throw std::runtime_error("tail");
    }
  }
  std::cout << "keys,scalar_ns,sse2_ns,ratio\n";
  for (int n : {4, 8, 16, 32, 64, 128, 256}) {
    std::vector<Id> ids(n), queries(32768);
    for (int i = 0; i < n; ++i)
      ids[i] = i;
    for (auto &k : queries)
      k = rng() % (2 * n);
    std::array<double, 7> a, b;
    for (int j = 0; j < 7; ++j) {
      if (j % 2)
        a[j] = timeSearch<scalar>(ids, queries);
      b[j] = timeSearch<packed>(ids, queries);
      if (!(j % 2))
        a[j] = timeSearch<scalar>(ids, queries);
    }
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    std::cout << n << ',' << a[3] << ',' << b[3] << ',' << a[3] / b[3] << '\n';
  }
}
