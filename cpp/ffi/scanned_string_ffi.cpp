// SPDX-License-Identifier: EPL-2.0
// Scanned-synthesis 1D circular string — C++ foreign-function wrapper (Thesis
// II). Thin wrapper over ssn_core (the shared kernel): a single GLOBAL state +
// head, exposed with C linkage for Faust `ffunction`. The math lives in
// ssn_core.hpp, shared with the (future) per-instance Thesis III GridModule.
//
// LIMITATION (honest, unchanged): ffunction is scalar + stateless, so this is
// single-voice / non-reentrant (one global instance). Per-instance multi-voice
// is the GridModule; complementary scans (a chord off one string) add more
// heads to one state — see ssn_core.hpp and the seed design-branch.
#include "scanned_string_ffi.h"

#include "ssn_core.hpp"

namespace {
constexpr int N = 16;
ssn::state<N> g_state;
ssn::scan_head g_head;
} // namespace

extern "C" void ssn_reset(void) { ssn::reset(g_state, g_head); }

extern "C" float ssn_tick(float exc, float pitch, float sr) {
  return ssn::tick(g_state, g_head, exc, pitch, sr);
}

// ---------------------------------------------------------------------------
// Standalone correctness check (compile with -DSSN_TEST_MAIN).
// Silence stays at rest; a pluck excites bounded, finite motion over a long
// run.
// ---------------------------------------------------------------------------
#ifdef SSN_TEST_MAIN
#include <cmath>
#include <cstdio>

int main() {
  const float sr = 48000.f, pitch = 110.f;
  ssn_reset();

  for (int n = 0; n < 1000; ++n) {
    float y = ssn_tick(0.f, pitch, sr);
    if (y != 0.f) {
      std::printf("FAIL: non-zero output %g from silence at n=%d\n", y, n);
      return 1;
    }
  }

  ssn_reset();
  float maxabs = 0.f, energy = 0.f;
  bool finite = true;
  for (int n = 0; n < 48000; ++n) {
    float exc = (n == 0) ? 1.0f : 0.f;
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
  std::printf("OK: silence->rest; pluck->finite response (maxabs=%g, energy=%g "
              "over 1s)\n",
              maxabs, energy);
  return 0;
}
#endif
