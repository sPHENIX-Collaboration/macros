// cdbwrite.C <table> <first> <last>: write rows [first, last) of a cdbmake.py table as CDBTTree files (2026-12-02), same key encoding as the calibration group's converter (TowerInfoDefs::encode_hcal).
// C rows: float field <DET>_calib_ADC_to_ETower (read by CaloTowerCalib). S rows: int field 'status' and float field <DET>_sigma = 0 (read by CaloTowerStatus as <DET>_BadTowerMap).
// Provenance as single values: run, period (0 p+p 2024 .. 4 O+O), T_sector_median, T_from_run (the run whose sector temperatures were used, = run unless it has none), version (20261202).
#include <cdbobjects/CDBTTree.h>
#include <calobase/TowerInfoDefs.h>
R__LOAD_LIBRARY(libcdbobjects.so)
R__LOAD_LIBRARY(libcalo_io.so)
void cdbwriteD(const char* table, int first = 0, int last = 1000000000)
{
  std::ifstream in(table); std::string line; int n = 0, k = -1;
  while (std::getline(in, line))
  {
    if (++k < first || k >= last) continue;
    std::istringstream s(line); std::string kind, det, out; int run, icm, trun; double tm; s >> kind >> det >> run >> icm >> tm >> trun >> out;
    CDBTTree t(out);
    for (int i = 0; i < 1536; ++i)
    {
      unsigned int key = TowerInfoDefs::encode_hcal(i / 64, i % 64);
      if (kind == "C") { double v; s >> v; t.SetFloatValue(key, det + "_calib_ADC_to_ETower", v); }
      else { int v; s >> v; t.SetIntValue(key, "status", v); t.SetFloatValue(key, det + "_sigma", 0.f); }
    }
    t.SetSingleIntValue("run", run); t.SetSingleIntValue("period", icm); t.SetSingleFloatValue("T_sector_median", tm); t.SetSingleIntValue("T_from_run", trun); t.SetSingleIntValue("version", 20261208);
    t.Commit(); t.CommitSingle(); t.WriteCDBTTree(); ++n;
  }
  printf("cdbwrite wrote %d files\n", n);
}
