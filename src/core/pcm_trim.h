#pragma once
// Cuts the silence a speech synthesizer puts around a line (OneCore: ~100 ms before, ~700 ms after).
#include <cmath>
#include <cstddef>
#include <vector>
namespace gd::core {
// Drops the leading and trailing samples at or below `threshold` (absolute amplitude), keeping up to `pad`
// samples on each side. Silence inside the line is kept. A buffer with nothing above the threshold is untouched.
inline void trim_silence(std::vector<float>& pcm, float threshold, size_t pad) {
  size_t first = 0, last = pcm.size();   // [first, last)
  while (first < last && std::fabs(pcm[first]) <= threshold) ++first;
  if (first == last) return;
  while (std::fabs(pcm[last - 1]) <= threshold) --last;
  first = first > pad ? first - pad : 0;
  last = pcm.size() - last > pad ? last + pad : pcm.size();
  pcm.erase(pcm.begin() + last, pcm.end());
  pcm.erase(pcm.begin(), pcm.begin() + first);
  pcm.shrink_to_fit();   // the result lives in the voice cache
}
}  // namespace gd::core
