// Fun4All_SEpdMipFit.C -- fit the MIP peak of every sEPD tile and write the calibration payloads.
// Input: one file with the per-tile ADC spectra of a run (the fill-step outputs merged with hadd).
//
// Fit settings:
//   - Evan Croft's default fit: a joint Landau x Gaussian fit of up to 4 MIP peaks, fit range about 0.8 to 3.5
//     times the 1-MIP peak position.
//   - Ring check: each tile's mean signal in units of its fitted MPV is compared with the median of the
//     other tiles in the same ring. If the ratio is outside 0.6-1.6 (fit on the wrong peak), the fit is
//     retried on the other peak candidates.
//   - k fallback: tiles without a usable fit get a constant from neighbouring tiles in the same ring.
// Outputs in dir:
//   fitresults.root                     per-channel fit tree (status, MPV, ring check, k fallback, ...)
//   sepd_calib_<run>.root               calibration payload: 1/MPV per tower key (TowerInfoDefs::encode_epd),
//                                       field SEPD_calib_ADC_to_ETower (CaloTowerCalib convention); 0 = no constant
//   bad_channels_<run>.root             isNoCalib / isRecovered per tower key
//
//   root -l -b -q 'Fun4All_SEpdMipFit.C("merged.root",78894,"outdir")'
#include <fun4all/Fun4AllServer.h>
#include <sepdmipfit/SEpdMipFitter.h>

#include <TSystem.h>

R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libsepdmipfit.so)

void Fun4All_SEpdMipFit(const std::string &merged, int run, const std::string &dir)
{
  gSystem->mkdir(dir.c_str(), true);
  const std::string r = std::to_string(run);
  Fun4AllServer *se = Fun4AllServer::instance();
  se->Verbosity(0);
  SEpdMipFitter *fitter = new SEpdMipFitter();
  fitter->SetInputFileName(merged);
  fitter->SetOutputFileName(dir + "/fitresults.root");
  fitter->SetCDBFileName(dir + "/sepd_calib_" + r + ".root");
  fitter->SetBadChannelFileName(dir + "/bad_channels_" + r + ".root");
  // Evan Croft's default fit settings
  fitter->SetMinStatistics(1000);
  fitter->SetMinCalibrationFraction(0.70);
  fitter->SetMinTotalEntries(5000);
  fitter->SetJointMaxMip(4);
  fitter->SetJointHiFraction(3.5);
  fitter->SetJointLoFraction(0.8);
  fitter->SetJointBackground(false);
  // ring check (ratio to ring median within 0.6-1.6) and k fallback
  fitter->SetRingCheck(true, 0.6, 1.6);
  fitter->SetKFallback(true);
  fitter->SetRunNumber(run);
  se->registerSubsystem(fitter);
  se->run(1);
  se->End();
  delete se;
}
