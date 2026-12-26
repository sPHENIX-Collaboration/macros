// check_payload.C(calib, ref) -- read back an sEPD calibration payload written by SEpdMipFitter
// (1/MPV per tower key TowerInfoDefs::encode_epd(channel), field SEPD_calib_ADC_to_ETower) and check it:
//   - all 744 channels are present (CDBTTree returns NaN for a missing key)
//   - every value is finite and >= 0 (0 = no constant)
//   - optional: identical to a reference payload of the same layout
// Prints the channels set to 0 and returns the number of problems (0 = good).
#include <calobase/TowerInfoDefs.h>
#include <cdbobjects/CDBTTree.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

#include <Rtypes.h>  // for R__LOAD_LIBRARY macro

R__LOAD_LIBRARY(libcdbobjects.so)
R__LOAD_LIBRARY(libcalo_io.so)

int check_payload(const std::string &calib, const std::string &ref = "", const std::string &field = "SEPD_calib_ADC_to_ETower")
{
  CDBTTree c(calib);
  c.LoadCalibrations();
  CDBTTree *r = nullptr;
  if (!ref.empty())
  {
    r = new CDBTTree(ref);
    r->LoadCalibrations();
  }
  int nProblems = 0;
  int nZero = 0;
  int nMismatch = 0;
  double vmin = 1e30;
  double vmax = 0;
  std::string zeros;
  for (int ch = 0; ch < 744; ch++)
  {
    const int key = static_cast<int>(TowerInfoDefs::encode_epd(ch));
    const float v = c.GetFloatValue(key, field);
    if (!std::isfinite(v) || v < 0)
    {
      std::cout << "PROBLEM ch " << ch << ": value " << v << std::endl;
      nProblems++;
      continue;
    }
    if (v == 0)
    {
      nZero++;
      zeros += " " + std::to_string(ch);
    }
    else
    {
      vmin = std::min<double>(vmin, v);
      vmax = std::max<double>(vmax, v);
    }
    if (r)
    {
      const float rv = r->GetFloatValue(key, field);
      if (!(v == rv))
      {
        if (nMismatch < 10)
        {
          std::cout << "MISMATCH ch " << ch << ": " << v << " vs reference " << rv << std::endl;
        }
        nMismatch++;
      }
    }
  }
  std::cout << calib << ": 744 channels, " << nProblems << " problems, " << nZero << " zero:" << zeros << std::endl;
  if (nZero < 744)
  {
    std::cout << "  non-zero constants " << vmin << " - " << vmax << " (MPV " << 1 / vmax << " - " << 1 / vmin << " ADC)" << std::endl;
  }
  if (r)
  {
    std::cout << "  vs " << ref << ": " << nMismatch << " mismatches" << std::endl;
  }
  delete r;
  return nProblems + nMismatch;
}
