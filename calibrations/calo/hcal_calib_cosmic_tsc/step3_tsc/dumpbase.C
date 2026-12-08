// dumpbase.C: dump the tower constants of calibration files (CDBTTree, tree "Multiple", key IID = ieta << 16 | iphi) as text: label then 1536 values (ieta * 64 + iphi).
// list file lines: label path. The float branch is the first one whose name starts with F (FHCALOUT_calib_ADC_to_ETower, Fohcal_cosmic_calibration, ...); its name is printed.
void dumpbase(const char* list, const char* out)
{
  std::ifstream in(list); std::string lab, path; FILE* o = fopen(out, "w");
  while (in >> lab >> path)
  {
    TFile* F = TFile::Open(path.c_str()); if (!F || F->IsZombie()) { printf("MISSING %s %s\n", lab.c_str(), path.c_str()); continue; } TTree* t = (TTree*) F->Get("Multiple"); if (!t) { printf("NO TREE %s\n", path.c_str()); continue; }
    TString bn; TIter it(t->GetListOfBranches()); TObject* b; while ((b = it())) { TString n = b->GetName(); if (n.BeginsWith("F")) { bn = n; break; } }
    float v; int id; t->SetBranchAddress(bn, &v); t->SetBranchAddress("IID", &id); std::vector<double> c(1536, 0.); int n = 0;
    for (Long64_t i = 0; i < t->GetEntries(); ++i) { t->GetEntry(i); int e = id >> 16, p = id & 0xffff; if (e >= 0 && e < 24 && p >= 0 && p < 64) { c[e * 64 + p] = v; ++n; } }
    double s = 0; int k = 0; for (double x : c) if (x > 0) { s += x; ++k; } printf("%s %s branch %s entries %d positive %d mean %.6g\n", lab.c_str(), path.c_str(), bn.Data(), n, k, k ? s / k : 0.);
    fprintf(o, "%s", lab.c_str()); for (double x : c) fprintf(o, " %.7g", x); fprintf(o, "\n"); F->Close();
  }
  fclose(o);
}
