// stretch3.C (2026-12-07): stretch2.C with the half-height state of each tower in each run applied as a factor of exactly 2 on the energy (st_<tag>.txt), unclear tower-runs left out.
// stretch2.C: stretch.C made general for the other datasets (2026-12-01). Arguments: run list, spectra folder, output, mode (0 proposal, 5 closure), dataset tag (pp24, pp25, OO),
//   C_mu period index (0 pp24, 1 AuAu24, 2 AuAu25, 3 pp25, 4 OO), block boundaries as "r1,r2,..." (first run of each later block; at most 7 blocks, written as e1..e7).
//   Base constants per run from base_dump.txt, labels <tag>_<OH|IH>_<cosmic run>: a run uses the last cosmic run not after it (the first one if it is earlier), as in the group's macros.
//   Sector temperatures from ../../physT/tsec_all.txt (run, hb det, T calorimeter, n sensors, 32 sectors). TSC for mode 5 from tsc_table_<tag>.txt.
// stretch.C (original header): Au+Au 2025 tower spectra under the PROPOSED calibration, summed per clock-phase period, for the tower slope (TSC) fit.
// The calibration group's per-run tower histograms (out_<run>.root) are in energy = ADC x cos67467(tower), one fixed cosmic file.
// Proposed energy = ADC x C_mu(tower, Au+Au 2025) x F(T), F = exp(+a (T_sector(run) - 21 C)), a = 0.0370 (OHCal), 0.0361 (IHCal).
// So the energy axis of each tower in each run is multiplied by r = C_mu x F / cos67467 and the content is shared among the new bins in proportion to the overlap.
// mode 3: as mode 0, with the halves taken from half_rate.txt (run, 0 = low collision rate, 1 = high, split at the median MBD rate of each period) instead of even and odd run numbers.
// mode 4: as mode 0, with C_mu from the cosmics of the same clock-phase group (cmu2_<det>.txt: column E1-E3 for runs below 73817, column E4-E7 from 73817).
// mode 5: closure. As mode 0 and divided by the TSC of the tower in its clock-phase period (tsc_table.txt): energy = ADC x C_mu x F(T) / TSC. Also writes, per run, the 32 sector spectra of each calorimeter (300 bins of 10 MeV,
//         switching, chimney / support and IHCal dead-region towers left out) to <out>_sec.f32 with index <out>_sec.idx (run cal), for the run-by-run check.
// mode 0: r as above (proposal). mode 1: r = 1 (spectra as they are, the earlier chain's input, as a control). mode 2: C_mu / cos67467 without F(T).
// Output per period j = 1..7 and half h = A (even run number), B (odd): <out>_e<j><h>.root with tower histograms hcal_in/out_eta_<i>_phi_<p> (500 bins of 10 MeV)
// and the ring histograms hcalin/hcalout_eta_<i> (i = 24: all towers), the objects LiteCaloEval::Get_Histos reads.
void stretch3(const char* runlist, const char* dir, const char* out, int mode, const char* tag, int icm, const char* bounds)
{
  const int NB = 500; const double EMAX = 5.0; const double A[2] = {0.0361, 0.0370}; const char* pre[2] = {"hcal_in", "hcal_out"}; const char* ring[2] = {"hcalin", "hcalout"}; const char* cmf[2] = {"cmu_HCALIN.txt", "cmu_HCALOUT.txt"};
  std::vector<int> ED; { std::istringstream bs(bounds); std::string tk; while (std::getline(bs, tk, ',')) if (tk.size()) ED.push_back(atoi(tk.c_str())); }
  // C_mu, Au+Au 2025 column (third period)
  std::vector<double> tsc[2][7]; if (mode == 5) { std::ifstream in(Form("tsc_table_%s.txt", tag)); std::string l; while (std::getline(in, l)) { if (l[0] == '#') continue; std::istringstream s(l); int d, j; s >> d >> j; tsc[d][j - 1].assign(1536, 1.); for (auto& x : tsc[d][j - 1]) s >> x; } }
  FILE* fs = mode == 5 ? fopen(Form("%s_sec.f32", out), "wb") : 0; FILE* fi = mode == 5 ? fopen(Form("%s_sec.idx", out), "w") : 0;
  const int SWT[2][12][2] = {{{7, 25}, {7, 51}, {8, 32}, {8, 52}, {11, 52}, {15, 63}, {21, 49}, {8, 1}, {0, 18}, {-1, -1}, {-1, -1}, {-1, -1}}, {{1, 50}, {1, 57}, {3, 33}, {6, 42}, {7, 33}, {13, 34}, {14, 45}, {15, 20}, {15, 23}, {16, 17}, {16, 20}, {16, 54}}};
  // 2026-12-07 half-height states (st_<tag>.txt: cal tower run state, in the labels of the spectra; 1 = low state, energy x 2 exactly; 2 = unclear, tower left out of this run)
  std::map<long, int> stt; { std::ifstream in(Form("st_%s.txt", tag)); int d, t, r, q; while (in >> d >> t >> r >> q) stt[((long) r * 2 + d) * 1536 + t] = q; } printf("states read: %zu tower-runs\n", stt.size());
  std::map<int, int> hf; if (mode == 3) { std::ifstream in("half_rate.txt"); int r, h; double x; while (in >> r >> h >> x) hf[r] = h; }
  std::vector<double> cmu[2], cmb[2]; if (mode == 4) for (int d = 0; d < 2; ++d) { cmu[d].assign(1536, 0); cmb[d].assign(1536, 0); std::ifstream in(d ? "cmu2_HCALOUT.txt" : "cmu2_HCALIN.txt"); std::string l; while (std::getline(in, l)) { if (l[0] == '#') continue; std::istringstream s(l); int e, p; double a, b; s >> e >> p >> a >> b; cmu[d][e * 64 + p] = a; cmb[d][e * 64 + p] = b; } }
  if (mode != 4) for (int d = 0; d < 2; ++d) { cmu[d].assign(1536, 0); std::ifstream in(cmf[d]); std::string l; while (std::getline(in, l)) { if (l[0] == '#') continue; std::istringstream s(l); int e, p; s >> e >> p; double v[15]; for (int k = 0; k < 15; ++k) s >> v[k]; cmu[d][e * 64 + p] = v[3 * icm]; } }
  // base constants of the spectra, per cosmic run
  std::map<int, std::vector<double>> base[2]; { std::ifstream in("base_dump.txt"); std::string l; while (std::getline(in, l)) { std::istringstream s(l); std::string nm; s >> nm; std::string pre2 = std::string(tag) + "_"; if (nm.compare(0, pre2.size(), pre2) != 0) continue; int d = nm.compare(pre2.size(), 2, "OH") == 0 ? 1 : 0; int r = atoi(nm.substr(pre2.size() + 3).c_str()); std::vector<double> v(1536); for (auto& x : v) s >> x; base[d][r] = v; } }
  auto basefor = [&](int d, int run) -> const std::vector<double>& { auto it = base[d].upper_bound(run); if (it != base[d].begin()) --it; return it->second; };
  // sector temperatures (hb det 0 = OHCal, 1 = IHCal)
  std::map<int, std::vector<double>> ts[2]; { std::ifstream in("../../physT/tsec_all.txt"); std::string l; while (std::getline(in, l)) { std::istringstream s(l); int r, hd, ng; double tc; s >> r >> hd >> tc >> ng; std::vector<double> v(32); for (auto& x : v) s >> x; ts[hd == 0 ? 1 : 0][r] = v; } }
  std::vector<float> acc(7 * 2 * 2 * 1536 * NB, 0.f); auto ix = [&](int j, int h, int d, int t) { return (size_t) (((j * 2 + h) * 2 + d) * 1536 + t) * NB; }; std::vector<int> nrun(14, 0);
  std::ifstream rl(runlist); int run; FILE* lg = fopen(Form("%s.log", out), "w");
  while (rl >> run)
  {
    if (mode != 1 && (!ts[0].count(run) || !ts[1].count(run))) { fprintf(lg, "%d no temperature\n", run); continue; }
    TFile f(Form("%s/out_%d.root", dir, run)); if (f.IsZombie()) { fprintf(lg, "%d no file\n", run); continue; }
    int j = 0; for (size_t k = 0; k < ED.size() && k < 6; ++k) if (run >= ED[k]) j = k + 1; const std::vector<double>* cosv[2] = {&basefor(0, run), &basefor(1, run)}; int h = run % 2; if (mode == 3) { if (!hf.count(run)) { fprintf(lg, "%d no rate\n", run); continue; } h = hf[run]; } ++nrun[j * 2 + h];
    std::vector<float> sec(2 * 32 * 300, 0.f);
    for (int d = 0; d < 2; ++d) for (int e = 0; e < 24; ++e) for (int p = 0; p < 64; ++p)
    {
      int t = e * 64 + p; TH1* hh = (TH1*) f.Get(Form("%s_eta_%d_phi_%d", pre[d], e, p)); if (!hh) continue; double r = 1;
      if (mode != 1) { double cm = (mode == 4 && run >= 73817) ? cmb[d][t] : cmu[d][t]; if ((*cosv[d])[t] <= 0 || cm <= 0) continue; r = cm / (*cosv[d])[t]; if (mode != 2) r *= exp(A[d] * (ts[d][run][p / 4 + 16 * (e / 12)] - 21.0)); if (mode == 5 && tsc[d][j].size() && tsc[d][j][t] > 0) r /= tsc[d][j][t]; }
      { auto it = stt.find(((long) run * 2 + d) * 1536 + t); if (it != stt.end()) { if (it->second == 2) continue; if (it->second == 1 && mode != 1) r *= 2.; } }
      int n = hh->GetNbinsX(); double w = hh->GetXaxis()->GetBinWidth(1); std::vector<double> cum(n + 1, 0.); for (int b = 1; b <= n; ++b) cum[b] = cum[b - 1] + hh->GetBinContent(b);
      auto C = [&](double x) { double u = x / w; if (u <= 0) return 0.; if (u >= n) return cum[n]; int i = (int) u; return cum[i] + (u - i) * (cum[i + 1] - cum[i]); };
      float* a = &acc[ix(j, h, d, t)]; double c0 = 0; bool use = !(((e <= 4) || (e >= 21)) && p >= 12 && p <= 20) && !(d == 0 && (((p >= 40 && p <= 43) && e <= 11) || ((p >= 52 && p <= 53) && e >= 12))); for (int q = 0; q < 12; ++q) if (SWT[d][q][0] == e && SWT[d][q][1] == p) use = false;
      for (int b = 0; b < NB; ++b) { double c1 = C((b + 1) * EMAX / NB / r); a[b] += c1 - c0; if (fs && use && b < 300) sec[(d * 32 + p / 4 + 16 * (e / 12)) * 300 + b] += c1 - c0; c0 = c1; }
    }
    if (fs) { fwrite(sec.data(), sizeof(float), sec.size(), fs); fprintf(fi, "%d\n", run); }
    fprintf(lg, "%d period %d half %d\n", run, j + 1, h);
  }
  fclose(lg); if (fs) { fclose(fs); fclose(fi); }
  for (int j = 0; j < 7; ++j) for (int h = 0; h < 2; ++h)
  {
    if (!nrun[j * 2 + h]) continue; TFile o(Form("%s_e%d%c.root", out, j + 1, h ? 'B' : 'A'), "RECREATE");
    for (int d = 0; d < 2; ++d)
    {
      TH1F hall(Form("%s_eta_24", ring[d]), "", NB, 0, EMAX);
      for (int e = 0; e < 24; ++e)
      {
        TH1F hr(Form("%s_eta_%d", ring[d], e), "", NB, 0, EMAX);
        for (int p = 0; p < 64; ++p) { TH1F ht(Form("%s_eta_%d_phi_%d", pre[d], e, p), "", NB, 0, EMAX); float* a = &acc[ix(j, h, d, e * 64 + p)]; for (int b = 0; b < NB; ++b) ht.SetBinContent(b + 1, a[b]); ht.Sumw2(false); hr.Add(&ht); ht.Write(); }
        hall.Add(&hr); hr.Write();
      }
      hall.Write();
    }
    o.Close();
  }
}
