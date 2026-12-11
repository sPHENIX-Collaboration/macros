// check_prop.C(dst, propDir, nev): reconstruction check of the proposal files with the stock build (no patches).
// One DST_CALOFITTING segment; CaloTowerStatus reads <propDir>/status/<DET>_BadTowerMap_<run>.root and CaloTowerCalib reads
// <propDir>/calib/<DET>_calib_ADC_to_ETower_<run>.root, both through their set_directURL options.
// Prints the towers with status > 0 in the files against the towers flagged hot in the event, and, for two OHCal towers,
// calibrated energy / raw amplitude against the GeV per ADC in the file. Needs TowCheck.C in the same folder.
#include <fun4all/Fun4AllServer.h>
#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllUtils.h>
#include <phool/recoConsts.h>
#include <caloreco/CaloTowerStatus.h>
#include <caloreco/CaloTowerCalib.h>
#include <cdbobjects/CDBTTree.h>
#include <calobase/TowerInfoDefs.h>
#include <format>
#include "TowCheck.C"
R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libcalo_reco.so)
R__LOAD_LIBRARY(libcdbobjects.so)
void check_prop(const std::string &dst, const std::string &prop, int nev = 200)
{
  int run = Fun4AllUtils::GetRunSegment(dst).first;
  Fun4AllServer *se = Fun4AllServer::instance();
  recoConsts *rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", "newcdbtag");
  rc->set_uint64Flag("TIMESTAMP", run);
  Fun4AllInputManager *in = new Fun4AllDstInputManager("DST");
  in->AddFile(dst);
  se->registerInputManager(in);
  const char *det[2] = {"HCALIN", "HCALOUT"};
  for (int d = 0; d < 2; ++d)
  {
    CaloTowerStatus *st = new CaloTowerStatus(std::string(det[d]) + "STATUS");
    st->set_detector_type(d ? CaloTowerDefs::HCALOUT : CaloTowerDefs::HCALIN);
    st->set_directURL_hotMap(std::format("{}/status/{}_BadTowerMap_{}.root", prop, det[d], run));
    se->registerSubsystem(st);
    CaloTowerCalib *ca = new CaloTowerCalib(std::string(det[d]) + "CALIB");
    ca->set_detector_type(d ? CaloTowerDefs::HCALOUT : CaloTowerDefs::HCALIN);
    ca->set_directURL(std::format("{}/calib/{}_calib_ADC_to_ETower_{}.root", prop, det[d], run));
    se->registerSubsystem(ca);
  }
  TowCheck *tc = new TowCheck();
  tc->probe = {{16, 53}, {16, 54}};   // a normal tower and a half-height tower
  se->registerSubsystem(tc);
  for (int d = 0; d < 2; ++d)
  {
    CDBTTree t(std::format("{}/status/{}_BadTowerMap_{}.root", prop, det[d], run));
    t.LoadCalibrations();
    int n = 0;
    for (int ie = 0; ie < 24; ++ie)
      for (int ip = 0; ip < 64; ++ip)
        if (t.GetIntValue(TowerInfoDefs::encode_hcal(ie, ip), "status") > 0) ++n;
    std::cout << "FILE " << det[d] << " towers with status > 0: " << n << std::endl;
  }
  {
    CDBTTree t(std::format("{}/calib/HCALOUT_calib_ADC_to_ETower_{}.root", prop, run));
    t.LoadCalibrations();
    for (auto p : tc->probe) std::cout << "FILE HCALOUT (" << p.first << "," << p.second << ") GeV per ADC " << t.GetFloatValue(TowerInfoDefs::encode_hcal(p.first, p.second), "HCALOUT_calib_ADC_to_ETower") << std::endl;
  }
  se->run(nev);
  se->End();
}
