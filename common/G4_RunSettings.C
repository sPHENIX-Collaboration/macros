#ifndef MACRO_G4RUNSETTINGS
#define MACRO_G4RUNSETTINGS

#include <GlobalVariables.C>

#include <G4_Input.C>

void RunSettings(int runnumber, const std::string & /*type*/ = "")
{
  switch (runnumber)
  {
  case 21:  // zero beam xing angle, mvtx rotated
  case 28:  // zero beam xing angle, mvtx rotated
    Input::BEAM_CONFIGURATION = Input::pp_ZEROANGLE;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    break;
  case 22:  // 1.5mRad xing angle, mvtx rotated
  case 29:  // 1.5mRad xing angle, mvtx rotated
    Input::BEAM_CONFIGURATION = Input::pp_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    TRACKING::streaming_mode = true;
    break;
  case 40:  // same as run29 just using pp run 3 pedestals (and pedestal scaling) for calos
    Input::BEAM_CONFIGURATION = Input::pp_RUN3_COLLISIONS;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    TRACKING::streaming_mode = true;
    break;
  case 23:  // AuAu 1mRad xing angle, mvtx rotated
  case 30:  // AuAu 1mRad xing angle, mvtx rotated
    Input::BEAM_CONFIGURATION = Input::AuAu_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    break;
  case 24:  // single particle sims
    break;
  case 25:  // run 25 AuAu: field off
    G4MAGNET::magfield = "0";
    break;
  case 26:  // run 26 ppg02 sims: field off, ppg02 beam settings
    Input::BEAM_CONFIGURATION = Input::ppg02;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    G4MAGNET::magfield = "0";
    std::cout << "use ppg02 settings" << std::endl;
    break;
  case 27:  // run 27 ppg02 sims: field off, ppg02 beam settings 40% strangeness fraction
    Input::BEAM_CONFIGURATION = Input::ppg02;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    G4MAGNET::magfield = "0";
    INPUTHEPMC::HEPMC_STRANGENESS_FRACTION = 40.;
    std::cout << "use ppg02 settings" << std::endl;
    break;
  case 31:  // run 31 ppg08, AuAu 1mRad xing angle, mvtx rotated, flow flucuations enabled
    Input::BEAM_CONFIGURATION = Input::AuAu_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    INPUTHEPMC::FLOW_FLUCTUATIONS = true;
    INPUTHEPMC::FLOW_SCALING = 1.0;
    std::cout << "use ppg08 run31 settings" << std::endl;
    break;
  case 32:  // run 32 ppg08, AuAu 1mRad xing angle, mvtx rotated, flow fluctuations disabled, scale 2
    Input::BEAM_CONFIGURATION = Input::AuAu_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    INPUTHEPMC::FLOW_FLUCTUATIONS = false;
    INPUTHEPMC::FLOW_SCALING = 2.0;
    std::cout << "use ppg08 run32 settings" << std::endl;
    break;
  case 33:  // run 33 ppg08, AuAu 1mRad xing angle, mvtx rotated, flow afterburner disabled
    Input::BEAM_CONFIGURATION = Input::AuAu_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    INPUTHEPMC::FLOW_FLUCTUATIONS = false;
    INPUTHEPMC::FLOW = false;
    INPUTHEPMC::FLOW_SCALING = 0.0;
    std::cout << "use ppg08 run33 settings" << std::endl;
    break;
  case 34:  // 0.5mRad xing angle, mvtx rotated
    Input::BEAM_CONFIGURATION = Input::mRad_05;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    break;
  case 35:  // OO: 0.75mRad xing angle, mvtx rotated, measured vertex mean and width
    Input::BEAM_CONFIGURATION = Input::OO_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    break;
  case 36:  // run 36- ppg14, AuAu 1mRad xing angle, mvtx rotated, flow flucuations enabled, scale factor sqrt(1.3)
    Input::BEAM_CONFIGURATION = Input::AuAu_COLLISION;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    INPUTHEPMC::FLOW_FLUCTUATIONS = true;
    INPUTHEPMC::FLOW_SCALING = 1.14;
    std::cout << "use ppg14 run36 settings" << std::endl;
    break;
  case 37:  // 0.75mRad xing angle, mvtx rotated, OO vertex from intt for dNdEta
    Input::BEAM_CONFIGURATION = Input::OOdNdEta;
    Enable::MVTX_APPLYMISALIGNMENT = true;
    break;
  case 38:  // flat wide z-distribution for calo studies, 0 degxing angle
    Input::BEAM_CONFIGURATION = Input::WIDE_VERTEX;
    break;
  default:
    if (runnumber < 100)
    {
      std::cout << "runnnumber " << runnumber << " not implemented" << std::endl;
      gSystem->Exit(1);
    }
    break;
  }
  // tests use runnumber >= 100, just that we can run them without having to change this macro
  if (runnumber >= 100)
  {
    Input::BEAM_CONFIGURATION = Input::mRad_00;
  }
  return;
}

std::pair<int, int> getCaloPedestalRun(int simrun)
{
  if (simrun == 40)
  {
    return std::make_pair(71668, 200);
  }
  if (simrun == 2025)
  {
    return std::make_pair(71668, 200);
  }
  if (simrun == 2024)
  {
    return std::make_pair(54256, 3260);
  }
  // default 2024
  return std::make_pair(54256, 3260);
}
#endif
