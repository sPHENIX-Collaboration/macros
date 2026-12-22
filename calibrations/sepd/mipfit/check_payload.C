// check_payload.C(mpv, ref) -- read back a SEPD_NMIP_CALIB payload (MPV per channel index, field sepd_calib)
// and check it:
//   - all 744 channels are present (CDBTTree returns NaN for a missing key)
//   - every value is finite and >= 0 (0 = no constant)
//   - optional: identical to a reference payload of the same layout
// Prints the channels set to 0 and returns the number of problems (0 = good).
#include <cdbobjects/CDBTTree.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

#include <Rtypes.h> // for R__LOAD_LIBRARY macro

R__LOAD_LIBRARY(libcdbobjects.so)

int check_payload(const std::string &mpv, const std::string &ref = "", const std::string &field = "sepd_calib")
{
  CDBTTree c(mpv);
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
    const float v = c.GetFloatValue(ch, field);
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
      const float rv = r->GetFloatValue(ch, field);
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
  std::cout << mpv << ": 744 channels, " << nProblems << " problems, " << nZero << " zero:" << zeros << std::endl;
  if (nZero < 744)
  {
    std::cout << "  non-zero MPV range " << vmin << " - " << vmax << " ADC" << std::endl;
  }
  if (r)
  {
    std::cout << "  vs " << ref << ": " << nMismatch << " mismatches" << std::endl;
  }
  delete r;
  return nProblems + nMismatch;
}
