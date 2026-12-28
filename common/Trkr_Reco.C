#ifndef MACRO_TRKRRECO_C
#define MACRO_TRKRRECO_C

#include <GlobalVariables.C>

#include <G4_TrkrVariables.C>

#include <trackingdiagnostics/TrackSeedTrackMapConverter.h>

#include <trackreco/MakeActsGeometry.h>
#include <trackreco/PHActsIterativeVertexFinder.h>
#include <trackreco/PHActsSiliconSeeding.h>
#include <trackreco/PHActsTrackProjection.h>
#include <trackreco/PHActsTrkFitter.h>
#include <trackreco/PHActsVertexPropagator.h>
#include <trackreco/PHCASeeding.h>
#include <trackreco/PHGenFitTrkFitter.h>
#include <trackreco/PHMicromegasTpcTrackMatching.h>
#include <trackreco/PHSiliconHelicalPropagator.h>
#include <trackreco/PHSiliconSeedMerger.h>
#include <trackreco/PHSiliconTpcTrackMatching.h>
#include <trackreco/PHSimpleKFProp.h>
#include <trackreco/PHSimpleVertexFinder.h>
#include <trackreco/PHTpcDeltaZCorrection.h>
#include <trackreco/PHTrackCleaner.h>
#include <trackreco/PHTrackSeeding.h>
#include <trackreco/PrelimDistortionCorrection.h>
#include <trackreco/SecondaryVertexFinder.h>
#include <trackreco/TrackingIterationCounter.h>

#include <tpctrackreco/TpcCrossingFinder.h>
#include <tpctrackreco/TpcPolyClusterTrkrClusterConverter.h>
#include <tpctrackreco/TpcPolyTrackSeedConverter.h>
#include <tpctrackreco/Tpc_AssembledTrackReco.h>
#include <tpctrackreco/Tpc_ModuleTrackReco.h>
#include <tpctrackreco/Tpc_PolyClusterizer.h>
#include <tpctrackreco/Tpc_PolyTrackReco.h>
#include <tpctrackreco/Tpc_PolyTrackVertexer.h>
#include <phgarfield/PHGarfield.h>

#include <tpc/LaserEventRejecter.h>
#include <tpc/TpcLoadDistortionCorrection.h>

#include <tpccalib/PHTpcResiduals.h>

#include <trackermillepedealignment/HelicalFitter.h>
#include <trackermillepedealignment/MakeMilleFiles.h>

#include <fun4all/Fun4AllServer.h>

#include <trackingdiagnostics/TrackContainerCombiner.h>

#include <string>

R__LOAD_LIBRARY(libTrackingDiagnostics.so)
R__LOAD_LIBRARY(libtrack_reco.so)
R__LOAD_LIBRARY(libPHGarfield.so)
R__LOAD_LIBRARY(libtpctrackreco.so)
R__LOAD_LIBRARY(libtpccalib.so)
R__LOAD_LIBRARY(libtpc.so)
R__LOAD_LIBRARY(libtrackeralign.so)

