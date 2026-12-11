#ifndef FUN4ALL_YEAR1_C
#define FUN4ALL_YEAR1_C

#include <caloreco/CaloTowerBuilder.h>
#include <caloreco/CaloTowerCalib.h>
#include <caloreco/CaloTowerStatus.h>
#include <caloreco/CaloWaveformProcessing.h>

#include <ffamodules/CDBInterface.h>
#include <ffamodules/FlagHandler.h>
#include <ffamodules/HeadReco.h>
#include <ffamodules/SyncReco.h>

#include <fun4allraw/Fun4AllPrdfInputManager.h>

#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllDstOutputManager.h>
#include <fun4all/Fun4AllInputManager.h>
#include <fun4all/Fun4AllRunNodeInputManager.h>
#include <fun4all/Fun4AllServer.h>
#include <fun4all/Fun4AllUtils.h>
#include <fun4all/SubsysReco.h>

#include <phool/recoConsts.h>

#include <calovalid/CaloValid.h>

#include <litecaloeval/HCalCosmics.h>

R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libfun4allraw.so)
R__LOAD_LIBRARY(libcalo_reco.so)
R__LOAD_LIBRARY(libcentrality.so)
R__LOAD_LIBRARY(libffamodules.so)
R__LOAD_LIBRARY(libLiteCaloEvalTowSlope.so)

void Fun4All_HCalCosmicsSim(int nEvents = 0, 
                   const std::string &fname = "dst_list.list",
                   const std::string& outfile_hist1= "hist_ohcal.root",
                   const std::string& outfile_hist2= "hist_ihcal.root")
{
  Fun4AllServer *se = Fun4AllServer::instance();
  se->Verbosity(0);
  recoConsts *rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", "ProdA_2024");
  rc->set_uint64Flag("TIMESTAMP", 47289);
  CDBInterface::instance()->Verbosity(0);
  FlagHandler *flag = new FlagHandler();
  se->registerSubsystem(flag);

  HCalCosmics *wt2 = new HCalCosmics("HCalCalib_HCALIN",outfile_hist2);
  wt2->set_tower_threshold(0.2498); //500*0.0004996=0.2498
  wt2->set_vert_threshold(0.2498); //500*0.0004996=0.2498
  wt2->set_veto_threshold(0.17486); //350*0.0004996=0.17486
  wt2->HistBinWidth(0.01);
  wt2->Detector("HCALIN");
  wt2->TowerPrefix("TOWERSWAVEFORM_CALIB_");
  se->registerSubsystem(wt2);

  HCalCosmics *wt3 = new HCalCosmics("HCalCosmics_HCALOUT",outfile_hist1);
  wt3->set_tower_threshold(1.665); //500*0.00333=1.665 
  wt3->set_vert_threshold(1.665); //500*0.00333=1.665
  wt3->set_veto_threshold(1.1655); //350*0.00333=1.1655
  wt3->HistBinWidth(0.05);
  wt3->Detector("HCALOUT");
  wt3->TowerPrefix("TOWERSWAVEFORM_CALIB_");
  wt3->Detector("HCALOUT");
  se->registerSubsystem(wt3);

  Fun4AllInputManager *In = new Fun4AllDstInputManager("in");
  In->AddListFile(fname,1);
  se->registerInputManager(In);

  se->run(nEvents);
  se->End();
  CDBInterface::instance()->Print();  // print used DB files
  se->PrintTimer();
  delete se;
  std::cout << "All done!" << std::endl;
  gSystem->Exit(0);
}

#endif
