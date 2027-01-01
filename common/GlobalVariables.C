#ifndef MACRO_GLOBALVARIABLES_C
#define MACRO_GLOBALVARIABLES_C

#include <g4decayer/EDecayType.hh>

#include <cstdint>
#include <limits>
#include <set>
#include <sstream>
#include <string>

double no_overlapp = 0.0001;

// These Input settings are needed in multiple Input selections
// Putting those here avoids include file ordering problems
namespace Input
{
  bool HEPMC = false;
  bool EMBED = false;
  bool READEIC = false;

  bool UPSILON = false;
  std::set<int> UPSILON_EmbedIds;

  //! nominal beam parameter configuration choices for BEAM_CONFIGURATION (xing angle and vertex)
  enum BeamConfiguration
  {
    AuAu_COLLISION = 0,
    AA_COLLISION = AuAu_COLLISION,
    pA_COLLISION = 1,
    pp_COLLISION = 2,
    pp_ZEROANGLE = 3,
    ppg02 = 4,
    mRad_00 = 5,
    mRad_05 = 6,
    mRad_10 = 7,
    mRad_15 = 8,
    mRad_075 = 9,
    OOdNdEta = 10,
    OO_COLLISION = 11,
    WIDE_VERTEX = 12,
    pp_RUN3_COLLISIONS = 13  // same as pp_COLLISION but with run 3 pp calorimeter pedestal scaling
  };

  BeamConfiguration BEAM_CONFIGURATION = AA_COLLISION;
}  // namespace Input

namespace DstOut
{
  std::string OutputDir = ".";
  std::string OutputFile = "test.root";
}  // namespace DstOut

// Global settings affecting multiple subsystems
namespace Enable
{
  bool ABSORBER = false;
  bool CDB = false;
  bool DSTOUT = false;
  bool DSTOUT_COMPRESS = false;
  bool OVERLAPCHECK = false;
  bool SUPPORT = false;
  int VERBOSITY = 0;
}  // namespace Enable

// every G4 subsystem needs to implement this
// rather than forcing another include file,
// let's put this into the GlobalVariables.C
namespace BlackHoleGeometry
{
  double max_radius = 0.;  // this is needed for the overall dimension of the black hole
  double min_z = 0.;
  double max_z = 0.;
  double gap = no_overlapp;
  bool visible = false;
};  // namespace BlackHoleGeometry

namespace G4P6DECAYER
{
  EDecayType decayType = EDecayType::kAll;
}

// our various tracking macro
namespace TRACKING
{
  std::string TrackNodeName = "SvtxTrackMap";
  bool streaming_mode = false;
  double extended_readout_time = 50000.0;  // ns
  bool reco_tpc_is_configured = false;
  int reco_tpc_maxtime_sample = 425;
  int reco_tpc_time_presample = 40;  // 120 - 80
  int reco_t0 = 0;
  bool tpc_zero_supp = false;
  bool tpc_baseline_corr = true;
  bool polyseed = true;
  // alignment parameter
  std::string alignmentParamsFile = "./localAlignmentParamsFile.txt";

  bool use_slim_tracks = false;
  bool use_acts_ivf = false;
}  // namespace TRACKING

namespace G4MAGNET
{
  // initialize to garbage values - the override is done in the respective
  // MagnetInit() functions. If used standalone (without the G4_Magnet include)
  // like in the tracking - those need to be set in the Fun4All macro
  double magfield_rescale = std::numeric_limits<double>::quiet_NaN();
  std::string magfield;
  std::string magfield_OHCAL_steel;
  std::string magfield_tracking;
}  // namespace G4MAGNET

namespace Enable
{
  bool MICROMEGAS = false;
}

namespace G4MICROMEGAS
{
  // number of micromegas layers
  int n_micromegas_layer = 2;
}  // namespace G4MICROMEGAS

namespace G4TPC
{
  double tpc_drift_velocity_reco = 7.55 / 1000.0;  // cm/ns   // this is the Ne version of the gas, it is very close to our Ar-CF4 mixture
  double tpc_tzero_reco = 0.0;                     // ns
}  // namespace G4TPC

namespace G4TRACKING
{
  bool init_acts_magfield = true;
}

namespace EVTGENDECAYER
{
  std::string DecayFile;  // The default is no need to force decay anything and use the default file DECAY.DEC from the official EvtGen software
                          // DECAY.DEC is located at: https://gitlab.cern.ch/evtgen/evtgen/-/blob/master/DECAY.DEC
}

namespace CDB
{
  std::string global_tag = "MDC2";
  uint64_t timestamp = 6;
  bool is_data_reco = false;
}  // namespace CDB

// multi purpose functions
// cheap check via extension if we have a root file (pre c++17)
bool isRootFile(const std::string &fname)
{
  size_t i = fname.rfind('.', fname.length());
  if (i != std::string::npos)
  {
    if (fname.substr(i + 1, fname.length() - i) == "root")
    {
      return true;
    }
  }
  return false;
}

bool isConstantField(const std::string & /*name*/, double &fieldstrength)
{
  std::istringstream stringline(G4MAGNET::magfield_tracking);
  stringline >> fieldstrength;
  if (stringline.fail())
  {  // conversion to double fails -> we have a string (means fieldmap)
    fieldstrength = std::numeric_limits<double>::quiet_NaN();
    return false;
  }

  return true;
}

#endif
