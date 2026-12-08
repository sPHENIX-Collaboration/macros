// qarun4.C (2026-12-07): qarun.C with the proposed global bad-tower map of the dataset (range = its run range in the file name)
// qarun.C(dst, prop, out, swap): stock build, MbdReco, per-run status and calibration files of tag v20261206 (set_directURL), HitQA. (2026-12-06)
#include <fun4all/Fun4AllServer.h>
#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllUtils.h>
#include <phool/recoConsts.h>
#include <caloreco/CaloTowerStatus.h>
#include <caloreco/CaloTowerCalib.h>
#include <mbd/MbdReco.h>
#include <format>
#include "HitQAMod.C"
R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libcalo_reco.so)
R__LOAD_LIBRARY(libffarawobjects.so)
R__LOAD_LIBRARY(libmbd.so)
void qarun4(const std::string &dst, const std::string &prop, const std::string &out, int swap, const std::string &range)
{
  int run = Fun4AllUtils::GetRunSegment(dst).first;
  Fun4AllServer *se = Fun4AllServer::instance(); se->Verbosity(0);
  recoConsts *rc = recoConsts::instance(); rc->set_StringFlag("CDB_GLOBALTAG", "newcdbtag"); rc->set_uint64Flag("TIMESTAMP", run);
  Fun4AllInputManager *in = new Fun4AllDstInputManager("DST"); in->AddFile(dst); se->registerInputManager(in);
  se->registerSubsystem(new MbdReco());
  if (swap) se->registerSubsystem(new SwapPairs());
  const char *det[2] = {"HCALIN", "HCALOUT"};
  for (int d = 0; d < 2; ++d)
  {
    CaloTowerStatus *st = new CaloTowerStatus(std::string(det[d]) + "STATUS"); st->set_detector_type(d ? CaloTowerDefs::HCALOUT : CaloTowerDefs::HCALIN);
    st->set_directURL_hotMap(std::format("{}/status/{}_BadTowerMap_{}.root", prop, det[d], run)); st->set_directURL_globalHotMap(std::format("{}/global/{}_GlobalBadTowerMap_{}.root", prop, det[d], range)); se->registerSubsystem(st);
    CaloTowerCalib *ca = new CaloTowerCalib(std::string(det[d]) + "CALIB"); ca->set_detector_type(d ? CaloTowerDefs::HCALOUT : CaloTowerDefs::HCALIN);
    ca->set_directURL(std::format("{}/calib/{}_calib_ADC_to_ETower_{}.root", prop, det[d], run)); se->registerSubsystem(ca);
  }
  se->registerSubsystem(new HitQA(out));
  se->run(0); se->End();
}
