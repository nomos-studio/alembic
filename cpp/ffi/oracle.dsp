// SPDX-License-Identifier: EPL-2.0
// Thesis II.5 oracle — the Faust (Thesis I.5) scanned string, standalone.
// Mirrors examples.scanned-string/string-faust at N=16 (audio-in excitation,
// pitch hslider). run_oracle.sh compiles this and the C++ kernel (Thesis II),
// runs both with an identical pluck, and FFT-compares — asserting equivalence.
import("stdfaust.lib");
process = (_ : string) : scan
with {
  pitch = hslider("pitch", 110.0, 20.0, 2000.0, 0.01);
  phase = (+(pitch/ma.SR) : ma.frac) ~ _;
  idx = int(phase * 16);
  scan(x0,x1,x2,x3,x4,x5,x6,x7,x8,x9,x10,x11,x12,x13,x14,x15) =
    x0*(idx==0) + x1*(idx==1) + x2*(idx==2) + x3*(idx==3) + x4*(idx==4)
  + x5*(idx==5) + x6*(idx==6) + x7*(idx==7) + x8*(idx==8) + x9*(idx==9)
  + x10*(idx==10) + x11*(idx==11) + x12*(idx==12) + x13*(idx==13)
  + x14*(idx==14) + x15*(idx==15);
  update(p0,p1,p2,p3,p4,p5,p6,p7,p8,p9,p10,p11,p12,p13,p14,p15,exc) =
    o0,o1,o2,o3,o4,o5,o6,o7,o8,o9,o10,o11,o12,o13,o14,o15
  with {
    o0 = 1.99068488*p0 + 0.00449861*(p15+p1) + -0.99969110*(p0') + 0.08997220*exc;
    o1 = 1.99068488*p1 + 0.00449861*(p0+p2) + -0.99969110*(p1');
    o2 = 1.99068488*p2 + 0.00449861*(p1+p3) + -0.99969110*(p2');
    o3 = 1.99068488*p3 + 0.00449861*(p2+p4) + -0.99969110*(p3');
    o4 = 1.99068488*p4 + 0.00449861*(p3+p5) + -0.99969110*(p4');
    o5 = 1.99068488*p5 + 0.00449861*(p4+p6) + -0.99969110*(p5');
    o6 = 1.99068488*p6 + 0.00449861*(p5+p7) + -0.99969110*(p6');
    o7 = 1.99068488*p7 + 0.00449861*(p6+p8) + -0.99969110*(p7');
    o8 = 1.99068488*p8 + 0.00449861*(p7+p9) + -0.99969110*(p8');
    o9 = 1.99068488*p9 + 0.00449861*(p8+p10) + -0.99969110*(p9');
    o10 = 1.99068488*p10 + 0.00449861*(p9+p11) + -0.99969110*(p10');
    o11 = 1.99068488*p11 + 0.00449861*(p10+p12) + -0.99969110*(p11');
    o12 = 1.99068488*p12 + 0.00449861*(p11+p13) + -0.99969110*(p12');
    o13 = 1.99068488*p13 + 0.00449861*(p12+p14) + -0.99969110*(p13');
    o14 = 1.99068488*p14 + 0.00449861*(p13+p15) + -0.99969110*(p14');
    o15 = 1.99068488*p15 + 0.00449861*(p14+p0) + -0.99969110*(p15');
  };
  string = update ~ si.bus(16);
};
