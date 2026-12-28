// Validation-only derivative of Iurii's combined DST reconstruction macro.
#include <GlobalVariables.C>

#include <G4_ActsGeom.C>
#include <G4_Global.C>
#include <G4_Magnet.C>
#include <G4_Mbd.C>
#include <QA.C>
#include <Trkr_Clustering.C>
#include <Trkr_LaserClustering.C>
//#include <Trkr_Reco.C>
#include <Trkr_RecoInit.C>
#include <Trkr_TpcReadoutInit.C>
#include <tpc/LaserEventRejecter.h>


#include <cdbobjects/CDBTTree.h>

#include <ffamodules/CDBInterface.h>
#include <ffamodules/FlagHandler.h>

#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllDstOutputManager.h>
#include <fun4all/Fun4AllInputManager.h>
#include <fun4all/Fun4AllOutputManager.h>
#include <fun4all/Fun4AllRunNodeInputManager.h>
#include <fun4all/Fun4AllServer.h>
#include <fun4all/Fun4AllUtils.h>

#include <fun4all/Fun4AllReturnCodes.h>
#include <fun4all/SubsysReco.h>

#include <phool/recoConsts.h>

#include <tpcconditions/TpcHitPruner.h>

#include <format>
#include <filesystem>

R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libffamodules.so)
R__LOAD_LIBRARY(libphool.so)
R__LOAD_LIBRARY(libcdbobjects.so)
R__LOAD_LIBRARY(libmvtx.so)
R__LOAD_LIBRARY(libintt.so)
R__LOAD_LIBRARY(libtpc.so)
R__LOAD_LIBRARY(libmicromegas.so)
R__LOAD_LIBRARY(libTpcConditions.so)

class SkipFirstN : public SubsysReco
{
 public:
  explicit SkipFirstN(int n)
    : SubsysReco("SkipFirstN")
    , target_(n)
  {
  }
  int process_event(PHCompositeNode * /*unused*/) override
  {
    if (count_ < target_)
    {
      ++count_;
      return Fun4AllReturnCodes::ABORTEVENT;
    }
    return Fun4AllReturnCodes::EVENT_OK;
  }