void convert_seeds()
{
  auto *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  auto *converter = new TrackSeedTrackMapConverter;
  // Default set to full SvtxTrackSeeds. Can be set to
  // SiliconTrackSeedContainer or TpcTrackSeedContainer
  converter->setTrackSeedName(G4TRACKING::convertSeedsContainerName);
  converter->setFieldMap(G4MAGNET::magfield_tracking);
  converter->Verbosity(verbosity);
  se->registerSubsystem(converter);
}
void Tracking_Reco_Vertex_run2pp(const std::string& clusterMapName="TRKR_CLUSTER")
{
  auto *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  if(TRACKING::use_acts_ivf)
    {
      auto *ivf = new PHActsIterativeVertexFinder;
      ivf->useBeamSpotConstraint(true);
      ivf->setSeedFinder(PHActsIterativeVertexFinder::SeedFinder::ZScanXYFit);
      ivf->setBeamSpotWidth(0.02,0.025,10);
      ivf->setOutlierChi2Cut(300);
      ivf->setMaxChi2CutForSeeding(450);
      ivf->setSignificanceCutSeeding(20);
      ivf->setTrackQualityCut(30);
      ivf->setZScanMinPt(0.1);
      ivf->Verbosity(0);
      // ivf->setSeedFinder(PHActsIterativeVertexFinder::SeedFinder::TrackDensity);
      se->registerSubsystem(ivf);
    }
  else
    {
      auto *finder = new PHSimpleVertexFinder;
      finder->Verbosity(verbosity);
      finder->setTrkrClusterContainerName(clusterMapName);
      // new cuts
      finder->setDcaCut(0.05);
      finder->setTrackPtCut(0.1);
      finder->setBeamLineCut(1);
      finder->setTrackQualityCut(300);
      finder->setNmvtxRequired(3);
      finder->setOutlierPairCut(0.10);
      finder->set_pp_mode(TRACKING::streaming_mode);
      se->registerSubsystem(finder);
    }
  if (!G4TRACKING::convert_seeds_to_svtxtracks)
  {
    // Propagate track positions to the vertex position
    auto *vtxProp = new PHActsVertexPropagator;
    vtxProp->Verbosity(verbosity);
    vtxProp->fieldMap(G4MAGNET::magfield_tracking);
    se->registerSubsystem(vtxProp);
  }

}
void Tracking_Reco_TrackFit_run2pp(const std::string &outfile = "run2pptrackfit.root", const std::string& clusterMapName = "TRKR_CLUSTER")
{
  auto *se = Fun4AllServer::instance();
  //  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);
  auto *deltazcorr = new PHTpcDeltaZCorrection;
  deltazcorr->Verbosity(0);
  deltazcorr->setTrkrClusterContainerName(clusterMapName);
  se->registerSubsystem(deltazcorr);

  // perform final track fit with ACTS
  auto *actsFit = new PHActsTrkFitter;
  actsFit->Verbosity(0);
  actsFit->commissioning(G4TRACKING::use_alignment);
  actsFit->setTrkrClusterContainerName(clusterMapName);

  // in calibration mode, fit only Silicons and Micromegas hits
  actsFit->fitSiliconMMs(G4TRACKING::SC_CALIBMODE);
  actsFit->setUseMicromegas(G4TRACKING::SC_USE_MICROMEGAS);
  actsFit->set_pp_mode(TRACKING::streaming_mode);
  actsFit->set_use_clustermover(true);  // default is true for now
  actsFit->useActsEvaluator(false);
  actsFit->useOutlierFinder(false);
  if(TRACKING::use_slim_tracks)
    {
      actsFit->setUseSlimTracks(true);
      actsFit->setUpdateSvtxTrackStates(false);
    }
  actsFit->setFieldMap(G4MAGNET::magfield_tracking);
  se->registerSubsystem(actsFit);

  auto *cleaner = new PHTrackCleaner();
  cleaner->Verbosity(0);
  cleaner->set_pp_mode(TRACKING::streaming_mode);
  se->registerSubsystem(cleaner);

  if (G4TRACKING::SC_CALIBMODE)
  {
    /*
     * in calibration mode, calculate residuals between TPC and fitted tracks,
     * store in dedicated structure for distortion correction
     */
    auto *residuals = new PHTpcResiduals;
    const TString tpc_residoutfile = outfile + "_PhTpcResiduals.root";
    residuals->setOutputfile(tpc_residoutfile.Data());
    residuals->setUseMicromegas(G4TRACKING::SC_USE_MICROMEGAS);

    // matches Tony's analysis
    residuals->setMinPt(0.2);

    // reconstructed distortion grid size (phi, r, z)
    residuals->setGridDimensions(36, 48, 80);
    se->registerSubsystem(residuals);
  }
}
void Tracking_Reco_TpcSeed_run2pp()
{
  auto *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  /*
   * Tpc Seeding
   */
  auto *seeder = new PHCASeeding("PHCASeeding");
  double fieldstrength = std::numeric_limits<double>::quiet_NaN();  // set by isConstantField if constant
  bool ConstField = isConstantField(G4MAGNET::magfield_tracking, fieldstrength);
  if (ConstField)
  {
    seeder->useConstBField(true);
    seeder->constBField(fieldstrength);
  }
  else
  {
    seeder->set_field_dir(-1 * G4MAGNET::magfield_rescale);
    seeder->useConstBField(false);
    seeder->magFieldFile(G4MAGNET::magfield_tracking);  // to get charge sign right
  }
  seeder->Verbosity(verbosity);
  seeder->SetLayerRange(7, 55);
  seeder->SetSearchWindow(2., 0.05);           // z-width and phi-width, default in macro at 1.5 and 0.05
  seeder->SetClusAdd_delta_window(3.0, 0.06);  //  (0.5, 0.005) are default; sdzdr_cutoff, d2/dr2(phi)_cutoff
  // seeder->SetNClustersPerSeedRange(4,60); // default is 6, 6
  seeder->SetMinHitsPerCluster(0);
  seeder->SetMinClustersPerTrack(3);
  seeder->useFixedClusterError(true);
  seeder->set_pp_mode(true);
  seeder->reject_zsize1_clusters(true);
  se->registerSubsystem(seeder);

  // expand stubs in the TPC using simple kalman filter
  auto *cprop = new PHSimpleKFProp("PHSimpleKFProp");
  cprop->set_field_dir(G4MAGNET::magfield_rescale);
  if (ConstField)
  {
    cprop->useConstBField(true);
    cprop->setConstBField(fieldstrength);
  }
  else
  {
    cprop->magFieldFile(G4MAGNET::magfield_tracking);
    cprop->set_field_dir(-1 * G4MAGNET::magfield_rescale);
  }
  cprop->useFixedClusterError(true);
  cprop->set_max_window(5.);
  cprop->Verbosity(verbosity);
  cprop->set_pp_mode(true);
  cprop->set_max_seeds(5000);
  se->registerSubsystem(cprop);

  // Always apply preliminary distortion corrections to TPC clusters before silicon matching
  // and refit the trackseeds. Replace KFProp fits with the new fit parameters in the TPC seeds.
  auto *prelim_distcorr = new PrelimDistortionCorrection;
  prelim_distcorr->set_pp_mode(true);
  prelim_distcorr->Verbosity(verbosity);
  se->registerSubsystem(prelim_distcorr);
}

