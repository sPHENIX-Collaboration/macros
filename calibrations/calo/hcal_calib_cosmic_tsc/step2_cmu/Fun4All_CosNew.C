// Fun4All_CosNew.C: HCal cosmic muon spectra per tower in raw high-gain ADC from the NEW cosmic production only (dataset cosmics, tag ana588_pcdb004_v001).
// mode 0: input = fitted DST (DST_CALOFITTING, towers already built by the production)  -> HCalCosmics
// mode 1: input = event DSTs of seb16 and seb17 (list file, one file per line) -> tower build as in the production macro Fun4All_Hcal_Cosmics.C -> HCalCosmics
// No CDB energy calibration, no tower status. Cuts in ADC as in the 2024 HCal note: tower > 500, both phi neighbors > 500, eta-neighbor veto 350.
#include <litecaloeval/HCalCosmics.h>
#include <caloreco/CaloTowerBuilder.h>
#include <caloreco/CaloTowerDefs.h>
#include <caloreco/CaloWaveformProcessing.h>
#include <ffamodules/CDBInterface.h>
#include <ffamodules/FlagHandler.h>
#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllServer.h>
#include <fun4all/Fun4AllUtils.h>
#include <phool/recoConsts.h>
#include <TSystem.h>
#include <fstream>
R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libfun4allraw.so)
R__LOAD_LIBRARY(libcalo_reco.so)
R__LOAD_LIBRARY(libffamodules.so)
R__LOAD_LIBRARY(libLiteCaloEvalTowSlope.so)
void Fun4All_CosNew(int mode, int nEvents, const std::string &inlist, const std::string &outbase, int printtree = 0)
{
  Fun4AllServer *se = Fun4AllServer::instance(); se->Verbosity(0);
  recoConsts *rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", "pcdb004");
  std::ifstream in(inlist); std::string line; int iman = 0; bool first = true;
  while (std::getline(in, line))
  {
    if (line.empty() || line[0] == '#') continue;
    if (first) { rc->set_uint64Flag("TIMESTAMP", Fun4AllUtils::GetRunSegment(line).first); first = false; }
    Fun4AllInputManager *im = new Fun4AllDstInputManager("DSTin_" + std::to_string(iman++)); im->AddFile(line); se->registerInputManager(im);
  }
  if (mode == 1)
  {
    for (auto det : {CaloTowerDefs::HCALIN, CaloTowerDefs::HCALOUT})
    {
      CaloTowerBuilder *b = new CaloTowerBuilder(det == CaloTowerDefs::HCALIN ? "HCALINBUILDER" : "HCALOUTBUILDER");
      b->set_detector_type(det); b->set_processing_type(CaloWaveformProcessing::TEMPLATE);
      b->set_builder_type(CaloTowerDefs::kPRDFTowerv4);
      b->set_softwarezerosuppression(true, 200);
      se->registerSubsystem(b);
    }
  }
  for (std::string d : {"HCALIN", "HCALOUT"})
  {
    HCalCosmics *h = new HCalCosmics("cos_" + d, outbase + "_" + d + ".root");
    h->set_tower_threshold(500); h->set_vert_threshold(500); h->set_veto_threshold(350);
    h->HistBinWidth(32); h->Detector(d); h->TowerPrefix("TOWERS_"); h->RawDetector(d); h->RawTowerPrefix("TOWERS_");
    se->registerSubsystem(h);
  }
  if (printtree) { se->run(1); se->Print("NODETREE"); }
  se->run(nEvents); se->End();
  CDBInterface::instance()->Print();
  delete se; gSystem->Exit(0);
}
