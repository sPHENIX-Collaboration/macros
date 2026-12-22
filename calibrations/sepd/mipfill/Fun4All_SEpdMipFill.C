// Fun4All_SEpdMipFill.C -- per-tile sEPD ADC spectra for the MIP calibration (one input segment).
//
// Chain: MbdReco, GlobalVertexReco, [ZDC towers, ZdcReco, MinimumBiasClassifier, CentralityReco],
//        SEpdMipEventSelect (events that fail are not processed further),
//        sEPD CaloTowerBuilder (template fit of the raw waveforms, template + channel map from the CDB),
//        SEpdMipCalib (fills h_tile_arm<a>_sec<s>_tile<t>, 5100 bins -100..5000 ADC, non-ZS instrumented towers).
// Output: the spectra + hNev / hCent / hCentCheck (selection) + TNamed "info" (inputs, tag, template, map).
//
// system  inputs (in1, in2, in3)                                           selection (all: MB trigger bits 10-15,
//                                                                            |MBD t0| <= 2.5 ns, |z| <= 10 cm)
//   auau    DST_SEPD_RAW, DST_CALOFITTING, DST_ZDC_RAW                      centrality 70-90%
//   oo      DST_TRIGGERED_EVENT_seb18, DST_TRIGGERED_EVENT_seb20, -         centrality 50-90%
//   pp      DST_SEPD_RAW, DST_CALOFITTING, -                  (2025 pp)     no centrality
//   pp24    DST_TRIGGERED_EVENT_seb18, DST_TRIGGERED_EVENT_seb20, - (2024)  no centrality
// centLo / centHi >= 0 override the centrality range (auau, oo only).
//
//   root -l -b -q 'Fun4All_SEpdMipFill.C("auau","raw.root","calofit.root","zdc.root","out.root",78894)'
#include <sepdmipfill/SEpdMipCalib.h>
#include <sepdmipfill/SEpdMipEventSelect.h>

#include <caloreco/CaloTowerBuilder.h>
#include <caloreco/CaloTowerDefs.h>
#include <caloreco/CaloWaveformProcessing.h>
#include <calotrigger/MinimumBiasClassifier.h>
#include <calotrigger/MinimumBiasInfo.h>
#include <centrality/CentralityReco.h>
#include <ffamodules/CDBInterface.h>
#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllServer.h>
#include <globalvertex/GlobalVertexReco.h>
#include <mbd/MbdReco.h>
#include <phool/recoConsts.h>
#include <zdcinfo/ZdcReco.h>

#include <TSystem.h>

#include <iostream>
#include <string>

R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libffamodules.so)
R__LOAD_LIBRARY(libcalo_reco.so)
R__LOAD_LIBRARY(libmbd.so)
R__LOAD_LIBRARY(libglobalvertex.so)
R__LOAD_LIBRARY(libzdcinfo.so)
R__LOAD_LIBRARY(libcalotrigger.so)
R__LOAD_LIBRARY(libcentrality.so)
R__LOAD_LIBRARY(libsepdmipfill.so)

