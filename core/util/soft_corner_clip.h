// Hard clip to +-1.0 with band-limited corners (SPEC R-E10, DECISIONS D-E23).
//
// A clipped waveform has a slope step wherever it enters or leaves the clipped
// region; those steps are what aliases. Each one is located between two samples
// with a cubic through the four surrounding samples, and replaced by a 4-point
// polyBLAMP residual (a slope step smoothed by a cubic B-spline; Esqueda,
// Valimaki, Bilbao 2016). Samples away from a step pass through bit-exactly.
#pragma once

namespace vsx7::util {

class SoftCornerClip {
 public:
  static constexpr int kDelay = 3;  // samples between input and output

  void reset() { *this = SoftCornerClip{}; }

  float process(float in) {
    y_[3] = clamp(in);
    if (outside(x_[1]) || outside(x_[2])) {
      corner(1.f, in);
      corner(-1.f, in);
    }
    const float out = clamp(y_[0]);
    for (int i = 0; i < 3; ++i) y_[i] = y_[i + 1];
    x_[0] = x_[1];
    x_[1] = x_[2];
    x_[2] = in;
    return out;
  }

 private:
  static float clamp(float v) { return v > 1.f ? 1.f : (v < -1.f ? -1.f : v); }
  static bool outside(float v) { return v > 1.f || v < -1.f; }
  // Residual at the sample 1 - d before the corner; the one d after it is inner(1 - d).
  static double inner(double d) {
    return ((((-d / 40.0 + 1.0 / 24.0) * d + 1.0 / 12.0) * d + 1.0 / 12.0) * d + 1.0 / 24.0) * d + 1.0 / 120.0;
  }
  static double outer(double d) { return d * d * d * d * d / 120.0; }

  // A crossing of the limit `side` between x_[1] and x_[2] corrects y_[0..3].
  void corner(float side, float next) {
    const double s = double(side);
    const double p = s * double(x_[1]) - 1.0, q = s * double(x_[2]) - 1.0;
    if ((p > 0.0) == (q > 0.0)) return;
    const double a = s * double(x_[0]) - 1.0, b = s * double(next) - 1.0;
    // Catmull-Rom cubic from p (u = 0) to q (u = 1); Newton from the linear crossing.
    const double c1 = 0.5 * (q - a), c2 = a - 2.5 * p + 2.0 * q - 0.5 * b, c3 = 0.5 * (b - a) + 1.5 * (p - q);
    double u = p / (p - q);
    for (int k = 0; k < 4; ++k) {
      const double f = ((c3 * u + c2) * u + c1) * u + p;
      const double g = (3.0 * c3 * u + 2.0 * c2) * u + c1;
      if (g < 1e-9 && g > -1e-9) break;
      u -= f / g;
      u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
    }
    const double slope = (3.0 * c3 * u + 2.0 * c2) * u + c1;
    const double w = -s * (slope < 0.0 ? -slope : slope);  // both corners bend towards zero
    const double d = 1.0 - u;                              // distance from the corner to x_[2]
    y_[0] += float(w * outer(d));
    y_[1] += float(w * inner(d));
    y_[2] += float(w * inner(u));
    y_[3] += float(w * outer(u));
  }

  float x_[3] = {};  // last three inputs
  float y_[4] = {};  // clipped samples still open for correction, oldest first
};

}  // namespace vsx7::util
