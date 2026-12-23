; SPDX-License-Identifier: EPL-2.0
(ns examples.scanned-string
  "Scanned synthesis — 1D circular string, GENERATED native primitive (Thesis I.5).

  Verplank / Mathews / Shaw, \"Scanned Synthesis\" (CCRMA / Santa Fe). Two
  decoupled machines: a SLOW dynamic system (a finite-element string of N masses
  in a ring, each a 2nd-order recurrence coupled to its two neighbours, evolving
  at haptic rates — a dynamic wave table) and a SCAN (read the live shape around
  the ring at AUDIO rate; scan speed = pitch).

  THESIS I  — the coupled ring is ONE Faust `~ si.bus(N)` recursion; each cell
  reaches its two ring neighbours BY NAME (the N previous positions are the named
  inputs of the `update` function — no `route`). Proven to compile at N=16.

  THESIS I.5 — the ring is now GENERATED from Clojure for ANY N by `string-faust`,
  not an embedded literal. This required a one-line affordance in the DSL: the
  `faust` escape (alembic.patch) now accepts a compile-time expression producing a
  source string, not just a literal — so `(faust (string-faust n) …)` works. That
  turns this from a hand-unrolled example into a genuine parametric native
  primitive (the `ao.string` idea), and the call site is still a plain `defpatch!`.
  (Thesis II will back the same call site with a C++ foreign function; Thesis III
  with a backend-polymorphic combinator — see seed 20261221-scanned-synthesis-alembic.)

  Difference equation (Appendix A, solved for x only; v eliminated via
  v·dt = x[t-1]−x[t-2]):

    x0[i] = P1·x1[i] + P2·(x1[i-1]+x1[i+1]) + P3·x2[i] + P4·f[i]

  x1 = position one sample ago (the `~`-fed-back bus), x2 = two ago (x1 delayed via
  `'`), neighbours circular (mass N-1 ↔ mass 0), f = force (audio-in on mass 0).
  Uniform-string coefficients from M=1, K=0.05, C=1e-4, D=1e-3, dt=0.3 (dt chosen
  for lively haptic dynamics, independent of the audio-rate scan).

  SCAN: a phasor at :pitch indexes the N positions; nearest tap via `ba.selectn(N)`
  (selector routed FIRST — the working selectn signature). Linear-interp read,
  runtime-tunable M/K/C/D, and the dynamic-wavetable-read refinement are build-phase.

  Parameters: :pitch — scan rate in Hz (20–2000; default 110).
  Audio inputs: audio-in 0 — excitation force on mass 0.
  Outputs: the scanned waveform."
  (:require [alembic.patch :refer [defpatch!]]
            [clojure.string :as str]))

;; ---------------------------------------------------------------------------
;; Native primitive: generate the N-mass coupled-ring + scan Faust source.
;; ---------------------------------------------------------------------------
;; Coefficients for a uniform generalized string (do not depend on N).
(def ^:private default-coeffs
  (let [M 1.0, K 0.05, C 1.0e-4, D 1.0e-3, dt 0.3
        a     (/ M (* dt dt))
        denom (+ a C (/ D dt))]
    {:P1 (/ (+ (* 2.0 a) (- (* 2.0 K)) (/ D dt)) denom)  ; x[t-1]
     :P2 (/ K denom)                                      ; neighbour coupling
     :P3 (/ (- a) denom)                                  ; x[t-2]
     :P4 (/ 1.0 denom)}))                                 ; force

(defn- fnum [x] (format "%.8f" (double x)))