void Fun4All_SEpdMipFill(const std::string &system, const std::string &in1, const std::string &in2, const std::string &in3,
                         const std::string &out, int run, int nEvents = 0, const std::string &cdbTag = "newcdbtag",
                         int centLo = -1, int centHi = -1)
{
  int lo = -1;
  int hi = -1;
  bool triggered = false;  // inputs = DST_TRIGGERED_EVENT seb18 + seb20
  if (system == "auau")
  {
    lo = 70;
    hi = 90;
  }
  else if (system == "oo")
  {
    lo = 50;
    hi = 90;
    triggered = true;
  }
  else if (system == "pp")
  {
  }
  else if (system == "pp24")
  {
    triggered = true;
  }
  else
  {
    std::cout << "Fun4All_SEpdMipFill: unknown system " << system << " (auau, oo, pp, pp24)" << std::endl;
    gSystem->Exit(1);
  }
  const bool useCentrality = (lo >= 0);
  if (useCentrality && centLo >= 0) lo = centLo;
  if (useCentrality && centHi >= 0) hi = centHi;

  Fun4AllServer *se = Fun4AllServer::instance();
  se->Verbosity(0);
  recoConsts *rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", cdbTag);
  rc->set_uint64Flag("TIMESTAMP", run);
  CDBInterface::instance()->Verbosity(0);
  const std::string tmpl = CDBInterface::instance()->getUrl("SEPD_TEMPLATE");
  const std::string map = CDBInterface::instance()->getUrl("SEPD_CHANNELMAP2");
  std::cout << "system " << system << " run " << run << " tag " << cdbTag << std::endl
            << " SEPD_TEMPLATE = " << tmpl << std::endl
            << " SEPD_CHANNELMAP2 = " << map << std::endl;

  se->registerSubsystem(new MbdReco());
  se->registerSubsystem(new GlobalVertexReco());
  if (useCentrality)
  {
    CaloTowerBuilder *caZDC = new CaloTowerBuilder("ZDCBUILDER");
    caZDC->set_detector_type(CaloTowerDefs::ZDC);
    caZDC->set_builder_type(CaloTowerDefs::kPRDFTowerv4);
    caZDC->set_processing_type(CaloWaveformProcessing::FAST);
    se->registerSubsystem(caZDC);
    ZdcReco *zdcreco = new ZdcReco();
    zdcreco->set_zdc1_cut(0.0);
    zdcreco->set_zdc2_cut(0.0);
    se->registerSubsystem(zdcreco);
    // species sets the minimum-bias definition used for the centrality (O+O: no ZDC requirement,
    // one MBD hit per side, pile-up rejection); the default is Au+Au
    MinimumBiasClassifier *mb = new MinimumBiasClassifier();
    mb->setSpecies(system == "oo" ? MinimumBiasInfo::SPECIES::OO : MinimumBiasInfo::SPECIES::AUAU);
    se->registerSubsystem(mb);
    se->registerSubsystem(new CentralityReco());
  }

  SEpdMipEventSelect *sel = new SEpdMipEventSelect();
  sel->SetTriggerMask(0xfc00ULL);  // GL1 scaled bits 10-15
  if (useCentrality)
  {
    sel->SetCentralityRange(lo, hi);
  }
  else
  {
    sel->SetUseCentrality(false);
  }
  sel->SetMbdT0Cut(2.5);
  sel->SetVertexZCut(10.0);
  se->registerSubsystem(sel);

  CaloTowerBuilder *caEPD = new CaloTowerBuilder("SEPDBUILDER");
  caEPD->set_detector_type(CaloTowerDefs::SEPD);
  caEPD->set_builder_type(CaloTowerDefs::kPRDFTowerv4);
  caEPD->set_processing_type(CaloWaveformProcessing::TEMPLATE);
  se->registerSubsystem(caEPD);

  SEpdMipCalib *fill = new SEpdMipCalib();
  fill->SetInputNodeName("TOWERS_SEPD");
  fill->SetOutputFileName(out);
  fill->SetHistogramBins(5100);
  fill->SetHistogramRange(-100, 5000);
  fill->SetMinEnergyCut(-100);
  fill->SetMaxEnergyCut(5000);
  fill->SetRequireVertex(false);  // cuts are in SEpdMipEventSelect
  fill->SetEventSelect(sel);
  fill->SetInfo("system=" + system + " run=" + std::to_string(run) + " tag=" + cdbTag + " selection: " + sel->Description() +
                " template=" + tmpl + " map=" + map + " in1=" + in1 + " in2=" + in2 + " in3=" + in3);
  se->registerSubsystem(fill);

  auto addin = [&](const std::string &name, const std::string &f)
  {
    if (f.empty() || f == "NONE") return;
    Fun4AllDstInputManager *in = new Fun4AllDstInputManager(name);
    in->fileopen(f);
    se->registerInputManager(in);
  };
  if (triggered)
  {
    addin("DST_SEB18", in1);
    addin("DST_SEB20", in2);
  }
  else
  {
    addin("DSTsepdraw", in1);
    addin("DSTcalofit", in2);
    addin("DSTzdcraw", in3);
  }
  se->run(nEvents);
  se->End();
  delete se;
}
