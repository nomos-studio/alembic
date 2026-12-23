// SPDX-License-Identifier: EPL-2.0
// Thesis II.5 spectral oracle — proves the Faust (Thesis I.5) and C++ (Thesis
// II) scanned strings are equivalent. Runs both with an identical pluck, then
// compares in time and frequency. This caught two real bugs in the committed
// Faust scan (partial-applied os.phasor; ba.selectn with a runtime selector)
// that compilation did not — the oracle only shows PASS once both
// implementations actually agree.
//
// Build + run via run_oracle.sh (needs faust + its arch headers).
//
// Include order matters: the faust base classes (dsp, UI, Meta) must precede
// the generated class — so keep clang-format from sorting these.
// clang-format off
#include <faust/gui/MapUI.h>
#include <faust/gui/meta.h>
#include <faust/dsp/dsp.h>
#include "oracle_faust.hpp" // SsnFaust — generated from oracle.dsp (Thesis I.5)
// clang-format on

#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

extern "C" float ssn_tick(float exc, float pitch, float sr); // Thesis II kernel
extern "C" void ssn_reset(void);

static void fft(std::vector<std::complex<double>> &a) {
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1)
      j ^= bit;
    j ^= bit;
    if (i < j)
      std::swap(a[i], a[j]);
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    double ang = -2.0 * M_PI / (double)len;
    std::complex<double> wlen(std::cos(ang), std::sin(ang));
    for (size_t i = 0; i < n; i += len) {
      std::complex<double> w(1.0, 0.0);
      for (size_t k = 0; k < len / 2; ++k) {
        auto u = a[i + k], v = a[i + k + len / 2] * w;
        a[i + k] = u + v;
        a[i + k + len / 2] = u - v;
        w *= wlen;
      }
    }
  }
}

static std::vector<double> magspec(const std::vector<float> &x) {
  std::vector<std::complex<double>> a(x.size());
  for (size_t i = 0; i < x.size(); ++i)
    a[i] = x[i];
  fft(a);
  std::vector<double> m(x.size() / 2);
  for (size_t i = 0; i < m.size(); ++i)
    m[i] = std::abs(a[i]);
  return m;
}

int main() {
  const int NFR = 16384;
  const float SR = 48000.f, PITCH = 110.f;

  std::vector<float> exc(NFR, 0.f);
  exc[0] = 1.0f; // unit pluck on mass 0

  // Faust (Thesis I.5)
  SsnFaust fdsp;
  fdsp.init((int)SR);
  MapUI ui;
  fdsp.buildUserInterface(&ui);
  ui.setParamValue("pitch", PITCH);
  std::vector<float> yF(NFR, 0.f);
  for (int n = 0; n < NFR; ++n) {
    FAUSTFLOAT in = exc[n], out = 0.f;
    FAUSTFLOAT *ins[1] = {&in}, *outs[1] = {&out};
    fdsp.compute(1, ins, outs);
    yF[n] = out;
  }

  // C++ kernel (Thesis II)
  ssn_reset();
  std::vector<float> yC(NFR, 0.f);
  for (int n = 0; n < NFR; ++n)
    yC[n] = ssn_tick(exc[n], PITCH, SR);

  // time-domain
  double maxdiff = 0, eF = 0, eC = 0;
  for (int n = 0; n < NFR; ++n) {
    maxdiff = std::max(maxdiff, (double)std::fabs(yF[n] - yC[n]));
    eF += (double)yF[n] * yF[n];
    eC += (double)yC[n] * yC[n];
  }

  // spectral
  auto mF = magspec(yF), mC = magspec(yC);
  double dot = 0, nF = 0, nC = 0, specerr = 0, sumF = 0;
  int peakF = 0, peakC = 0;
  for (size_t i = 1; i < mF.size(); ++i) {
    dot += mF[i] * mC[i];
    nF += mF[i] * mF[i];
    nC += mC[i] * mC[i];
    specerr += std::fabs(mF[i] - mC[i]);
    sumF += mF[i];
    if (mF[i] > mF[peakF])
      peakF = (int)i;
    if (mC[i] > mC[peakC])
      peakC = (int)i;
  }
  double corr = dot / (std::sqrt(nF) * std::sqrt(nC) + 1e-300);
  double relspecerr = specerr / (sumF + 1e-300);
  double binhz = SR / NFR;

  std::printf("=== Thesis II.5 oracle: Faust (I.5) vs C++ (II) ===\n");
  std::printf("time:  energy Faust=%.4g  C++=%.4g  max|diff|=%.3g\n", eF, eC,
              maxdiff);
  std::printf("spec:  peak Faust=%d (%.1f Hz)  C++=%d (%.1f Hz)\n", peakF,
              peakF * binhz, peakC, peakC * binhz);
  std::printf("spec:  magnitude correlation=%.6f  rel L1 error=%.4f\n", corr,
              relspecerr);

  bool ok = (eF > 0 && eC > 0) && (peakF == peakC) && (corr > 0.999);
  std::printf(
      "%s\n",
      ok ? "PASS — Faust and C++ scanned strings are spectrally equivalent"
         : "DIFFER — see metrics");
  return ok ? 0 : 1;
}
