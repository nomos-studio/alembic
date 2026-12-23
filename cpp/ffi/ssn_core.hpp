// SPDX-License-Identifier: EPL-2.0
// ssn_core — scanned-synthesis 1D circular string kernel, state-parameterized.
//
// ONE kernel, N wrappers. All state is passed in by reference, so the same math
// backs both:
//   - Thesis II  (scanned_string_ffi.cpp): a single GLOBAL state + head — the
//     Faust `ffunction` path (single-voice, non-reentrant by ffunction's
//     nature).
//   - Thesis III (a kairos-grid GridModule, future): a PER-INSTANCE state +
//   head
//     member — multi-voice, reentrant.
// Verified bit-identical to the generated-Faust reference by the II.5 oracle
// (run_oracle.sh); that oracle is the regression check for this core.
//
// The string update and the scan read are SPLIT so complementary scans (a chord
// off ONE string — Σ_k read(st, head_k, pitch_k); see the design-branch in
// seed 20261221-scanned-synthesis-alembic) are a natural extension: update the
// string once, then read it with several heads.
#pragma once

namespace ssn {

// String state: N masses, two-sample position history. Shared across scan
// heads.
template <int N> struct state {
  float x1[N] = {0}; // positions one sample ago (the ~-fed-back bus in Faust)
  float x2[N] = {0}; // positions two samples ago
};

// One scan head: a phasor over [0,1). Each voice of a chord has its own.
struct scan_head {
  float phase = 0.f;
};

// Difference-equation coefficients (Verplank/Mathews/Shaw App. A, solved for
// x).
struct coeffs {
  float P1; // x[t-1]
  float P2; // neighbour coupling
  float P3; // x[t-2]
  float P4; // force (mass 0)
};

// Uniform generalized string from M=1, K=0.05, C=1e-4, D=1e-3, dt=0.3 —
// identical to the generated-Faust reference (examples.scanned-string).
inline constexpr coeffs default_coeffs() {
  return coeffs{1.99068488f, 0.00449861f, -0.99969110f, 0.08997220f};
}

// Advance the string one sample: mass-spring ring update (each cell reads its
// two circular neighbours + its own two-sample history; force on mass 0), then
// shift history so st.x1 holds the new positions. Mutates `st`.
template <int N>
inline void update(state<N> &st, float exc,
                   const coeffs &c = default_coeffs()) {
  float x0[N];
  for (int i = 0; i < N; ++i) {
    const int l = (i - 1 + N) % N;
    const int r = (i + 1) % N;
    float f = c.P1 * st.x1[i] + c.P2 * (st.x1[l] + st.x1[r]) + c.P3 * st.x2[i];
    if (i == 0)
      f += c.P4 * exc;
    x0[i] = f;
  }
  for (int i = 0; i < N; ++i) {
    st.x2[i] = st.x1[i];
    st.x1[i] = x0[i];
  }
}

// Read the (updated) string with one scan head: advance the head's phasor at
// `pitch` and return the nearest tap. Call after update(); call once per head
// for complementary scans.
template <int N>
inline float read(const state<N> &st, scan_head &h, float pitch, float sr) {
  const float inc = (sr > 0.f) ? pitch / sr : 0.f;
  h.phase += inc;
  if (h.phase >= 1.f)
    h.phase -= 1.f;
  if (h.phase < 0.f)
    h.phase = 0.f;
  int idx = (int)(h.phase * N);
  if (idx >= N)
    idx = N - 1;
  return st.x1[idx]; // x1 holds the new positions after update()
}

// Single-voice convenience: advance the string and read it with one head.
// Bit-identical to the pre-refactor kernel (and to the Faust reference).
template <int N>
inline float tick(state<N> &st, scan_head &h, float exc, float pitch, float sr,
                  const coeffs &c = default_coeffs()) {
  update(st, exc, c);
  return read(st, h, pitch, sr);
}

template <int N> inline void reset(state<N> &st, scan_head &h) {
  for (int i = 0; i < N; ++i) {
    st.x1[i] = 0.f;
    st.x2[i] = 0.f;
  }
  h.phase = 0.f;
}

} // namespace ssn
