// SPDX-License-Identifier: EPL-2.0
// Scanned-synthesis 1D circular string — C++ foreign-function kernel (Thesis
// II). See scanned_string_ffi.h. Mirrors examples.scanned-string (Thesis I)
// exactly: same N, same difference equation, same uniform-string coefficients,
// same scan.
#include "scanned_string_ffi.h"

namespace {

constexpr int N = 16;

// Uniform generalized string (Verplank/Mathews/Shaw, App. A, solved for x
// only). Coefficients from M=1, K=0.05, C=1e-4, D=1e-3, dt=0.3 — identical to
// the generated-Faust reference, so the two implementations can be compared.
constexpr float P1 = 1.99068488f;  // x[t-1]
constexpr float P2 = 0.00449861f;  // neighbour coupling
constexpr float P3 = -0.99969110f; // x[t-2]
constexpr float P4 = 0.08997220f;  // force (mass 0)

// Single global instance — see the non-reentrancy note in the header.
float x1[N] = {0}; // positions one sample ago (the ~-fed-back bus in Faust)
float x2[N] = {0}; // positions two samples ago
float phase = 0.f; // scan phasor, [0,1)

} // namespace

extern "C" void ssn_reset(void) {
  for (int i = 0; i < N; ++i) {
    x1[i] = 0.f;
    x2[i] = 0.f;
  }
  phase = 0.f;
}

extern "C" float ssn_tick(float exc, float pitch, float sr) {
  float x0[N];

  // Mass-spring ring update: each cell reads its two circular neighbours and
  // its own two-sample history. Force is applied to mass 0 only.
  for (int i = 0; i < N; ++i) {
    const int l = (i - 1 + N) % N;
    const int r = (i + 1) % N;
    float f = P1 * x1[i] + P2 * (x1[l] + x1[r]) + P3 * x2[i];
    if (i == 0)
      f += P4 * exc;
    x0[i] = f;
  }

  // Scan: phasor at `pitch` indexes the string; nearest tap (matches Thesis I).
  const float inc = (sr > 0.f) ? pitch / sr : 0.f;
  phase += inc;
  if (phase >= 1.f)
    phase -= 1.f;
  if (phase < 0.f)
    phase = 0.f;
  int idx = (int)(phase * N);
  if (idx >= N)
    idx = N - 1;
  const float out = x0[idx];

  // Shift history: x2 <- x1 <- x0.
  for (int i = 0; i < N; ++i) {
    x2[i] = x1[i];
    x1[i] = x0[i];
  }
  return out;
}

// ---------------------------------------------------------------------------
// Standalone correctness check (compile with -DSSN_TEST_MAIN).
// Verifies: silence stays at rest; a pluck excites motion; output stays finite
// (bounded, no NaN/Inf) over a long run — the kernel is stable and responds.
// ---------------------------------------------------------------------------
#ifdef SSN_TEST_MAIN
#include <cmath>
#include <cstdio>

int main() {
  const float sr = 48000.f, pitch = 110.f;
  ssn_reset();

  // Silence in → stays at rest.
  for (int n = 0; n < 1000; ++n) {
    float y = ssn_tick(0.f, pitch, sr);
    if (y != 0.f) {
      std::printf("FAIL: non-zero output %g from silence at n=%d\n", y, n);
      return 1;
    }
  }

  // Pluck mass 0, then let it ring. Collect stats.
  ssn_reset();
  float maxabs = 0.f, energy = 0.f;
  bool finite = true;
  for (int n = 0; n < 48000; ++n) {
    float exc = (n == 0) ? 1.0f : 0.f; // unit impulse
    float y = ssn_tick(exc, pitch, sr);
    if (!std::isfinite(y)) {
      finite = false;
      break;
    }
    float a = std::fabs(y);
    if (a > maxabs)
      maxabs = a;
    energy += y * y;
  }

  if (!finite) {
    std::printf("FAIL: non-finite output (unstable)\n");
    return 1;
  }
  if (maxabs <= 0.f || energy <= 0.f) {
    std::printf("FAIL: no response to pluck (maxabs=%g energy=%g)\n", maxabs,
                energy);
    return 1;
  }
  std::printf("OK: silence→rest; pluck→finite response (maxabs=%g, energy=%g "
              "over 1s)\n",
              maxabs, energy);
  return 0;
}
#endif
