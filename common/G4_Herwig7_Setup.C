#ifndef MACRO_G4HERWIG7SETUP_C
#define MACRO_G4HERWIG7SETUP_C

#include <G4_Input.C>

#include <phherwig7/PHHerwig7JetTrigger.h>
#include <phherwig7/PHHerwig7ParticleTrigger.h>

#include <filesystem>
#include <format>

void Herwig7_Generator_Setup(const std::string &jettrigger, const int index = 0)
{
  if (!Input::HERWIG7)
  {
    return;
  }
  std::string herwig7_config_dir = std::string(getenv("CALIBRATIONROOT")) + "/Generators/Herwig7/in/";
  std::string herwig7_config_file;
  if (jettrigger == "MB")
  {
    herwig7_config_file = "mb200_sphenix_s1.in";
  }
  // Photon Jets:
  else if (jettrigger == "PhotonJet5")
  {
    herwig7_config_file = "Herwig_Photon5_direct.in";
  }
  else if (jettrigger == "PhotonJet5Frag")
  {
    herwig7_config_file = "Herwig_Photon5_frag.in";
  }
  else if (jettrigger == "PhotonJet10")
  {
    herwig7_config_file = "Herwig_Photon10_direct.in";
  }
  else if (jettrigger == "PhotonJet10Frag")
  {
    herwig7_config_file = "Herwig_Photon10_frag.in";
  }
  else if (jettrigger == "PhotonJet20")
  {
    herwig7_config_file = "Herwig_Photon20_direct.in";
  }
  else if (jettrigger == "PhotonJet20Frag")
  {
    herwig7_config_file = "Herwig_Photon20_frag.in";
  }
  else if (jettrigger.find("Jet") !=  std::string::npos)
  {
    herwig7_config_file = std::format("Herwig_{}.in",jettrigger);
  }
  else
  {
    std::cout << "Invalid jet trigger " << jettrigger << std::endl;
    gSystem->Exit(1);
  }
  std::string full_config_file = herwig7_config_dir + herwig7_config_file;
  std::cout << "Herwig: reading " << full_config_file << std::endl;
  if (!std::filesystem::exists(full_config_file))
  {
    std::cout << full_config_file << " not found" << std::endl;
    gSystem->Exit(1);
  }
  HERWIG7::config_file[index] = full_config_file;
}

void Herwig7_Trigger_Setup(const std::string &jettrigger, const int index = 0)
{
  if (!Input::HERWIG7)
  {
    return;
  }
  if (jettrigger == "MB")
  {
    std::cout << "Herwig7 Trigger Setup: Using MB - no cuts" << std::endl;
  }
  else
  {
    PHHerwig7GenTrigger *GenTrigger = nullptr;
    if (jettrigger.find("Photon") != std::string::npos)
    {
      PHHerwig7ParticleTrigger *Trigger = new PHHerwig7ParticleTrigger(jettrigger);

      Trigger->SetEtaHighLow(1.5, -1.5);
      Trigger->SetStableParticleOnly(true);
      Trigger->SetPromptOnly(true);
      Trigger->AddParticles(22);
      GenTrigger = dynamic_cast<PHHerwig7GenTrigger *>(Trigger);
      if (jettrigger.find("PhotonJet5") != std::string::npos)
      {
        Trigger->SetPtLow(5);
      }
      else if (jettrigger.find("PhotonJet10") != std::string::npos)
      {
        Trigger->SetPtLow(10);
      }
      else if (jettrigger.find("PhotonJet20") != std::string::npos)
      {
        Trigger->SetPtLow(20);
      }
      else
      {
        std::cout << "Invalid jet trigger " << jettrigger << std::endl;
        gSystem->Exit(1);
      }
      Trigger->PrintConfig();
    }
    else
    {
      PHHerwig7JetTrigger *Trigger = new PHHerwig7JetTrigger(jettrigger);
      Trigger->SetEtaHighLow(1.5, -1.5);
      Trigger->SetJetR(0.4);
      Trigger->SetMinJetPt(std::stod(jettrigger.substr(3)));
      Trigger->PrintConfig();
      GenTrigger = dynamic_cast<PHHerwig7GenTrigger *>(Trigger);
    }
    INPUTGENERATOR::Herwig7[index]->register_trigger(GenTrigger);
  }
  //! Nominal collision geometry is selected by Input::BEAM_CONFIGURATION
  Input::ApplysPHENIXBeamParameter(INPUTGENERATOR::Herwig7);
}

#endif  // MACRO_G4HERWIG7SETUP_C
