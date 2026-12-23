// SPDX-License-Identifier: EPL-2.0
// Scanned-synthesis 1D circular string — C++ foreign-function kernel (Thesis
// II).
//
// The whole N-mass mass-spring ring + scan in C++, called once per sample from
// Faust via `ffunction`. Same algorithm and coefficients as the generated-Faust
// reference (examples.scanned-string, Thesis I/I.5), so the two can be
// spectrally compared (the Thesis II.5 oracle).
//
// LIMITATION (honest): Faust ffunction is scalar + stateless, so the N-mass
// state lives in a SINGLE global instance here — this kernel is single-voice /
// non-reentrant. Per-instance multi-voice is a kairos-grid GridModule (the
// production C++ form); see seed 20261221-scanned-synthesis-alembic.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Advance the string one sample and return the scanned output.
//   exc   — excitation force applied to mass 0 (pluck / bow / continuous)
//   pitch — scan rate in Hz
//   sr    — sample rate in Hz (for the scan phasor)
float ssn_tick(float exc, float pitch, float sr);

// Reset the string to rest (all positions/velocities zero, phasor at 0).
void ssn_reset(void);

#ifdef __cplusplus
}
#endif
