// HitQAMod.C (2026-12-06): stand-alone QA of tag v20261206 read through the reconstruction. Any scaled GL1 bit 10-14 (MBD coincidence triggers, the mix changes by run), offline MBD |z| < 10 cm.
// Per tower: hits (good tower above 0.1 GeV IHCal, 0.3 GeV OHCal), summed energy of good towers, good tower-events. Per event: hits and energy sums (sum, sum of squares).
// SwapPairs: for productions made before the IHCal cable-swap fix (coresoftware 11a3dc7b8), exchange the five IHCal pairs in TOWERS_HCALIN before
// CaloTowerStatus and CaloTowerCalib, i.e. what a production with the fix gives.
#include <fun4all/SubsysReco.h>
#include <fun4all/Fun4AllReturnCodes.h>
#include <phool/getClass.h>
#include <phool/PHCompositeNode.h>
#include <calobase/TowerInfoContainer.h>
#include <calobase/TowerInfo.h>
#include <calobase/TowerInfoDefs.h>
#include <ffarawobjects/Gl1Packet.h>
#include <mbd/MbdOut.h>
#include <cstdio>
#include <vector>
#include <string>
class SwapPairs : public SubsysReco
{
 public:
  SwapPairs() : SubsysReco("SwapPairs") {}
  int process_event(PHCompositeNode *top) override
  {
    TowerInfoContainer *c = findNode::getClass<TowerInfoContainer>(top, "TOWERS_HCALIN");
    if (!c) return Fun4AllReturnCodes::EVENT_OK;
    const int P[5][3] = {{10, 18, 19}, {10, 60, 61}, {10, 62, 63}, {13, 60, 61}, {13, 62, 63}};
    for (auto &p : P)
    {
      TowerInfo *a = c->get_tower_at_key(TowerInfoDefs::encode_hcal(p[0], p[1])), *b = c->get_tower_at_key(TowerInfoDefs::encode_hcal(p[0], p[2]));
      if (!a || !b) continue;
      float e = a->get_energy(), t = a->get_time(), x = a->get_chi2(), pd = a->get_pedestal(); unsigned char s = a->get_status();
      a->set_energy(b->get_energy()); a->set_time(b->get_time()); a->set_chi2(b->get_chi2()); a->set_pedestal(b->get_pedestal()); a->set_status(b->get_status());
      b->set_energy(e); b->set_time(t); b->set_chi2(x); b->set_pedestal(pd); b->set_status(s);
    }
    ++nsw; return Fun4AllReturnCodes::EVENT_OK;
  }
  long nsw = 0;
};
class HitQA : public SubsysReco
{
 public:
  HitQA(const std::string &o) : SubsysReco("HitQA"), out(o), hit(2 * 1536, 0), esum(2 * 1536, 0), good(2 * 1536, 0) {}
  int process_event(PHCompositeNode *top) override
  {
    Gl1Packet *gl1 = findNode::getClass<Gl1Packet>(top, 14001);
    if (!gl1) gl1 = findNode::getClass<Gl1Packet>(top, "GL1Packet");
    if (!gl1) gl1 = findNode::getClass<Gl1Packet>(top, "GL1RAWHIT");
    if (!gl1) { ++nogl1; return Fun4AllReturnCodes::EVENT_OK; }
    if ((((uint64_t) gl1->lValue(0, "ScaledVector") >> 10) & 0x1FU) == 0) return Fun4AllReturnCodes::EVENT_OK;   // any scaled MBD coincidence bit 10-14 (names differ by run)
    MbdOut *m = findNode::getClass<MbdOut>(top, "MbdOut");
    if (!m) return Fun4AllReturnCodes::EVENT_OK;
    float z = m->get_zvtx(); if (!(std::abs(z) < 10)) return Fun4AllReturnCodes::EVENT_OK;
    ++nev;
    const char *det[2] = {"HCALIN", "HCALOUT"}; const float thr[2] = {0.1f, 0.3f};
    for (int d = 0; d < 2; ++d)
    {
      TowerInfoContainer *c = findNode::getClass<TowerInfoContainer>(top, std::string("TOWERINFO_CALIB_") + det[d]);
      if (!c) continue;
      double h = 0, es = 0;
      for (unsigned int k = 0; k < c->size(); ++k)
      {
        TowerInfo *tw = c->get_tower_at_channel(k);
        if (!tw->get_isGood()) continue;
        unsigned int key = c->encode_key(k); int t = TowerInfoDefs::getCaloTowerEtaBin(key) * 64 + TowerInfoDefs::getCaloTowerPhiBin(key);
        float e = tw->get_energy(); good[d * 1536 + t] += 1; esum[d * 1536 + t] += e; es += e;
        if (e > thr[d]) { hit[d * 1536 + t] += 1; h += 1; }
      }
      sh[d] += h; sh2[d] += h * h; se[d] += es; se2[d] += es * es;
    }
    return Fun4AllReturnCodes::EVENT_OK;
  }
  int End(PHCompositeNode *) override
  {
    FILE *f = fopen((out + ".txt").c_str(), "w");
    fprintf(f, "# events %ld nogl1 %ld | IHCal hits sum %.6g sumsq %.6g esum %.6g sumsq %.6g | OHCal hits sum %.6g sumsq %.6g esum %.6g sumsq %.6g\n", nev, nogl1, sh[0], sh2[0], se[0], se2[0], sh[1], sh2[1], se[1], se2[1]);
    for (int i = 0; i < 2 * 1536; ++i) fprintf(f, "%d %d %d %.0f %.6g %.0f\n", i / 1536, (i % 1536) / 64, i % 64, hit[i], esum[i], good[i]);
    fclose(f); return 0;
  }
  std::string out; std::vector<double> hit, esum, good; long nev = 0, nogl1 = 0; double sh[2] = {0, 0}, sh2[2] = {0, 0}, se[2] = {0, 0}, se2[2] = {0, 0};
};
