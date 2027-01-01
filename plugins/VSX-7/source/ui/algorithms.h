// Routing of the 32 algorithms for the diagrams (SPEC §5.5, R-E8), derived from the engine's own
// table: the C++ counterpart of ui/src/programmer/algorithms.ts.
#pragma once

#include <array>
#include <utility>
#include <vector>

namespace vsx7::ui {

struct Algorithm {
  std::vector<int> carriers;              // operators 1..6, ascending
  std::vector<std::pair<int, int>> edges;  // modulator -> target
  int feedbackFrom = 0, feedbackTo = 0;
  std::array<int, 7> row{};                // 0 = carriers, upwards
  std::array<float, 7> col{};
  int rows = 0, cols = 0;

  bool isCarrier(int op) const;
};

const Algorithm& algorithm(int index);  // 0..31
int algorithmGroup(int index);          // 0..3: 1-6, 7-18, 19-25, 26-32

}  // namespace vsx7::ui
