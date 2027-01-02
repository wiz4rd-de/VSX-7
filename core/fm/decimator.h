// Half-band decimators for the oversampled operators (DECISIONS D-E24, D-E25).
//
// Elliptic half-band low-passes as two parallel all-pass chains (Valenzuela &
// Constantinides 1983), run in polyphase form: each pair of input samples costs
// one update per coefficient. Rejection of everything that would fold below
// 20 kHz is > 100 dB; low-frequency delay is about 2.5 samples at the engine rate.
// Plain IEEE arithmetic, so results are identical on every platform (D-E11).
#pragma once

namespace vsx7::fm {

template <int N>
class HalfBand {
 public:
  explicit constexpr HalfBand(const double (&c)[N]) : c_(c) {}
  void reset() {
    for (int i = 0; i < N; ++i) x_[i] = y_[i] = 0.0;
  }
  // State after a long constant input.
  void settle(double level) {
    for (int i = 0; i < N; ++i) x_[i] = y_[i] = level;
  }
  // in[0] is the older sample. dc keeps the recursive state out of the subnormal range (R-E15).
  double process(double in0, double in1, double dc) {
    double a = in1 + dc, b = in0 + dc;
    for (int i = 0; i < N; ++i) {
      double& s = (i & 1) ? b : a;
      const double out = (s - y_[i]) * c_[i] + x_[i];
      x_[i] = s;
      y_[i] = out;
      s = out;
    }
    return 0.5 * (a + b);
  }

 private:
  const double (&c_)[N];
  double x_[N] = {}, y_[N] = {};
};

// 4x -> 2x: passes 0..20 kHz of 196.4 kHz.
inline constexpr double kHalfBand4to2[5] = {0.041302576766921895, 0.15788151148349902, 0.333384618731161, 0.555548148834595,
                                            0.8309177690763785};
// 2x -> 1x: passes 0..20.3 kHz of 98.2 kHz.
inline constexpr double kHalfBand2to1[8] = {0.03890989555781122, 0.14464574173022854, 0.29059409395456515, 0.44800546918704115,
                                            0.5965370323464805, 0.7274499808952591, 0.8417073414883296, 0.946960839118339};

}  // namespace vsx7::fm
