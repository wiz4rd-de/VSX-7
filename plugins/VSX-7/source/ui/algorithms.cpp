#include "algorithms.h"

#include <algorithm>
#include <cstdint>  // fm_core.h needs intptr_t

#include "fm_core.h"  // MSFA, Apache-2.0

namespace vsx7::ui {

namespace {

struct Table : FmCore {
  static const FmAlgorithm& at(int index) { return algorithms[index]; }
};

Algorithm derive(int index) {
  constexpr int kOutBus = 0x03, kAdd = 0x04, kFeedbackIn = 0x40, kFeedbackOut = 0x80;
  Algorithm a;
  std::array<std::vector<int>, 3> bus;
  std::array<std::vector<int>, 7> mods, targets;
  for (int j = 0; j < 6; ++j) {  // computation order OP6 -> OP1
    const int op = 6 - j;
    const int flags = Table::at(index).ops[j];
    const size_t in = size_t((flags >> 4) & 3), out = size_t(flags & kOutBus);
    if (in != 0)
      for (const int m : bus[in]) {
        mods[size_t(op)].push_back(m);
        targets[size_t(m)].push_back(op);
      }
    if (out == 0) {
      a.carriers.push_back(op);
    } else {
      if ((flags & kAdd) == 0) bus[out].clear();
      bus[out].push_back(op);
    }
    if ((flags & kFeedbackIn) != 0) a.feedbackTo = op;
  }
  a.feedbackFrom = a.feedbackTo;
  for (int j = 0; j < 6; ++j)  // algorithms 4 and 6 feed back from another operator
    if ((Table::at(index).ops[j] & kFeedbackOut) != 0 && 6 - j != a.feedbackTo) a.feedbackFrom = 6 - j;
  std::sort(a.carriers.begin(), a.carriers.end());

  // A modulator has a higher number than its targets, so ascending order settles the rows.
  for (int op = 1; op <= 6; ++op) {
    for (const int t : targets[size_t(op)]) {
      a.edges.emplace_back(op, t);
      a.row[size_t(op)] = std::max(a.row[size_t(op)], a.row[size_t(t)] + 1);
    }
    a.rows = std::max(a.rows, a.row[size_t(op)] + 1);
  }

  // Columns: depth first from the carriers; a parent is centred over its first and last child.
  std::array<bool, 7> placed{};
  const auto place = [&](const auto& self, int op) -> void {
    placed[size_t(op)] = true;
    std::vector<int> kids;
    for (const int m : mods[size_t(op)]) {
      const auto& t = targets[size_t(m)];
      if (*std::min_element(t.begin(), t.end()) == op && !placed[size_t(m)]) kids.push_back(m);
    }
    std::sort(kids.begin(), kids.end());
    if (kids.empty()) {
      a.col[size_t(op)] = float(a.cols++);
      return;
    }
    for (const int k : kids) self(self, k);
    a.col[size_t(op)] = (a.col[size_t(kids.front())] + a.col[size_t(kids.back())]) / 2.f;
  };
  for (const int c : a.carriers) place(place, c);
  for (size_t op = 1; op <= 6; ++op) {
    const auto& t = targets[op];
    if (t.size() < 2) continue;
    float sum = 0.f;
    for (const int x : t) sum += a.col[size_t(x)];
    a.col[op] = sum / float(t.size());
  }
  return a;
}

}  // namespace

bool Algorithm::isCarrier(int op) const { return std::find(carriers.begin(), carriers.end(), op) != carriers.end(); }

const Algorithm& algorithm(int index) {
  static const auto all = [] {
    std::array<Algorithm, 32> a;
    for (int i = 0; i < 32; ++i) a[size_t(i)] = derive(i);
    return a;
  }();
  return all[size_t(std::clamp(index, 0, 31))];
}

int algorithmGroup(int index) { return index < 6 ? 0 : (index < 18 ? 1 : (index < 25 ? 2 : 3)); }

}  // namespace vsx7::ui