void Tracking_Reco_SiliconSeed_run2pp()
{
  auto *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);
  /*
   * Silicon Seeding
   */
  auto *silicon_Seeding = new PHActsSiliconSeeding;
  silicon_Seeding->Verbosity(verbosity);
  silicon_Seeding->setIter1();
  if(!CDB::is_data_reco)
    {
      silicon_Seeding->set_beamSpotXY(0,0);
    }
  se->registerSubsystem(silicon_Seeding);

  TrackingIterationCounter* counter = new TrackingIterationCounter("TrkrIter1");
  counter->Verbosity(verbosity);
  counter->iteration(1);
  counter->setTrackMapName("SiliconTrackSeedContainer");
  counter->seedIterations();
  se->registerSubsystem(counter);


  auto *silicon_Seeding2 = new PHActsSiliconSeeding("ActsSeedingIt1");
  silicon_Seeding2->Verbosity(verbosity);
  silicon_Seeding2->setIter2();
  if(!CDB::is_data_reco)
    {
      silicon_Seeding2->set_beamSpotXY(0,0);
    }
  se->registerSubsystem(silicon_Seeding2);


  TrackingIterationCounter* counter2 = new TrackingIterationCounter("TrkrIter2");
  counter2->Verbosity(verbosity);
  /// Clusters already used are in the 0th iteration
  counter2->iteration(2);
  counter2->setTrackMapName("SiliconTrackSeedContainerIt1");
  counter2->seedIterations();
  se->registerSubsystem(counter2);

  TrackContainerCombiner* combiner = new TrackContainerCombiner;
  combiner->Verbosity(verbosity);
  combiner->newContainerName("SiliconTrackSeedContainer");
  combiner->oldContainerName("SiliconTrackSeedContainerIt1");
  se->registerSubsystem(combiner);



  PHSiliconSeedMerger *merger = new PHSiliconSeedMerger;
  merger->Verbosity(verbosity);
  se->registerSubsystem(merger);

}
void Tracking_Reco_TrackSeed_run2pp()
{
  Tracking_Reco_SiliconSeed_run2pp();
  Tracking_Reco_TpcSeed_run2pp();
}
void Tracking_Reco_SiTpcTrackMatching_run2pp(const std::string& clusterMapName = "TRKR_CLUSTER")
{

  auto *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);
  /*
   * Track Matching between silicon and TPC
   */
  // The normal silicon association methods
  // Match the TPC track stubs from the CA seeder to silicon track stubs from PHSiliconTruthTrackSeeding
  auto *silicon_match = new PHSiliconTpcTrackMatching;
  silicon_match->Verbosity(verbosity);
  silicon_match->set_pp_mode(TRACKING::streaming_mode);
  silicon_match->set_cluster_map_name(clusterMapName);
  if (G4TPC::ENABLE_AVERAGE_CORRECTIONS)
  {
    // for general tracking
    // Eta/Phi window is determined by 3 sigma window
    // X/Y/Z window is determined by 4 sigma window
    silicon_match->window_deta.set_posQoverpT_maxabs({-0.014, 0.0331, 0.48});
    silicon_match->window_deta.set_negQoverpT_maxabs({-0.006, 0.0235, 0.52});
    silicon_match->set_deltaeta_min(0.03);
    silicon_match->window_dphi.set_QoverpT_range({-0.15, 0, 0}, {0.15, 0, 0});
    silicon_match->window_dx.set_QoverpT_maxabs({3.0, 0, 0});
    silicon_match->window_dy.set_QoverpT_maxabs({3.0, 0, 0});
    silicon_match->window_dz.set_posQoverpT_maxabs({1.138, 0.3919, 0.84});
    silicon_match->window_dz.set_negQoverpT_maxabs({0.719, 0.6485, 0.65});
    silicon_match->set_crossing_deltaz_max(30);
    silicon_match->set_crossing_deltaz_min(2);

    // for distortion correction using SI-TPOT fit and track pT>0.5
    if (G4TRACKING::SC_CALIBMODE)
    {
      silicon_match->window_deta.set_posQoverpT_maxabs({0.016, 0.0060, 1.13});
      silicon_match->window_deta.set_negQoverpT_maxabs({0.022, 0.0022, 1.44});
      silicon_match->set_deltaeta_min(0.03);
      silicon_match->window_dphi.set_QoverpT_range({-0.15, 0, 0}, {0.09, 0, 0});
      silicon_match->window_dx.set_QoverpT_maxabs({2.0, 0, 0});
      silicon_match->window_dy.set_QoverpT_maxabs({1.5, 0, 0});
      silicon_match->window_dz.set_posQoverpT_maxabs({1.213, 0.0211, 2.09});
      silicon_match->window_dz.set_negQoverpT_maxabs({1.307, 0.0001, 4.52});
      silicon_match->set_crossing_deltaz_min(1.2);
    }
  }
  else if (G4TRACKING::tight_si_tpc_match_windows)
  {
    // without average distortion corrections, tuned on O+O 2026 data (run 82703)
    // keeps 99% of the tracks with chi2/ndf < 3, 3 MVTX and >= 1 INTT clusters that the module default windows give
    silicon_match->window_deta.set_QoverpT_maxabs({-0.010, 0.0618, 0.25}, 0.15);
    silicon_match->set_deltaeta_min(0.045);
    silicon_match->window_dx.set_QoverpT_maxabs({3.75, 0, 0});
    silicon_match->window_dy.set_QoverpT_maxabs({3.75, 0, 0});
    silicon_match->window_dz.set_QoverpT_maxabs({1.37, 0.953, 0.25}, 0.15);
    // silicon seeds with fewer than three MVTX clusters keep the module default windows (displaced tracks, V0 daughters)
    silicon_match->set_use_few_mvtx_windows(true);
  }
  se->registerSubsystem(silicon_match);

}
void Tracking_Reco_TpcTpotTrackMatching_run2pp(const std::string& clustermapname = "TRKR_CLUSTER")
{

  auto *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);
  // Match TPC track stubs from CA seeder to clusters in the micromegas layers
  auto *mm_match = new PHMicromegasTpcTrackMatching;
  mm_match->Verbosity(verbosity);
  mm_match->set_pp_mode(TRACKING::streaming_mode);
  mm_match->set_rphi_search_window_lyr1(3.);
  mm_match->set_rphi_search_window_lyr2(15.0);
  mm_match->set_z_search_window_lyr1(30.0);
  mm_match->set_z_search_window_lyr2(3.);
  mm_match->set_clustermap_name(clustermapname);

  mm_match->set_min_tpc_layer(38);             // layer in TPC to start projection fit
  mm_match->set_test_windows_printout(false);  // used for tuning search windows only
  se->registerSubsystem(mm_match);
}
void Tracking_Reco_TrackMatching_run2pp(const std::string& clustermapname = "TRKR_CLUSTER")
{
  Tracking_Reco_SiTpcTrackMatching_run2pp(clustermapname);
  Tracking_Reco_TpcTpotTrackMatching_run2pp(clustermapname);

}
void Tracking_Reco_TrackSeed_ZeroField()
{
  // set up verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  // get fun4all server instance
  auto *se = Fun4AllServer::instance();

  auto *silicon_Seeding = new PHActsSiliconSeeding;
  silicon_Seeding->Verbosity(verbosity);
  silicon_Seeding->setIter1();
  silicon_Seeding->zeroField();
  se->registerSubsystem(silicon_Seeding);

  auto *merger = new PHSiliconSeedMerger;
  merger->Verbosity(verbosity);
  se->registerSubsystem(merger);

  auto *seeder = new PHCASeeding("PHCASeeding");
  double fieldstrength = std::numeric_limits<double>::quiet_NaN();  // set by isConstantField if constant
  bool ConstField = isConstantField(G4MAGNET::magfield_tracking, fieldstrength);
  if (ConstField)
  {
    seeder->useConstBField(true);
    seeder->constBField(fieldstrength);
  }
  else
  {
    seeder->set_field_dir(-1 * G4MAGNET::magfield_rescale);
    seeder->useConstBField(false);
    seeder->magFieldFile(G4MAGNET::magfield_tracking);  // to get charge sign right
  }
  seeder->Verbosity(verbosity);
  seeder->SetLayerRange(7, 55);
  seeder->SetSearchWindow(1.5, 0.05);  // (z width, phi width)
  seeder->SetMinHitsPerCluster(0);
  seeder->SetMinClustersPerTrack(3);
  seeder->useFixedClusterError(true);
  seeder->reject_zsize1_clusters(true);

  if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
  {
    seeder->setNeonFraction(G4TPC::NeCF4_Ne_frac);
    seeder->setArgonFraction(G4TPC::NeCF4_Ar_frac);
    seeder->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
  {
    seeder->setNeonFraction(G4TPC::ArCF4_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
  {
    seeder->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
  {
    seeder->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
  }
  else
  {
  }

  seeder->set_pp_mode(true);
  se->registerSubsystem(seeder);

  // expand stubs in the TPC using simple kalman filter
  auto *cprop = new PHSimpleKFProp("PHSimpleKFProp");
  cprop->set_field_dir(G4MAGNET::magfield_rescale);
  if (ConstField)
  {
    cprop->useConstBField(true);
    cprop->setConstBField(fieldstrength);
  }
  else
  {
    cprop->magFieldFile(G4MAGNET::magfield_tracking);
    cprop->set_field_dir(-1 * G4MAGNET::magfield_rescale);
  }
  cprop->useFixedClusterError(true);
  cprop->set_max_window(5.);
  cprop->Verbosity(verbosity);

  if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
  {
    cprop->setNeonFraction(G4TPC::NeCF4_Ne_frac);
    cprop->setArgonFraction(G4TPC::NeCF4_Ar_frac);
    cprop->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
  {
    cprop->setNeonFraction(G4TPC::ArCF4_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
  {
    cprop->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
  {
    cprop->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
  }
  else
  {
  }

  cprop->set_pp_mode(true);
  se->registerSubsystem(cprop);
}
void Tracking_Reco_PolySeed()
{
  // set up verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  // get fun4all server instance
  auto *se = Fun4AllServer::instance();

  Tracking_Reco_SiliconSeed_run2pp();

  
  auto *converter = new TrackSeedTrackMapConverter("SiliconSeedToSvtxTrackMap");
  converter->setTrackSeedName("SiliconTrackSeedContainer");
  converter->setTrackMapName("SiliconSvtxTrackMap");
  converter->setClusterMapName("TRKR_CLUSTER");
  se->registerSubsystem(converter);  
  
  auto *finder_svx = new PHSimpleVertexFinder("SiliconVertexFinder");
  finder_svx->Verbosity(verbosity);
  finder_svx->setDcaCut(0.1);
  finder_svx->setTrackPtCut(0.2);
  finder_svx->setBeamLineCut(1);
  finder_svx->setTrackQualityCut(500);
  finder_svx->setNmvtxRequired(3);
  finder_svx->setOutlierPairCut(0.1);
  finder_svx->setTrackMapName("SiliconSvtxTrackMap");
  finder_svx->setVertexMapName("SiliconSvtxVertexMap");
  se->registerSubsystem(finder_svx);  


  auto *garfield = new PHGarfield();
  garfield->SetCMVoltageDefault(387.5);
  garfield->SetIsNonDistortedMC(true);
  garfield->Verbosity(verbosity);
  se->registerSubsystem(garfield);

  auto* modtrackreco = new Tpc_ModuleTrackReco();
  modtrackreco->Verbosity(verbosity);
  se->registerSubsystem(modtrackreco);     // makes TPC_MODULETRACKS
  
  auto* tpcreco = new Tpc_AssembledTrackReco();
  tpcreco->setConnectMaxLayerOverlap(4);
  tpcreco->Verbosity(verbosity);
  se->registerSubsystem(tpcreco);  // makes TPC_ASSEMBLEDTRACKS
	
  auto *crossingFinder = new TpcCrossingFinder();
  crossingFinder->Verbosity(verbosity);
  crossingFinder->setCMVoltageDefault(387.5);
  crossingFinder->setTriggeredMode(!TRACKING::streaming_mode);
  crossingFinder->setIsNonDistortedMC(true);
  crossingFinder->setInputNodeName("TPC_ASSEMBLEDTRACKS");
  crossingFinder->setOutputNodeName("TPC_CROSSING_DECISIONS");
  crossingFinder->setVertexMapNodeName("SiliconSvtxVertexMap");  // optional, configurable
  se->registerSubsystem(crossingFinder);  
  
  auto *cluster = new Tpc_PolyClusterizer();  // makes TPC_POLYCLUSTERS
  cluster->setIsNonDistortedMC(true);
  cluster->setCMVoltageDefault(387.5);
  se->registerSubsystem(cluster);  

  auto* polytrackreco = new Tpc_PolyTrackReco();
  polytrackreco->Verbosity(verbosity);
  se->registerSubsystem(polytrackreco);

  auto* polytrackvertexer = new Tpc_PolyTrackVertexer();
  polytrackvertexer->Verbosity(verbosity);
  se->registerSubsystem(polytrackvertexer);
  
  auto *tconvert = new TpcPolyTrackSeedConverter();
  tconvert->Verbosity(verbosity);
  se->registerSubsystem(tconvert);           // converts TPC_POLYTRACKS to TpcTrackSeed
  
  auto *conver = new TpcPolyClusterTrkrClusterConverter();
  conver->Verbosity(verbosity);
  se->registerSubsystem(conver);  // co


  auto *silicon_match = new PHSiliconTpcTrackMatching;
  silicon_match->Verbosity(verbosity);
  silicon_match->set_pp_mode(TRACKING::streaming_mode);
  std::cout << "PHSiliconTpcTrackMatching streaming_mode set to " << TRACKING::streaming_mode << std::endl;
  if (G4TRACKING::SC_CALIBMODE)
    {
      // search windows for initial matching with distortions
      // tuned values are 0.04 and 0.008 in distorted events
      silicon_match->set_phi_search_window(0.04);
      silicon_match->set_eta_search_window(0.008);
    }
  else
    {
      // after distortion corrections and rerunning clustering, default tuned values are 0.02 and 0.004 in low occupancy events
      silicon_match->set_phi_search_window(0.03);
      silicon_match->set_eta_search_window(0.005);
    }
  silicon_match->set_test_windows_printout(false);  // used for tuning search windows
  se->registerSubsystem(silicon_match);
  
  // Associate Micromegas clusters with the tracks
  if (Enable::MICROMEGAS)
    {
      std::cout << "Tracking_Reco_TrackSeed - Using Micromegas matching " << std::endl;
      
      // Match TPC track stubs from CA seeder to clusters in the micromegas layers
      auto *mm_match = new PHMicromegasTpcTrackMatching;
      mm_match->Verbosity(verbosity);
      mm_match->set_pp_mode(TRACKING::streaming_mode);
      mm_match->set_rphi_search_window_lyr1(0.2);
      mm_match->set_rphi_search_window_lyr2(13.0);
      mm_match->set_z_search_window_lyr1(26.0);
      mm_match->set_z_search_window_lyr2(0.2);
      
      mm_match->set_min_tpc_layer(38);             // layer in TPC to start projection fit
      mm_match->set_test_windows_printout(false);  // used for tuning search windows only
      se->registerSubsystem(mm_match);
    }
  
}
void Tracking_Reco_CASeed()
{
  // set up verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  // get fun4all server instance
  auto *se = Fun4AllServer::instance();

  Tracking_Reco_SiliconSeed_run2pp();

  auto *seeder = new PHCASeeding("PHCASeeding");
  double fieldstrength = std::numeric_limits<double>::quiet_NaN();  // set by isConstantField if constant
  bool ConstField = isConstantField(G4MAGNET::magfield_tracking, fieldstrength);
  if (ConstField)
  {
    seeder->useConstBField(true);
    seeder->constBField(fieldstrength);
  }
  else
  {
    seeder->set_field_dir(-1 * G4MAGNET::magfield_rescale);
    seeder->useConstBField(false);
    seeder->magFieldFile(G4MAGNET::magfield_tracking);  // to get charge sign right
  }
  seeder->Verbosity(verbosity);
  seeder->SetLayerRange(7, 55);
  seeder->SetSearchWindow(1.5, 0.05);  // (z width, phi width)
  seeder->SetMinHitsPerCluster(0);
  seeder->SetMinClustersPerTrack(3);
  seeder->useFixedClusterError(true);
  seeder->reject_zsize1_clusters(true);
  if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
  {
    seeder->setNeonFraction(G4TPC::NeCF4_Ne_frac);
    seeder->setArgonFraction(G4TPC::NeCF4_Ar_frac);
    seeder->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
  {
    seeder->setNeonFraction(G4TPC::ArCF4_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
  {
    seeder->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
  {
    seeder->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
  }
  else
  {
  }

  seeder->set_pp_mode(TRACKING::streaming_mode);
  se->registerSubsystem(seeder);

  // expand stubs in the TPC using simple kalman filter
  auto *cprop = new PHSimpleKFProp("PHSimpleKFProp");
  cprop->set_field_dir(G4MAGNET::magfield_rescale);
  if (ConstField)
  {
    cprop->useConstBField(true);
    cprop->setConstBField(fieldstrength);
  }
  else
  {
    cprop->magFieldFile(G4MAGNET::magfield_tracking);
    cprop->set_field_dir(-1 * G4MAGNET::magfield_rescale);
  }
  cprop->useFixedClusterError(true);
  cprop->set_max_window(5.);
  cprop->Verbosity(verbosity);

  if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
  {
    cprop->setNeonFraction(G4TPC::NeCF4_Ne_frac);
    cprop->setArgonFraction(G4TPC::NeCF4_Ar_frac);
    cprop->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
  {
    cprop->setNeonFraction(G4TPC::ArCF4_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
  {
    cprop->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
  {
    cprop->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
  }
  else
  {
  }

  cprop->set_pp_mode(TRACKING::streaming_mode);
  se->registerSubsystem(cprop);

  if (TRACKING::streaming_mode)
  {
    // for pp mode, apply preliminary distortion corrections to TPC clusters before crossing is known
    // and refit the trackseeds. Replace KFProp fits with the new fit parameters in the TPC seeds.
    auto *prelim_distcorr = new PrelimDistortionCorrection;
    prelim_distcorr->set_pp_mode(TRACKING::streaming_mode);
    prelim_distcorr->Verbosity(verbosity);

    if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
    {
      prelim_distcorr->setNeonFraction(G4TPC::NeCF4_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::NeCF4_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
    }
    else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
    {
      prelim_distcorr->setNeonFraction(G4TPC::ArCF4_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::ArCF4_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
    }
    else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
    {
      prelim_distcorr->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
    }
    else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
    {
      prelim_distcorr->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
    }
    else
    {
    }

    se->registerSubsystem(prelim_distcorr);
  }

  std::cout << "Tracking_Reco_TrackSeed - Using stub matching for Si matching " << std::endl;
  // The normal silicon association methods
  // Match the TPC track stubs from the CA seeder to silicon track stubs from PHSiliconTruthTrackSeeding
  auto *silicon_match = new PHSiliconTpcTrackMatching;
  silicon_match->Verbosity(verbosity);
  silicon_match->set_pp_mode(TRACKING::streaming_mode);
  std::cout << "PHSiliconTpcTrackMatching streaming_mode set to " << TRACKING::streaming_mode << std::endl;
  if (G4TRACKING::SC_CALIBMODE)
  {
    // search windows for initial matching with distortions
    // tuned values are 0.04 and 0.008 in distorted events
    silicon_match->set_phi_search_window(0.04);
    silicon_match->set_eta_search_window(0.008);
  }
  else
  {
    // after distortion corrections and rerunning clustering, default tuned values are 0.02 and 0.004 in low occupancy events
    silicon_match->set_phi_search_window(0.03);
    silicon_match->set_eta_search_window(0.005);
  }
  silicon_match->set_test_windows_printout(false);  // used for tuning search windows
  se->registerSubsystem(silicon_match);

  // Associate Micromegas clusters with the tracks
  if (Enable::MICROMEGAS)
  {
    std::cout << "Tracking_Reco_TrackSeed - Using Micromegas matching " << std::endl;

    // Match TPC track stubs from CA seeder to clusters in the micromegas layers
    auto *mm_match = new PHMicromegasTpcTrackMatching;
    mm_match->Verbosity(verbosity);
    mm_match->set_pp_mode(TRACKING::streaming_mode);
    mm_match->set_rphi_search_window_lyr1(0.2);
    mm_match->set_rphi_search_window_lyr2(13.0);
    mm_match->set_z_search_window_lyr1(26.0);
    mm_match->set_z_search_window_lyr2(0.2);

    mm_match->set_min_tpc_layer(38);             // layer in TPC to start projection fit
    mm_match->set_test_windows_printout(false);  // used for tuning search windows only
    se->registerSubsystem(mm_match);
  }
}

void vertexing()
{
  Fun4AllServer *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  
  if(TRACKING::use_acts_ivf)
    {
      auto *ivf = new PHActsIterativeVertexFinder;
      //ivf->setBeamSpot(-0.07,0.142);          // cm
      ivf->useBeamSpotConstraint(true);
      //ivf->setMaxVertexChi2Ndf(50);      // optional
      //ivf->setSignificanceCutSeeding(50);
      ivf->setSeedFinder(PHActsIterativeVertexFinder::SeedFinder::ZScanXYFit);
      ivf->setBeamSpotWidth(0.015,0.015,10);
      ivf->setOutlierChi2Cut(36);
      ivf->setMaxChi2CutForSeeding(50);
      ivf->setSignificanceCutSeeding(7);
      ivf->setZScanMinPt(0.1);
      ivf->Verbosity(0);
      // ivf->setSeedFinder(PHActsIterativeVertexFinder::SeedFinder::TrackDensity);
      se->registerSubsystem(ivf);
    }
  else
    {
      auto *vtxfinder = new PHSimpleVertexFinder;
      vtxfinder->set_pp_mode(TRACKING::streaming_mode);
      vtxfinder->Verbosity(verbosity);
      se->registerSubsystem(vtxfinder);
    }
}

void Tracking_Reco_TrackFit()
{
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);
  auto *se = Fun4AllServer::instance();

  // correct clusters for particle propagation in TPC
  auto *deltazcorr = new PHTpcDeltaZCorrection;
  deltazcorr->Verbosity(verbosity);
  se->registerSubsystem(deltazcorr);

  if (G4TRACKING::use_genfit_track_fitter)
  {
    // perform final track fit with GENFIT
    auto *genfitFit = new PHGenFitTrkFitter;
    genfitFit->Verbosity(verbosity);
    genfitFit->set_fit_silicon_mms(G4TRACKING::SC_CALIBMODE);
    genfitFit->set_use_micromegas(G4TRACKING::SC_USE_MICROMEGAS);
    se->registerSubsystem(genfitFit);

    if (G4TRACKING::SC_CALIBMODE)
    {

      /*
       * in calibration mode, calculate residuals between TPC and fitted tracks,
       * store in dedicated structure for distortion correction
       */
      auto *residuals = new PHTpcResiduals();
      residuals->setTrackMapName("SvtxTrackMap");
      residuals->setOutputfile(G4TRACKING::SC_ROOTOUTPUT_FILENAME);
      residuals->setUseMicromegas(G4TRACKING::SC_USE_MICROMEGAS);
      // reconstructed distortion grid size (phi, r, z)
      residuals->setGridDimensions(36, 48, 80);
      residuals->Verbosity(verbosity);
      se->registerSubsystem(residuals);
    }

  }
  else
  {
    // perform final track fit with ACTS
    auto *actsFit = new PHActsTrkFitter;
    actsFit->Verbosity(verbosity);
    actsFit->commissioning(G4TRACKING::use_alignment);
    // in calibration mode, fit only Silicons and Micromegas hits
    actsFit->fitSiliconMMs(G4TRACKING::SC_CALIBMODE);
    actsFit->setUseMicromegas(G4TRACKING::SC_USE_MICROMEGAS);
    actsFit->set_pp_mode(TRACKING::streaming_mode);
    actsFit->set_use_clustermover(true);  // default is true for now
    actsFit->useActsEvaluator(false);
    actsFit->useOutlierFinder(false);
    actsFit->setFieldMap(G4MAGNET::magfield_tracking);
    se->registerSubsystem(actsFit);

    if (G4TRACKING::SC_CALIBMODE)
    {
      /*
       * in calibration mode, calculate residuals between TPC and fitted tracks,
       * store in dedicated structure for distortion correction
       */
      auto *residuals = new PHTpcResiduals();
      residuals->setOutputfile(G4TRACKING::SC_ROOTOUTPUT_FILENAME);
      residuals->setUseMicromegas(G4TRACKING::SC_USE_MICROMEGAS);
      // reconstructed distortion grid size (phi, r, z)
      residuals->setGridDimensions(36, 48, 80);
      residuals->Verbosity(verbosity);
      se->registerSubsystem(residuals);
    }
  }

  if (!G4TRACKING::SC_CALIBMODE)
  {
    /*
     * in full tracking mode, run track cleaner, vertex finder,
     * propagete tracks to vertex
     * propagate tracks to EMCAL
     */

    if (!G4TRACKING::use_full_truth_track_seeding)
    {
      // Choose the best silicon matched track for each TPC track seed
      /* this breaks in truth_track seeding mode because there is no TpcSeed */
      auto *cleaner = new PHTrackCleaner;
      cleaner->Verbosity(verbosity);
      // cleaner->set_quality_cut(30.0);
      se->registerSubsystem(cleaner);
    }

    vertexing();

    if (!G4TRACKING::use_genfit_track_fitter)
    {
      // Propagate track positions to the vertex position
      auto *vtxProp = new PHActsVertexPropagator;
      vtxProp->Verbosity(verbosity);
      vtxProp->fieldMap(G4MAGNET::magfield_tracking);
      se->registerSubsystem(vtxProp);

      // project tracks to EMCAL
      auto *projection = new PHActsTrackProjection;
      projection->Verbosity(verbosity);
      double fieldstrength = std::numeric_limits<double>::quiet_NaN();
      if (isConstantField(G4MAGNET::magfield_tracking, fieldstrength))
      {
        projection->setConstFieldVal(fieldstrength);
      }
      se->registerSubsystem(projection);
    }
  }
}

void Tracking_Reco_CommissioningTrackSeed()
{
  // set up verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  // get fun4all server instance
  auto *se = Fun4AllServer::instance();

  auto *silicon_Seeding = new PHActsSiliconSeeding;
  silicon_Seeding->Verbosity(verbosity);
  silicon_Seeding->sigmaScattering(50.);
  silicon_Seeding->setinttRPhiSearchWindow(2.);
  silicon_Seeding->helixcut(0.01);
  se->registerSubsystem(silicon_Seeding);

  auto *merger = new PHSiliconSeedMerger;
  merger->Verbosity(verbosity);
  se->registerSubsystem(merger);

  // Assemble TPC clusters into track stubs
  auto *seeder = new PHCASeeding("PHCASeeding");
  seeder->set_field_dir(G4MAGNET::magfield_rescale);                // to get charge sign right
  double fieldstrength = std::numeric_limits<double>::quiet_NaN();  // set by isConstantField if constant
  bool ConstField = isConstantField(G4MAGNET::magfield_tracking, fieldstrength);
  if (!ConstField)
  {
    seeder->magFieldFile(G4MAGNET::magfield_tracking);
    seeder->set_field_dir(-1 * G4MAGNET::magfield_rescale);
  }
  seeder->Verbosity(verbosity);
  seeder->SetLayerRange(7, 55);
  seeder->SetSearchWindow(1.5, 0.05);  // (z width, phi width)
  seeder->SetMinHitsPerCluster(0);
  seeder->SetMinClustersPerTrack(3);
  seeder->useConstBField(false);
  seeder->useFixedClusterError(true);
  seeder->reject_zsize1_clusters(true);
  if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
  {
    seeder->setNeonFraction(G4TPC::NeCF4_Ne_frac);
    seeder->setArgonFraction(G4TPC::NeCF4_Ar_frac);
    seeder->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
  {
    seeder->setNeonFraction(G4TPC::ArCF4_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
  {
    seeder->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
  {
    seeder->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
    seeder->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
    seeder->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
    seeder->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
    seeder->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
  }
  else
  {
  }

  seeder->set_pp_mode(TRACKING::streaming_mode);
  se->registerSubsystem(seeder);

  // expand stubs in the TPC using simple kalman filter
  auto *cprop = new PHSimpleKFProp("PHSimpleKFProp");
  cprop->set_field_dir(G4MAGNET::magfield_rescale);
  if (!ConstField)
  {
    cprop->set_field_dir(-1 * G4MAGNET::magfield_rescale);
  }
  cprop->useConstBField(false);
  cprop->useFixedClusterError(true);
  cprop->set_max_window(5.);
  cprop->set_max_seeds(5000);
  cprop->Verbosity(verbosity);

  if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
  {
    cprop->setNeonFraction(G4TPC::NeCF4_Ne_frac);
    cprop->setArgonFraction(G4TPC::NeCF4_Ar_frac);
    cprop->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
  {
    cprop->setNeonFraction(G4TPC::ArCF4_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
  {
    cprop->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
  }
  else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
  {
    cprop->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
    cprop->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
    cprop->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
    cprop->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
    cprop->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
  }
  else
  {
  }

  cprop->set_pp_mode(TRACKING::streaming_mode);
  se->registerSubsystem(cprop);

  if (TRACKING::streaming_mode)
  {
    // for pp mode, apply preliminary distortion corrections to TPC clusters before crossing is known
    // and refit the trackseeds. Replace KFProp fits with the new fit parameters in the TPC seeds.
    auto *prelim_distcorr = new PrelimDistortionCorrection;
    prelim_distcorr->set_pp_mode(TRACKING::streaming_mode);
    prelim_distcorr->Verbosity(verbosity);

    if (G4TPC::TPC_GAS_MIXTURE == "NeCF4")
    {
      prelim_distcorr->setNeonFraction(G4TPC::NeCF4_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::NeCF4_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::NeCF4_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::NeCF4_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::NeCF4_isobutane_frac);
    }
    else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4")
    {
      prelim_distcorr->setNeonFraction(G4TPC::ArCF4_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::ArCF4_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::ArCF4_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::ArCF4_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::ArCF4_isobutane_frac);
    }
    else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4N2")
    {
      prelim_distcorr->setNeonFraction(G4TPC::ArCF4N2_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::ArCF4N2_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::ArCF4N2_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::ArCF4N2_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::ArCF4N2_isobutane_frac);
    }
    else if (G4TPC::TPC_GAS_MIXTURE == "ArCF4Isobutane")
    {
      prelim_distcorr->setNeonFraction(G4TPC::ArCF4Isobutane_Ne_frac);
      prelim_distcorr->setArgonFraction(G4TPC::ArCF4Isobutane_Ar_frac);
      prelim_distcorr->setCF4Fraction(G4TPC::ArCF4Isobutane_CF4_frac);
      prelim_distcorr->setNitrogenFraction(G4TPC::ArCF4Isobutane_N2_frac);
      prelim_distcorr->setIsobutaneFraction(G4TPC::ArCF4Isobutane_isobutane_frac);
    }
    else
    {
    }

    se->registerSubsystem(prelim_distcorr);
  }

  // match silicon track seeds to TPC track seeds

  // The normal silicon association methods
  // Match the TPC track stubs from the CA seeder to silicon track stubs from PHSiliconTruthTrackSeeding
  auto *silicon_match = new PHSiliconTpcTrackMatching;
  silicon_match->Verbosity(verbosity);
  silicon_match->set_pp_mode(TRACKING::streaming_mode);

  silicon_match->set_phi_search_window(0.2);
  silicon_match->set_eta_search_window(0.015);
  silicon_match->set_x_search_window(std::numeric_limits<double>::max());
  silicon_match->set_y_search_window(std::numeric_limits<double>::max());
  silicon_match->set_z_search_window(std::numeric_limits<double>::max());

  silicon_match->set_test_windows_printout(false);  // used for tuning search windows
  se->registerSubsystem(silicon_match);

  // Associate Micromegas clusters with the tracks
  if (Enable::MICROMEGAS)
  {
    // Match TPC track stubs from CA seeder to clusters in the micromegas layers
    auto *mm_match = new PHMicromegasTpcTrackMatching;
    mm_match->Verbosity(verbosity);

    mm_match->set_rphi_search_window_lyr1(0.4);
    mm_match->set_rphi_search_window_lyr2(13.0);
    mm_match->set_z_search_window_lyr1(26.0);
    mm_match->set_z_search_window_lyr2(0.2);

    mm_match->set_min_tpc_layer(38);             // layer in TPC to start projection fit
    mm_match->set_test_windows_printout(false);  // used for tuning search windows only
    se->registerSubsystem(mm_match);
  }
}

void alignment(const std::string &datafilename = "mille_output_data_file",
               const std::string &steeringfilename = "mille_steer")
{
  Fun4AllServer *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  auto *mille = new MakeMilleFiles;
  mille->Verbosity(verbosity);
  mille->set_datafile_name(datafilename + ".bin");
  mille->set_steeringfile_name(steeringfilename + ".txt");
  se->registerSubsystem(mille);

  auto *helical = new HelicalFitter;
  helical->Verbosity(verbosity);
  helical->set_datafile_name(datafilename + "_helical.bin");
  helical->set_steeringfile_name(steeringfilename + "_helical.txt");
  se->registerSubsystem(helical);
}

void Tracking_Reco()
{
  /*
   * just a wrapper around track seeding and track fitting methods,
   * to minimize disruption to existing steering macros
   */
  if (G4TRACKING::use_alignment)
  {
    Tracking_Reco_CommissioningTrackSeed();
  }
  else if(TRACKING::polyseed)
  {
    Tracking_Reco_PolySeed();
  }
  else
    {
      Tracking_Reco_CASeed();
    }

  if (G4TRACKING::convert_seeds_to_svtxtracks)
  {
    convert_seeds();
    vertexing();
  }
  else
  {
    Tracking_Reco_TrackFit();
  }

  if (G4TRACKING::use_alignment)
  {
    alignment();
  }
}

void Filter_Conversion_Electrons(const std::string &ntuple_outfile)
{
  Fun4AllServer *se = Fun4AllServer::instance();
  int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

  SecondaryVertexFinder *secvert = new SecondaryVertexFinder;
  secvert->Verbosity(verbosity);
  //  secvert->set_write_electrons_node(true);  // writes copy of filtered electron tracks to node tree
  //  secvert->set_write_ntuple(false);  // writes ntuple for tuning cuts
  secvert->setDecayParticleMass(0.000511);  // for electrons
  secvert->setOutfileName(ntuple_outfile);
  se->registerSubsystem(secvert);
}

void Reject_Laser_Events()
{
  if (G4TPC::REJECT_LASER_EVENTS)
  {
    auto *se = Fun4AllServer::instance();
    //    int verbosity = std::max(Enable::VERBOSITY, Enable::TRACKING_VERBOSITY);

    LaserEventRejecter *rejecter = new LaserEventRejecter();
    se->registerSubsystem(rejecter);
  }
}

#endif
