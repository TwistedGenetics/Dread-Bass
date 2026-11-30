// Alias measurement for Dread Bass: each mode on a held note at 48 kHz with
// modulation off (no knock, pluck, sub, drive, EG), worst folded harmonic in
// dBc (see alias.h). High C (C6, 1046.5 Hz) and C4 (261.6 Hz), plus the
// per-voice CPU time with 8 voices on high notes (desktop, relative only).
//
// Build & run:  ./test/run.sh  (or c++ -O2 -std=c++17 -I core test/alias.cc)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include "alias.h"
#include "dreadbass.h"

using namespace dread;
typedef Params P;

static std::vector<float> render(int mode, int timbre, int chr, float note, int len) {
  DreadBass1 e;
  e.init();
  const int v[P::kNumParams] = {timbre, 0, mode, chr, 0, 0, 0, 0, 0, 1000, 1, 0, 0};
  for (int i = 0; i < P::kNumParams; ++i) e.setParam(i, v[i]);
  e.setNote(0, note);
  e.noteOn(0, true);
  const int skip = 48000;
  std::vector<float> x(skip + len);
  for (int a = 0; a < skip + len; a += 64) e.render(&x[a], 64);
  return std::vector<float>(x.begin() + skip, x.end());
}

int main() {
  int bad = 0;
  printf("== aliasing: worst folded harmonic, dBc (48 kHz, modulation off) ==\n");
  struct M { const char *name; int mode, timbre, chr; };
  const M modes[] = {{"DREAD", P::kDread, 1023, 0}, {"DONK", P::kDonk, 1023, 0},
                     {"GROWL", P::kGrowl, 700, 0}, {"HOOVER", P::kHoover, 0, 0}};
  for (const M &m : modes)
    for (float note : {84.f, 60.f}) {
      const double f = 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
      // HOOVER's two pulses are 4 cents apart: a longer window tells them apart
      const bool two = m.mode == P::kHoover;
      const std::vector<float> x = render(m.mode, m.timbre, m.chr, note, two ? 1 << 18 : 1 << 15);
      std::vector<double> fs;
      if (two) {
        fs.push_back(alias::findFund(x, f * std::pow(2.0, -2.0 / 1200.0), 48000, nullptr, 0.0009));
        fs.push_back(alias::findFund(x, f * std::pow(2.0, 2.0 / 1200.0), 48000, nullptr, 0.0009));
      } else {
        fs.push_back(alias::findFund(x, f, 48000));
      }
      const double d = alias::worstFold(x, fs, 48000);
      // GROWL is FM (sines): measured, not held to it
      const bool ok = m.mode == P::kGrowl || d < -90.0;
      if (!ok) ++bad;
      printf("  %-6s note %3d (%7.1f Hz): %7.1f dBc  %s\n", m.name, (int)note, f, d, ok ? "ok" : "FAIL");
    }

  printf("== speed, 8 voices on high notes (desktop, relative only) ==\n");
  for (const M &m : modes) {
    DreadBass4 e4[2];
    for (auto &e : e4) {
      e.init();
      const int v[P::kNumParams] = {700, 25, m.mode, 60, 55, 0, 50, 0, 0, 300, 1, 0, 0};
      for (int i = 0; i < P::kNumParams; ++i) e.setParam(i, v[i]);
      for (int j = 0; j < 4; ++j) { e.setNote(j, 72.f + 3 * j); e.noteOn(j, true); }
    }
    v4f buf[kMaxBlock];
    const int blocks = 20000;
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) {
      e4[0].render(buf, 64);
      e4[1].render(buf, 64);
    }
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    printf("  %-6s %.2f us per 64-sample buffer\n", m.name, us / blocks);
  }
  printf(bad ? "FAILED (%d)\n" : "aliasing ok\n", bad);
  return bad ? 1 : 0;
}
