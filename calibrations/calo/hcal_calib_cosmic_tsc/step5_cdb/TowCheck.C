// TowCheck.C: SubsysReco that counts, inside each event, the HCal towers flagged hot and the mean energy of good towers
// in TOWERINFO_CALIB_<DET>, and the GeV per ADC implied by calibrated energy / raw ADC of TOWERS_<DET> for chosen towers.
#include <fun4all/SubsysReco.h>
#include <fun4all/Fun4AllReturnCodes.h>
#include <phool/getClass.h>
#include <phool/PHCompositeNode.h>
#include <calobase/TowerInfoContainer.h>
#include <calobase/TowerInfo.h>
#include <calobase/TowerInfoDefs.h>
#include <iostream>
#include <string>
#include <vector>
class TowCheck : public SubsysReco
{
 public:
  TowCheck() : SubsysReco("TowCheck") {}
  std::vector<std::pair<int, int>> probe;   // (ieta, iphi) towers whose energy / ADC is printed, OHCal
  int process_event(PHCompositeNode *top) override
  {
    const char *det[2] = {"HCALIN", "HCALOUT"};
    for (int d = 0; d < 2; ++d)
    {
      TowerInfoContainer *c = findNode::getClass<TowerInfoContainer>(top, std::string("TOWERINFO_CALIB_") + det[d]);
      TowerInfoContainer *r = findNode::getClass<TowerInfoContainer>(top, std::string("TOWERS_") + det[d]);
      if (!c || !r) continue;
      int h = 0;
      for (unsigned int k = 0; k < c->size(); ++k)
      {
        TowerInfo *tw = c->get_tower_at_channel(k);
        if (tw->get_isHot()) ++h;
        if (tw->get_isGood()) { sumE[d] += tw->get_energy(); ++nE[d]; }
      }
      if (nev == 0) nhot[d] = h;
      if (d == 1)
        for (size_t i = 0; i < probe.size(); ++i)
        {
          unsigned int key = TowerInfoDefs::encode_hcal(probe[i].first, probe[i].second);
          TowerInfo *tc = c->get_tower_at_key(key); TowerInfo *tr = r->get_tower_at_key(key);
          if (ratio.size() < probe.size()) ratio.resize(probe.size(), -1);
          if (tc && tr && tr->get_energy() > 200 && ratio[i] < 0) ratio[i] = tc->get_energy() / tr->get_energy();
        }
    }
    ++nev;
    return Fun4AllReturnCodes::EVENT_OK;
  }
  int End(PHCompositeNode *) override
  {
    const char *det[2] = {"HCALIN", "HCALOUT"};
    for (int d = 0; d < 2; ++d)
      std::cout << "TOWCHECK " << det[d] << ": events " << nev << ", towers flagged hot in the first event " << nhot[d]
                << ", mean energy per good tower " << (nE[d] ? 1000. * sumE[d] / nE[d] : 0.) << " MeV" << std::endl;
    for (size_t i = 0; i < ratio.size(); ++i) std::cout << "TOWCHECK HCALOUT probe " << i << " energy / ADC " << ratio[i] << std::endl;
    return 0;
  }
  double sumE[2] = {0, 0};
  long nE[2] = {0, 0};
  int nhot[2] = {-1, -1};
  int nev = 0;
  std::vector<double> ratio;
};
