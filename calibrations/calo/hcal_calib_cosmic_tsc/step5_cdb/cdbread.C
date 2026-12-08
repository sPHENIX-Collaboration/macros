// cdbread.C <table> <first> <last>: read back every file of a cdbmake.py table and compare with the table, max |file/table - 1| (C) and status mismatches (S). 2026-12-02.
#include <cdbobjects/CDBTTree.h>
#include <calobase/TowerInfoDefs.h>
R__LOAD_LIBRARY(libcdbobjects.so)
R__LOAD_LIBRARY(libcalo_io.so)
void cdbread(const char* table, int first = 0, int last = 1000000000)
{
  std::ifstream in(table); std::string line; int n = 0, k = -1, nmis = 0; double worst = 0;
  while (std::getline(in, line))
  {
    if (++k < first || k >= last) continue;
    std::istringstream s(line); std::string kind, det, out; int run, icm, trun; double tm; s >> kind >> det >> run >> icm >> tm >> trun >> out;
    CDBTTree t(out); t.LoadCalibrations();
    if (t.GetSingleIntValue("run") != run) ++nmis;
    for (int i = 0; i < 1536; ++i)
    {
      unsigned int key = TowerInfoDefs::encode_hcal(i / 64, i % 64);
      if (kind == "C") { double v; s >> v; double r = t.GetFloatValue(key, det + "_calib_ADC_to_ETower"); if (v > 0) worst = std::max(worst, std::fabs(r / v - 1)); else if (r != 0) worst = 1; }
      else { int v; s >> v; if (t.GetIntValue(key, "status") != v) ++nmis; }
    }
    ++n;
  }
  printf("cdbread read %d files, max |file/table - 1| = %.2e, mismatches %d\n", n, worst, nmis);
}