(defn string-faust
  "Generate Faust source for an N-mass scanned-synthesis circular string + scan.

  The whole ring is one `update ~ si.bus(N)` recursion; cell i reads its circular
  neighbours (i-1, i+1) by name and its own two-sample history (p_i, p_i'). The
  scan uses an explicit accumulator phasor and a generated unrolled one-hot select
  `scan(x0..xN-1) = Σ x_i·(idx==i)`. `%{exc}`/`%{pitch}` are alembic inlet
  placeholders substituted at emit time.

  Scan idiom note: an earlier form used `os.phasor(pitch)` + `ba.selectn(N)`. Both
  were WRONG and only the Thesis II.5 running oracle caught it (they compiled):
  `os.phasor` is a 2-arg fn (os.phasor(tablesize, freq)), so `os.phasor(pitch)` is
  partial-applied and leaves a DANGLING INPUT; and `ba.selectn` does not accept a
  runtime signal selector. The explicit phasor `(+(pitch/ma.SR):ma.frac)~_` and the
  unrolled one-hot are verified bit-identical to the C++ kernel (Thesis II).

  This is the generated native primitive (the `ao.string` of the scanned-synthesis
  capstone) — parametric in N, portable Faust (Thesis I.5)."
  ([n] (string-faust n default-coeffs))
  ([n {:keys [P1 P2 P3 P4]}]
   (let [ps    (str/join "," (map #(str "p" %) (range n)))
         os-   (str/join "," (map #(str "o" %) (range n)))
         xs    (str/join "," (map #(str "x" %) (range n)))
         terms (str/join " + " (map #(str "x" % "*(idx==" % ")") (range n)))
         cell  (fn [i]
                 (let [l     (mod (dec i) n)
                       r     (mod (inc i) n)
                       force (if (zero? i) (str " + " (fnum P4) "*exc") "")]
                   (str "    o" i " = " (fnum P1) "*p" i
                        " + " (fnum P2) "*(p" l "+p" r ")"
                        " + " (fnum P3) "*(p" i "')" force ";")))
         cells (str/join "\n" (map cell (range n)))]
     (str "(%{exc} : string) : scan\n"
          "with {\n"
          "  phase = (+(%{pitch}/ma.SR) : ma.frac) ~ _;\n"
          "  idx = int(phase * " n ");\n"
          "  scan(" xs ") = " terms ";\n"
          "  update(" ps ",exc) = " os- "\n"
          "  with {\n" cells "\n  };\n"
          "  string = update ~ si.bus(" n ");\n"
          "}"))))

;; ---------------------------------------------------------------------------
;; Patches — the generated source flows through the `faust` escape (Thesis I.5
;; affordance). Same call site at any N; here N=16 (primary) and N=8.
;; ---------------------------------------------------------------------------
(defpatch! scanned-string
  {:params {:pitch {:range [20.0 2000.0] :default 110.0 :unit :hz}}}
  (let [exc   (audio-in)
        pitch (param :pitch)
        out   (faust (string-faust 16) {:exc exc :pitch pitch})]
    (output out)))

(defpatch! scanned-string-8
  {:params {:pitch {:range [20.0 2000.0] :default 110.0 :unit :hz}}}
  (let [exc   (audio-in)
        pitch (param :pitch)
        out   (faust (string-faust 8) {:exc exc :pitch pitch})]
    (output out)))

;; ---------------------------------------------------------------------------
;; THESIS II — the SAME call site, backed by a C++ FOREIGN FUNCTION.
;; ---------------------------------------------------------------------------
;; The entire N-mass string + scan is `cpp/ffi/scanned_string_ffi.cpp`, called
;; once per sample via Faust `ffunction` (ssn_tick(exc, pitch, sr) → sample). The
;; mass-spring state lives in C++, not in a Faust `~` recursion. Same algorithm +
;; coefficients as the generated-Faust form above, so the two can be spectrally
;; compared (Thesis II.5 oracle — needs the kernel linked into compile-to-clap).
;;
;; FINDINGS: (1) Faust ffunction is scalar/stateless — the kernel holds the N-mass
;; state as a single global instance (single-voice / non-reentrant); per-instance
;; multi-voice is a kairos-grid GridModule (the production form). (2) `validate`
;; (faust -lang cpp) confirms the ffunction-wired Faust compiles, but does NOT
;; link/run the C++ — the running spectral comparison is Thesis II.5.
(defpatch! scanned-string-cpp
  {:params {:pitch {:range [20.0 2000.0] :default 110.0 :unit :hz}}}
  (let [exc   (audio-in)
        pitch (param :pitch)
        out   (faust
               "ssn_tick(%{exc}, %{pitch}, ma.SR)
     with {
       ssn_tick = ffunction(float ssn_tick(float, float, float), \"scanned_string_ffi.h\", \"\");
     }"
               {:exc exc :pitch pitch})]
    (output out)))
