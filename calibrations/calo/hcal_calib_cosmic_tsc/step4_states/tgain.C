// tgain.C (compiled, .L tgain.C+): coarse gain of EVERY tower in EVERY Au+Au 2025 physics run from collision data, for the half-height states and the tower status table.
// input: the calibration group's per-run tower histograms out_<run>.root (energy with one fixed cosmic file). For each run and calorimeter the reference is the sum of the towers of the same eta ring in that run.
// gain g of a tower: its spectrum N(E) is compared with the ring shape R(E / g), free normalization, Poisson chi2 on 20 MeV bins, window OHCal 0.6-2.5 GeV, IHCal 0.2-1.0 GeV,
// g scanned from 0.30 to 2.70 in steps of 0.02 (to 1.70 only until the first pass of 2026-12-01, too narrow for towers whose cos67467 constant was taken in the low state), refined with a parabola. A half-height tower in its low state gives g near 0.5 (or 2 when the constant belongs to the low state).
// output <out>.f32: per run 2 x 1536 x 2 floats (gain, counts in the window), calorimeter 0 = IHCal, 1 = OHCal; <out>.idx: run nev
#include <TFile.h>
#include <TH1.h>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstdio>
void tgain(const char* runlist, const char* dir, const char* out)
{
  // NB = 350 bins = 7 GeV: the ring reference must reach hi / g (150 bins = 3 GeV cut the model off for g below 0.83 and pulled low-state towers up, first two passes)
  const int NB = 350; const double BW = 0.02; const char* pre[2] = {"hcal_in", "hcal_out"}; const double lo[2] = {0.2, 0.6}, hi[2] = {1.0, 2.5};
  std::ifstream rl(runlist); int run; FILE* o = fopen(Form("%s.f32", out), "wb"); FILE* ix = fopen(Form("%s.idx", out), "w");
  while (rl >> run)
  {
    TFile f(Form("%s/out_%d.root", dir, run)); if (f.IsZombie()) continue; TH1* he = (TH1*) f.Get("h_event"); double nev = he ? he->Integral() : 0; std::vector<float> res(2 * 1536 * 2, 0.f);
    for (int d = 0; d < 2; ++d)
    {
      std::vector<std::vector<double>> T(1536, std::vector<double>(NB, 0.)); std::vector<std::vector<double>> R(24, std::vector<double>(NB, 0.));
      for (int e = 0; e < 24; ++e) for (int p = 0; p < 64; ++p)
      {
        TH1* h = (TH1*) f.Get(Form("%s_eta_%d_phi_%d", pre[d], e, p)); if (!h) continue; int nb = h->GetNbinsX(); double w = h->GetXaxis()->GetBinWidth(1); int k = (int) std::lround(BW / w);
        for (int b = 0; b < NB; ++b) { double s = 0; for (int q = b * k + 1; q <= (b + 1) * k && q <= nb; ++q) s += h->GetBinContent(q); T[e * 64 + p][b] = s; R[e][b] += s; }
      }
      int b0 = (int) std::lround(lo[d] / BW), b1 = (int) std::lround(hi[d] / BW);
      for (int e = 0; e < 24; ++e)
      {
        std::vector<double> cum(NB + 1, 0.); for (int b = 0; b < NB; ++b) cum[b + 1] = cum[b] + R[e][b];
        auto C = [&](double x) { double u = x / BW; if (u <= 0) return 0.; if (u >= NB) return cum[NB]; int i = (int) u; return cum[i] + (u - i) * (cum[i + 1] - cum[i]); };
        for (int p = 0; p < 64; ++p)
        {
          int t = e * 64 + p; double ny = 0; for (int b = b0; b < b1; ++b) ny += T[t][b]; res[(d * 1536 + t) * 2 + 1] = ny; if (ny < 200) continue;
          const int NK = 121; double best = 1e300; int kb = -1; std::vector<double> c2(NK);
          for (int k = 0; k < NK; ++k) { double g = 0.30 + 0.02 * k, sm = 0; std::vector<double> m(b1 - b0); for (int b = b0; b < b1; ++b) { m[b - b0] = C((b + 1) * BW / g) - C(b * BW / g); sm += m[b - b0]; }
            if (sm <= 0) { c2[k] = 1e300; continue; } double x = 0; for (int b = b0; b < b1; ++b) { double mm = m[b - b0] * ny / sm; double dd = T[t][b] - mm; x += dd * dd / (mm > 1 ? mm : 1); } c2[k] = x; if (x < best) { best = x; kb = k; } }
          double g = 0.30 + 0.02 * kb; if (kb > 0 && kb < NK - 1 && c2[kb - 1] < 1e299 && c2[kb + 1] < 1e299) { double a = c2[kb - 1] - 2 * c2[kb] + c2[kb + 1]; if (a > 0) g += 0.02 * 0.5 * (c2[kb - 1] - c2[kb + 1]) / a; }
          res[(d * 1536 + t) * 2] = g;
        }
      }
    }
    fwrite(res.data(), sizeof(float), res.size(), o); fprintf(ix, "%d %.0f\n", run, nev); fflush(ix);
  }
  fclose(o); fclose(ix);
}
