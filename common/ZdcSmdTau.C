#ifndef MACRO_ZDCSMDTAU_C
#define MACRO_ZDCSMDTAU_C

#include <map>

// Fixed FermiExp decay time (in samples) for the ZDC SMD strips, keyed by ZDC tower index:
// 18-32 north SMD (8 horizontal, 7 vertical strips), 36-50 south SMD. ZDC modules, vetoes and analog sums are not listed and keep tau free.
// Values = mean fitted tau per strip from clean in-time pulses (ZDC SMD waveform study, Dec 2026). North and south differ (about 2.0 and 1.5),
// and each strip's pulse shape is the same in Run 2024 p+p and Run 2025 p+p, O+O and Au+Au.
// North strips 23, 24, 25 are not listed (0 below) and keep tau free: their tail is long in Run 2025 (tau 2.3-3.1) but not in Run 2024 p+p
// (1.8-2.6, strip 23 changing through the run), so no single value holds.
// CaloWaveformFitting keeps tau free for any pulse with a saturated sample.
inline std::map<int, double> ZdcSmdFixedTau()
{
  const double tau[30] = {1.98, 2.00, 2.01, 1.90, 1.94, 0.00, 0.00, 0.00, 1.93, 1.95, 2.04, 1.98, 2.00, 2.03, 1.94,   // towers 18-32
                          1.53, 1.48, 1.48, 1.51, 1.51, 1.55, 1.51, 1.57, 1.52, 1.54, 1.49, 1.54, 1.59, 1.59, 1.62};  // towers 36-50
  std::map<int, double> m;
  for (int i = 0; i < 15; ++i)
  {
    if (tau[i] > 0)
    {
      m[18 + i] = tau[i];
    }
    if (tau[15 + i] > 0)
    {
      m[36 + i] = tau[15 + i];
    }
  }
  return m;
}

#endif