 private:
  int target_ = 0;
  int count_ = 0;
};
void Fun4All_TpcHitPruner(
    const int nEvents = 10,
    const int runnumber = 79513,
    const int segment = 0,
    const std::string &outdir = ".",
    const int nSkip = 0,
    const std::string &collision = "run3pp",
    const std::string &production = "ana581_2026p005_v001",
    const std::string &datatype = "physics",
    const bool saveOccupancy = true)
{
  const auto qaFile = outdir + "/TpcHitPruner_" + std::to_string(runnumber) + "_" + std::to_string(segment) + "_qa.root";
  if (saveOccupancy && std::filesystem::exists(qaFile))
  {
    std::cerr << "Refusing to overwrite " << qaFile << std::endl;
    gSystem->Exit(1);
    return;
  }
  auto *se = Fun4AllServer::instance();
  se->Verbosity(0);
  auto *rc = recoConsts::instance();
  se->registerSubsystem(new SkipFirstN(nSkip));


  G4TPC::sampa_tzero_bias = 0;

  // First order corrections will be applied from PHGarfield
  G4TPC::ENABLE_MODULE_EDGE_CORRECTIONS = false;
  G4TPC::ENABLE_STATIC_CORRECTIONS = false;
  G4TPC::ENABLE_AVERAGE_CORRECTIONS = false;

  std::ostringstream runstr;
  runstr << std::setw(8) << std::setfill('0') << runnumber;

  std::ostringstream segstr;
  segstr << std::setw(5) << std::setfill('0') << segment;

  const int runbase = (runnumber / 100) * 100;
  const int runnext = runbase + 100;

  std::ostringstream rundir;
  rundir << "run_" << std::setw(8) << std::setfill('0') << runbase << "_" << std::setw(8) << std::setfill('0') << runnext;

  // DST_COMBINED: all streams (GL1, MVTX, INTT, TPC, TPOT raw hits) of one segment in a single file
  std::stringstream nice_rounded_up;
  std::stringstream nice_rounded_down;
  nice_rounded_up << std::setw(8) << std::setfill('0') << 100 * (std::ceil((float) runnumber / 100));
  nice_rounded_down << std::setw(8) << std::setfill('0') << 100 * (std::floor((float) runnumber / 100));

  const std::string filename = std::format(
      "DST_COMBINED_{}_{}-{}-{}.root",
      collision, production, runstr.str(), segstr.str());

  const std::string filepath = std::format(
      "/sphenix/lustre01/sphnxpro/production/{}/{}/{}/DST_COMBINED/run_{}_{}/{}",
      collision, datatype, production,
      nice_rounded_down.str(), nice_rounded_up.str(), filename);
  std::cout << "Adding DST: " << filepath << std::endl;

  rc->set_IntFlag("RUNNUMBER", runnumber);
  rc->set_uint64Flag("TIMESTAMP", runnumber);

  auto *hitsin = new Fun4AllDstInputManager("DSTin");
  if (hitsin->fileopen(filepath) != 0) { delete hitsin; delete se; gSystem->Exit(1); return; }
  se->registerInputManager(hitsin);

  rc->set_IntFlag("RUNNUMBER", runnumber);
  rc->set_IntFlag("RUNSEGMENT", segment);

  Enable::QA = false;
  Enable::CDB = true;
  rc->set_StringFlag("CDB_GLOBALTAG", "tpc_dead_channel_test");
  //rc->set_StringFlag("CDB_GLOBALTAG", "newcdbtag");
  rc->set_uint64Flag("TIMESTAMP", runnumber);


  G4MAGNET::magfield_rescale = 1;

  std::cout << " run: " << runnumber
            << " samples: " << TRACKING::reco_tpc_maxtime_sample
            << " pre: " << TRACKING::reco_tpc_time_presample
            << " vdrift: " << G4TPC::tpc_drift_velocity_reco
            << std::endl;

  TRACKING::streaming_mode = true;

  FlagHandler *flag = new FlagHandler();
  se->registerSubsystem(flag);

  std::string geofile = CDBInterface::instance()->getUrl("Tracking_Geometry");

  Fun4AllRunNodeInputManager *ingeo = new Fun4AllRunNodeInputManager("GeoIn");
  ingeo->AddFile(geofile);
  se->registerInputManager(ingeo);

  TpcReadoutInit(runnumber);
  G4TPC::REJECT_LASER_EVENTS = true;
  // Flag for running the tpc hit unpacker with zero suppression on
  TRACKING::tpc_zero_supp = true;

  TrackingInit();

  std::ostringstream ebdcname;
  for (int ebdc = 0; ebdc < 24; ebdc++)
  {
    for (int endpoint = 0; endpoint < 2; endpoint++)
    {
      ebdcname.str("");
      if (ebdc < 10)
      {
        ebdcname << "0";
      }
      ebdcname << ebdc << "_" << endpoint;
      Tpc_HitUnpacking(ebdcname.str());
    }
  }

  // Retain the original laser rejection before collecting physics occupancy.
  Tpc_LaserEventIdentifying();
  //Reject_Laser_Events();
  if (G4TPC::REJECT_LASER_EVENTS)
    {
      auto *rejecter = new LaserEventRejecter();
      se->registerSubsystem(rejecter);
    }


  auto *pruner = new TpcHitPruner();
  pruner->set_save_occupancy(saveOccupancy);
  se->registerSubsystem(pruner);

  const int runstatus = se->run(nEvents > 0 ? nEvents + nSkip : 0);
  const int endstatus = se->End();

  std::cout << "Fun4All run status: " << runstatus << std::endl;
  std::cout << "Fun4All End status: " << endstatus << std::endl;
  
  if (pruner->get_save_occupancy()) QA_Output(qaFile);
  se->PrintTimer();
  delete se;
  gSystem->Exit(runstatus != 0 || endstatus != 0 ? 1 : 0);
}
