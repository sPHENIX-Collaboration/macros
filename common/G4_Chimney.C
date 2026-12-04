#ifndef MACRO_G4CHIMNEY_C
#define MACRO_G4CHIMNEY_C

#include <GlobalVariables.C>

#include <G4_PlugDoor.C>  // Enable::PLUGDOOR

#include <g4chimney/PHG4ChimneySubsystem.h>

#include <g4main/PHG4Reco.h>
#include <g4main/PHG4Subsystem.h>

#include <TSystem.h>

#include <algorithm>
#include <iostream>

R__LOAD_LIBRARY(libg4chimney.so)

namespace Enable
{
  // chimney: box 1 + tube + contents + box 2 + riser + valve box
  bool CHIMNEY = false;
  // flux return doors around the chimney (replace the plug door), see G4CHIMNEY::door_mode
  bool CHIMNEY_DOORS = false;
  bool CHIMNEY_OVERLAPCHECK = false;
  int CHIMNEY_VERBOSITY = 0;
}  // namespace Enable

namespace G4CHIMNEY
{
  // door_mode: 1 doors with a round hole for the tube
  //            2 doors with a BaBar-type chase in the south door
  //            3 full south door moved beyond the chimney
  int door_mode = 1;

  // outer extent of the chimney (box 2 to z = -421.5 cm, valve box to r = 434 cm)
  // the black hole has to enclose it, with the stock black hole (r 274 cm, z -364 cm)
  // the tube crosses its -z end cap and box 2 / riser / valve box are outside it
  double max_radius = 440.;
  double min_z = -430.;

  // flux return doors (z1/z2: inner/outer face, same z1 as G4_PlugDoor.C)
  double door_z1 = 330.81;
  double door_z2 = 351.13;           // 8 in thick plate
  double door_rout = 269.2;          // 212 in OD
  double door_south_shift = 115.0;   // door_mode 3: south door moved outward by this much
}  // namespace G4CHIMNEY

void ChimneyInit()
{
  if (Enable::CHIMNEY_DOORS && Enable::PLUGDOOR)
  {
    std::cout << "G4_Chimney::ChimneyInit(): Enable::CHIMNEY_DOORS and Enable::PLUGDOOR cannot be set simultaneously" << std::endl;
    gSystem->Exit(1);
  }
  if (Enable::CHIMNEY_DOORS && (G4CHIMNEY::door_mode < 1 || G4CHIMNEY::door_mode > 3))
  {
    std::cout << "G4_Chimney::ChimneyInit(): invalid G4CHIMNEY::door_mode " << G4CHIMNEY::door_mode
              << ", valid values are 1, 2, 3" << std::endl;
    gSystem->Exit(1);
  }
  if (Enable::CHIMNEY)
  {
    BlackHoleGeometry::max_radius = std::max(BlackHoleGeometry::max_radius, G4CHIMNEY::max_radius);
    BlackHoleGeometry::min_z = std::min(BlackHoleGeometry::min_z, G4CHIMNEY::min_z);
  }
  if (Enable::CHIMNEY_DOORS)
  {
    double south_z = G4CHIMNEY::door_z2 + ((G4CHIMNEY::door_mode == 3) ? G4CHIMNEY::door_south_shift : 0.);
    BlackHoleGeometry::max_radius = std::max(BlackHoleGeometry::max_radius, G4CHIMNEY::door_rout);
    BlackHoleGeometry::max_z = std::max(BlackHoleGeometry::max_z, G4CHIMNEY::door_z2);
    BlackHoleGeometry::min_z = std::min(BlackHoleGeometry::min_z, -south_z);
  }
}

// needs to be called after the outer hcal is registered (part 0 is placed inside the HCALOUT envelope)
void Chimney(PHG4Reco *g4Reco)
{
  bool OverlapCheck = Enable::OVERLAPCHECK || Enable::CHIMNEY_OVERLAPCHECK;
  int verbosity = std::max(Enable::VERBOSITY, Enable::CHIMNEY_VERBOSITY);

  if (Enable::CHIMNEY)
  {
    PHG4Subsystem *ohcal = g4Reco->getSubsystem("HCALOUT_0");
    for (int part = 0; part <= 1; ++part)
    {
      if (part == 0 && !ohcal)
      {
        std::cout << "G4_Chimney::Chimney(): no HCALOUT_0, skipping the envelope part" << std::endl;
        continue;
      }
      PHG4ChimneySubsystem *chimney = new PHG4ChimneySubsystem("CHIMNEY", part);
      chimney->OverlapCheck(OverlapCheck);
      chimney->Verbosity(verbosity);
      if (part == 0)
      {
        chimney->SetMotherSubsystem(ohcal);
      }
      g4Reco->registerSubsystem(chimney);
    }
  }
  if (Enable::CHIMNEY_DOORS)
  {
    PHG4ChimneySubsystem *doors = new PHG4ChimneySubsystem("CHIMNEY", 2);
    doors->set_int_param("door_mode", G4CHIMNEY::door_mode);
    doors->set_double_param("door_z1", G4CHIMNEY::door_z1);
    doors->set_double_param("door_z2", G4CHIMNEY::door_z2);
    doors->set_double_param("door_rout", G4CHIMNEY::door_rout);
    doors->set_double_param("door_south_shift", G4CHIMNEY::door_south_shift);
    doors->OverlapCheck(OverlapCheck);
    doors->Verbosity(verbosity);
    g4Reco->registerSubsystem(doors);
  }
  if (verbosity > 0)
  {
    std::cout << "G4_Chimney::Chimney(): chimney " << Enable::CHIMNEY
              << ", doors " << Enable::CHIMNEY_DOORS << " (door mode " << G4CHIMNEY::door_mode << ")" << std::endl;
  }
}
#endif
