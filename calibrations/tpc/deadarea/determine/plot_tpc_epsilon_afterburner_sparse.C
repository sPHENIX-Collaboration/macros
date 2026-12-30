// ROOT: root -l -b -q 'plot_tpc_epsilon_hv75_safe_exclusive.C(79513)'
#include <TFile.h>
#include <TSystem.h>
#include <TH1.h>
#include <TH2F.h>
#include <TH1D.h>
#include <TBox.h>
#include <TLegend.h>
#include <TLatex.h>
#include <iomanip>
#include <TCanvas.h>
#include <TStyle.h>
#include <TTree.h>
#include <TError.h>
#include <TLine.h>
#include <TString.h>
#include <TPad.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>


namespace {
std::vector<std::string> fields(const std::string& s) {
  std::vector<std::string> v; std::stringstream ss(s); std::string x;
  while(std::getline(ss,x,',')) {if(!x.empty()&&x.back()=='\r')x.pop_back();v.push_back(x);}
  return v;
}
int column(const std::vector<std::string>& h, const std::vector<std::string>& choices) {
  for(const auto &name:choices) for(size_t i=0;i<h.size();++i) if(h[i]==name)return i;
  return -1;
}
double median(std::vector<double> v) {
  if(v.empty())return NAN;
  auto m=v.size()/2;std::nth_element(v.begin(),v.begin()+m,v.end());
  double result=v[m];
  if(v.size()%2==0) {std::nth_element(v.begin(),v.begin()+m-1,v.end());result=(result+v[m-1])/2;}
  return result;
}

// Geometry helpers reproduce the original layer and stripe expressions.
// Region indices are zero-based; HV stripe bins in CSV output are one-based.
constexpr int padsInLayer(int layerNumber)
{
  if (layerNumber<=22)
  {
    return 94;
  }
  if (layerNumber<=38)
  {
    return 128;
  }
  return 192;
}

constexpr int regionIndex(int layerNumber)
{
  if (layerNumber<=22)
  {
    return 0;
  }
  if (layerNumber<=38)
  {
    return 1;
  }
  return 2;
}

constexpr int hvStripeIndex(int layerNumber, int padIndex)
{
  if (layerNumber<=22)
  {
    return (layerNumber-7)/2;
  }
  if (layerNumber<=38)
  {
    return 8+layerNumber-23;
  }
  return 24+2*(layerNumber-39)+(padIndex>=96);
}

constexpr int padCategory(int padIndex, int numberOfPads)
{
  if (padIndex==0 || padIndex==numberOfPads-1)
  {
    return 3;
  }
  if (padIndex==1 || padIndex==numberOfPads-2)
  {
    return 2;
  }
  return 1;
}

constexpr int feesInRegion(int region)
{
  if (region==0)
  {
    return 6;
  }
  if (region==1)
  {
    return 8;
  }
  return 12;
}

constexpr int hvStripeRegion(int stripeIndex)
{
  if (stripeIndex<8)
  {
    return 1;
  }
  if (stripeIndex<24)
  {
    return 2;
  }
  return 3;
}

constexpr int hvStripeNumber(int stripeIndex)
{
  if (stripeIndex<8)
  {
    return stripeIndex+1;
  }
  if (stripeIndex<24)
  {
    return stripeIndex-7;
  }
  return (stripeIndex-24)/2+1;
}

constexpr char hvStripeHalf(int stripeIndex)
{
  if (stripeIndex<24)
  {
    return '-';
  }
  return stripeIndex%2?'b':'a';
}
}


// Keep the validated analysis stages and their shared state together.
// NOLINTNEXTLINE(hicpp-function-size,readability-function-size)
void plot_tpc_epsilon_afterburner_sparse(int run=79513, const char* mapfile="../tpc_electronics_with_cdb.csv", const char* directory="../TPCMON", bool applyHalfSectorCorrection=true) {
  double LEFT     = 0.70;
  double RIGHT    = 1./LEFT;
  double FRACTION = .70;
  double PEAK_SEARCH_MIN = 0.20;


  TH1::AddDirectory(false);
  gSystem->mkdir("../onlmon/csv",true);
  gSystem->mkdir("../onlmon/root",true);
  gSystem->mkdir("../onlmon/pdf",true);
  // Prevent a failed rerun from leaving a stale COMPLETE marker.
  gSystem->Unlink(Form("../onlmon/csv/tpc_run_summary_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  gSystem->Unlink(Form("../onlmon/csv/tpc_dead_channels_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  constexpr double hvThreshold=0.75;
  std::ifstream in(mapfile);std::string line;
  if(!in||!std::getline(in,line)){Error("plot_tpc_epsilon","Cannot read mapping CSV");return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  auto csvHeader=fields(line);
  int ce=column(csvHeader,{"ebdc","EBDC"});
  int cs=column(csvHeader,{"server_id"});
  int cx=column(csvHeader,{"poms_x"});
  int cb=column(csvHeader,{"root_bin"});
  int cl=column(csvHeader,{"layer","cdb_layer"});
  int cside=column(csvHeader,{"side"});
  int cphi=column(csvHeader,{"phi","cdb_phi"});
  if((ce<0&&cs<0)||(cx<0&&cb<0)||cl<0||cphi<0) {
    std::cerr<<"CSV headers:";for(auto &x:csvHeader)std::cerr<<" ["<<x<<"]";
    std::cerr<<"\nNeed ebdc or server_id; poms_x or root_bin; layer and phi.\n";return;
  }
  std::array<std::array<int,6656>,24> layer{};
  std::array<std::array<int,6656>,24> side{};
  std::array<std::array<int,6656>,24> phiIndex{};
  std::array<std::array<double,6656>,24> localPhi{};
  for(auto &v:layer)v.fill(-1);
  for(auto &v:side)v.fill(-1);
  for(auto &v:phiIndex)v.fill(-1);
  int rows=0;
  int duplicate=0;
  int tracking=0;
  int other=0;
  while(std::getline(in,line)) {
    if(line.empty())continue;
    auto f=fields(line);
    try {
      int e=ce>=0?std::stoi(f.at(ce)):std::stoi(f.at(cs))%24;
      int b=cx>=0?std::stoi(f.at(cx))+1:std::stoi(f.at(cb));
      int l=std::stoi(f.at(cl));
      const int defaultSide=e<12?1:0;
      int s=cside>=0?std::stoi(f.at(cside)):defaultSide;
      if(e<0||e>=24||b<1||b>6656||s<0||s>1) {Error("plot_tpc_epsilon","Invalid mapping entry");return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
      if(layer[e][b-1]>=0){++duplicate;continue;}
      layer[e][b-1]=l;side[e][b-1]=s;
      localPhi[e][b-1]=std::stod(f.at(cphi));
      if(l>=7&&l<=54)++tracking;else ++other;
      ++rows;
    } catch(...) {Error("plot_tpc_epsilon","CSV parse error at data row %d",rows+1);return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  std::cout<<"Map: "<<rows<<" entries, "<<tracking<<" tracking, "<<other
           <<" antenna/other, "<<duplicate<<" duplicates\n";
  if(tracking!=24*6624||duplicate) Warning("plot_tpc_epsilon","Unexpected map totals; check mapping"); // NOLINT(hicpp-vararg) -- ROOT formatting API.

  // Within each module (EBDC) and layer, sort the CDB local phi coordinates.
  // Only the two ends matter for category selection, so orientation is irrelevant.
  // Abort on unexpected multiplicities rather than silently misidentify edge pads.
  for(int e=0;e<24;++e)for(int l=7;l<=54;++l){
    std::vector<std::pair<double,int>> pads;
    for(int b=0;b<6656;++b)if(layer[e][b]==l) pads.emplace_back(localPhi[e][b],b);
    int expected=padsInLayer(l);
    if((int)pads.size()!=expected){
      Error("plot_tpc_epsilon","EBDC %d layer %d: %zu pads, expected %d",e,l,pads.size(),expected);return; // NOLINT(hicpp-vararg) -- ROOT formatting API.
    }
    std::sort(pads.begin(),pads.end());
    for(int i=1;i<expected;++i)if(std::abs(pads[i].first-pads[i-1].first)<1e-10){
      Error("plot_tpc_epsilon","Duplicate phi at EBDC %d layer %d",e,l);return; // NOLINT(hicpp-vararg) -- ROOT formatting API.
    }
    for(int i=0;i<expected;++i)phiIndex[e][pads[i].second]=i;
  }

  // ================================================================
  // PRE-ANALYSIS: independent TPCMON half-sector responses.
  // The legacy HV/FEE/SAMPA/WTF analysis below runs ONLY after this.
  // ================================================================
  const int mc_sectors[12]={5,4,3,2,1,0,11,10,9,8,7,6};
  const char* halfSides[2]={"South","North"};
  const TString pdfName=Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  std::ofstream normCsv(Form("../onlmon/csv/tpc_afterburner_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  std::ofstream normLog(Form("../onlmon/csv/tpc_afterburner_%d.log",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  if(!normCsv||!normLog){Error("afterburner","Cannot open normalization log/CSV");return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  normCsv << "run,side,sector,ebdc,tpcmon,always,eligible_safe,peak_epsilon,peak_bin_count,"
             "in_band,total_safe,band_fraction,correction,status,undefined_nonzero_bins\n";
  auto report=[&](const std::string& message){std::cout<<message<<'\n';normLog<<message<<'\n';};
  report(Form("AFTERBURNER run=%d search_min=%.2f band=[%.2f*peak,%.2f*peak] min_fraction=%.2f",run,PEAK_SEARCH_MIN,LEFT,RIGHT,FRACTION)); // NOLINT(hicpp-vararg) -- ROOT formatting API.

  std::array<std::array<std::unique_ptr<TH1>,2>,24> halfResponse;
  // Fixed channel-to-half assignment, validated across 12 runs (69238--82703).
  // ROOT bin numbering is 1-based; 0 means TPCMON e, 1 means TPCMON e+24.
  // These intervals describe physical wiring, NOT run-dependent occupancy.
  auto wiredHalf=[](int b)->int {
    if(b>=1    && b<=1024)return 1;
    if(b>=1025 && b<=2560)return 0;
    if(b>=2561 && b<=3584)return 1;
    if(b>=3585 && b<=5376)return 0;
    if(b>=5377 && b<=6656)return 1;
    return -1;
  };
  int undefinedNonzero[24][2]={{0}};
  std::array<std::array<std::vector<int>,2>,24> anomalyExamples;
  double always[24][2]={{0}};
  for(int e=0;e<24;++e) {
    for(int k=0;k<2;++k) {
      const int server=e+24*k;
      std::unique_ptr<TFile> file(TFile::Open(Form("%s/Run_%d-TPCMON_%d.root",directory,run,server))); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      if(!file||file->IsZombie()){Error("afterburner","Cannot read TPCMON %d",server);return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
      auto* p=dynamic_cast<TH1*>(file->Get("Channels_in_Packet"));
      auto* n=dynamic_cast<TH1*>(file->Get("Channels_Always"));
      if(!p||!n||p->GetNbinsX()!=6656){Error("afterburner","Bad histograms TPCMON %d",server);return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
      always[e][k]=n->GetBinContent(1);
      if(!(always[e][k]>0)){Error("afterburner","Bad Channels_Always TPCMON %d",server);return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
      halfResponse[e][k].reset(dynamic_cast<TH1*>(p->Clone(Form("pre_half_tpcmon_%02d",server)))); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      halfResponse[e][k]->Scale(1./always[e][k]);
    }
    // A few stray single counts in an unwired half were observed in validation.
    // Report them, but NEVER veto normalization or abort production.
    for(int k=0;k<2;++k)for(int b=1;b<=6656;++b){
      if(wiredHalf(b)==k)continue;
      if(halfResponse[e][k]->GetBinContent(b)!=0){
        ++undefinedNonzero[e][k];
        if(anomalyExamples[e][k].size()<8)anomalyExamples[e][k].push_back(b);
      }
    }
  }

  // Provisional common side/layer medians from the uncorrected half responses.
  // The reference is NEVER computed separately for a sector or an HV stripe.
  std::array<std::array<std::vector<double>,55>,2> preliminarySamples;
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int k=wiredHalf(b);
    if(k>=0)
      preliminarySamples[s][l].push_back(halfResponse[e][k]->GetBinContent(b));
  }
  double preliminaryMed[2][55]={{0}};
  for(int s=0;s<2;++s)for(int l=7;l<=54;++l){
    preliminaryMed[s][l]=median(preliminarySamples[s][l]);
    if(!(preliminaryMed[s][l]>0)){
      Error("afterburner","Invalid preliminary median side=%d layer=%d",s,l);return; // NOLINT(hicpp-vararg) -- ROOT formatting API.
    }
  }

  std::array<std::array<std::array<std::unique_ptr<TH2F>,2>,12>,2> prePlots;
  std::array<std::array<std::array<std::unique_ptr<TH1D>,2>,12>,2> preProjections;
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int k=0;k<2;++k){
    const int e=(5-sec+12)%12+(s==0?12:0);
    const int server=e+24*k;
    prePlots[s][sec][k].reset(new TH2F(
      Form("pre_half_%s_sector%02d_tpcmon%02d",s==1?"north":"south",sec,server), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d TPCMON %d BEFORE correction;Layer;Preliminary #epsilon",run,halfSides[s],sec,server), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      52,4.5,56.5,256,-0.2,3));
    preProjections[s][sec][k].reset(new TH1D(
      Form("pre_projection_%s_sector%02d_tpcmon%02d",s==1?"north":"south",sec,server), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d TPCMON %d;Preliminary #epsilon;SAFE pads",run,halfSides[s],sec,server), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      256,-0.2,3));
  }
  // The same SAFE-pad definition as the full analysis. Preliminary histograms
  // exclude exactly zero response; undefined bins are excluded by fixed wiring.
  // Positive-response underflow/overflow remain eligible for the fraction.
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int nphi=padsInLayer(l);
    const int idx=phiIndex[e][b-1];
    if(idx<2||idx>=nphi-2)continue;
    const int k=wiredHalf(b);
    const int sec=mc_sectors[e%12];
    if(k<0)continue;
    const double ep=halfResponse[e][k]->GetBinContent(b)/preliminaryMed[s][l];
    if(!std::isfinite(ep)||ep==0.)continue;
    prePlots[s][sec][k]->Fill(l,ep);
    preProjections[s][sec][k]->Fill(ep);
  }

  struct NormResult {
    double peak=NAN, fraction=0, correction=1;
    int total=0,inBand=0,peakCount=0;
    bool accepted=false;
  };
  NormResult norm[24][2];
  // Search above PEAK_SEARCH_MIN. Evaluate the band among positive-response
  // SAFE pads only, including underflow and overflow; exclude exact zeroes.
  for(int e=0;e<24;++e)for(int k=0;k<2;++k){
    const int s=e<12?1:0;
    const int sec=mc_sectors[e%12];
    const int server=e+24*k;
    auto* proj=preProjections[s][sec][k].get();
    auto &result=norm[e][k];
    int bestBin=-1;double bestCount=0;
    for(int ib=1;ib<=proj->GetNbinsX();++ib){
      if(proj->GetBinCenter(ib)<PEAK_SEARCH_MIN)continue;
      if(proj->GetBinContent(ib)>bestCount){bestCount=proj->GetBinContent(ib);bestBin=ib;}
    }
    if(bestBin>0){
      result.peak=proj->GetBinCenter(bestBin);
      result.peakCount=int(bestCount);
    }
    for(int b=1;b<=6656;++b){
      const int l=layer[e][b-1];
      const int ss=side[e][b-1];
      if(l<7||l>54||ss<0||ss>1)continue;
      const int nphi=padsInLayer(l);
      const int idx=phiIndex[e][b-1];
      if(idx<2||idx>=nphi-2)continue;
      if(wiredHalf(b)!=k)continue;
      const double ep=halfResponse[e][k]->GetBinContent(b)/preliminaryMed[ss][l];
      if(!std::isfinite(ep)||ep==0.)continue;
      ++result.total;
      if(std::isfinite(result.peak)&&
         ep>=LEFT*result.peak&&ep<=RIGHT*result.peak)++result.inBand;
    }
    result.fraction=result.total?double(result.inBand)/result.total:0;
    result.accepted=bestBin>0&&result.total>0&&result.fraction>=FRACTION;
    if(result.accepted && applyHalfSectorCorrection)result.correction=1./result.peak;
    const char* status="FAIL_BAND";
    if (!applyHalfSectorCorrection)
    {
      status="DISABLED";
    }
    else if (result.accepted)
    {
      status="PASS";
    }
    else if (bestBin<0)
    {
      status="FAIL_NO_PEAK";
    }
    normCsv<<run<<','<<s<<','<<sec<<','<<e<<','<<server<<','<<always[e][k]<<','
      <<result.total<<','<<result.peak<<','<<result.peakCount<<','
      <<result.inBand<<','<<result.total<<','<<result.fraction<<','
      <<result.correction<<','<<status<<','<<undefinedNonzero[e][k]<<'\n';
    report(Form("AFTERBURNER run=%d side=%s sector=%d ebdc=%d tpcmon=%d always=%.0f " // NOLINT(hicpp-vararg) -- ROOT formatting API.
      "peak=%.6g peak_count=%d in_band=%d total=%d fraction=%.5f correction=%.7g "
      "status=%s undefined_nonzero_bins=%d",run,halfSides[s],sec,e,server,
      always[e][k],result.peak,result.peakCount,result.inBand,result.total,
      result.fraction,result.correction,status,undefinedNonzero[e][k]));
    if(undefinedNonzero[e][k]){
      std::ostringstream details;
      for(int b:anomalyExamples[e][k])details<<" "<<b;
      report(Form("WIRING_ANOMALY run=%d tpcmon=%d count=%d first_bins=%s", // NOLINT(hicpp-vararg) -- ROOT formatting API.
        run,server,undefinedNonzero[e][k],details.str().c_str()));
    }
  }
  normCsv.close();normLog.close();

  // Only now apply accepted corrections, and combine complementary halves.
  std::array<std::unique_ptr<TH1>,24> response;
  for(int e=0;e<24;++e){
    for(int k=0;k<2;++k)
      if(applyHalfSectorCorrection && norm[e][k].accepted)halfResponse[e][k]->Scale(norm[e][k].correction);
    response[e].reset(dynamic_cast<TH1*>(halfResponse[e][0]->Clone(Form("response_ebdc%02d",e)))); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    response[e]->Add(halfResponse[e][1].get());
  }

  std::array<std::array<std::vector<double>,55>,2> values;
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    int l=layer[e][b-1];
    int s=side[e][b-1];
    if(l>=7&&l<=54&&s>=0&&s<=1)values[s][l].push_back(response[e]->GetBinContent(b));
  }
  double med[2][55]={{0}};
  for(int s=0;s<2;++s)for(int l=7;l<=54;++l)med[s][l]=median(values[s][l]);
  const char* categories[4]={"inclusive","safe","near_edge","edge"};
  const char* sides[2]={"south","north"};
  std::array<std::array<std::unique_ptr<TH2F>,4>,2> plots;
  std::vector<std::unique_ptr<TH1F>> perlayer;
  std::array<std::array<std::unique_ptr<TH2F>,12>,2> sectorSafe;
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec) {
    sectorSafe[s][sec].reset(new TH2F(
      Form("%s_sector%02d_safe",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: safe pads;Layer;Fractional response #epsilon",run,s?"North":"South",sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      52,4.5,56.5,256,-0.2,3));
  }
  for(int s=0;s<2;++s)for(int k=0;k<4;++k){
    plots[s][k].reset(new TH2F(Form("%s_%s",sides[s],categories[k]), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s: %s;Layer;Fractional response #epsilon",run,s?"North":"South",categories[k]), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      52,4.5,56.5,256,-0.2,3));
    for(int l=7;l<=54;++l)perlayer.emplace_back(new TH1F(
      Form("epsilon_%s_layer%02d_%s",sides[s],l,categories[k]), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("%s layer %d (%s);#epsilon;Pads",s?"North":"South",l,categories[k]),256,-0.2,3)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  // HV stripes: 8 R1 (two layers each), 16 R2 (one layer each),
  // 32 R3 (two phi halves per layer). HV classification uses safe pads.
  // Stripe bins 1..8 = R1, 9..24 = R2, 25..56 = R3.
  std::array<std::array<std::unique_ptr<TH1F>,12>,2> hvFraction;
  int hvTotal[2][12][56] = {{{0}}};
  int hvDead[2][12][56] = {{{0}}};
  int hvSafeTotal[2][12][56] = {{{0}}};
  int hvSafeDead[2][12][56] = {{{0}}};
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec){
    hvFraction[s][sec].reset(new TH1F(
      Form("%s_sector%02d_hv_dead_fraction",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: HV stripes;HV stripe;Fraction with #epsilon < 0.20", // NOLINT(hicpp-vararg) -- ROOT formatting API.
           run,s?"North":"South",sec),56,0.5,56.5));
    for(int j=0;j<56;++j){
      TString label;
      if(j<8) label=Form("R1-%d",j+1); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      else if(j<24) label=Form("R2-%d",j-7); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      else label=Form("R3-%d%c",(j-24)/2+1,(j%2?'b':'a')); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      hvFraction[s][sec]->GetXaxis()->SetBinLabel(j+1,label);
    }
    hvFraction[s][sec]->SetMinimum(0.0);
    hvFraction[s][sec]->SetMaximum(1.05);
  }
  int t_side;
  int t_ebdc;
  int t_sector;
  int t_bin;
  int t_layer;
  int t_phiIndex;
  int t_category;
  float t_response;
  float t_epsilon;
  TTree channels("channels","All physical pad responses, including zeros");
  channels.Branch("side",&t_side);channels.Branch("ebdc",&t_ebdc);
  channels.Branch("sector",&t_sector);
  channels.Branch("root_bin",&t_bin);channels.Branch("layer",&t_layer);
  channels.Branch("phiIndex",&t_phiIndex);
  // category: 1=safe, 2=near edge, 3=edge; 0 is inclusive histogram only.
  channels.Branch("category",&t_category);
  channels.Branch("response",&t_response);channels.Branch("epsilon",&t_epsilon);
  long long counts[2][4]={{0}};
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    int l=layer[e][b-1];
    int s=side[e][b-1];if(l<7||l>54||s<0||s>1)continue;
    int nphi=padsInLayer(l);
    int idx=phiIndex[e][b-1];
    int category=padCategory(idx,nphi);
    double r=response[e]->GetBinContent(b);
    double ep=med[s][l]>0?r/med[s][l]:NAN;
    int sector=mc_sectors[e%12];
    t_side=s;t_ebdc=e;t_sector=sector;t_bin=b;t_layer=l;t_phiIndex=idx;t_category=category;
    t_response=r;t_epsilon=ep;channels.Fill();
    // Use the original inclusive layer-side median for every pad category.
    // R3 halves are defined by sorted local phiIndex 0..95 and 96..191.
    int hv=hvStripeIndex(l,idx);
    ++hvTotal[s][sector][hv];
    if(std::isfinite(ep) && ep<0.20) ++hvDead[s][sector][hv];
    if(category==1){
      ++hvSafeTotal[s][sector][hv];
      if(std::isfinite(ep) && ep<0.20) ++hvSafeDead[s][sector][hv];
    }

    if(!std::isfinite(ep))continue;
    plots[s][0]->Fill(l,ep);plots[s][category]->Fill(l,ep);
    if(category==1)sectorSafe[s][sector]->Fill(l,ep);
    perlayer[(s*4)*48+l-7]->Fill(ep);
    perlayer[(s*4+category)*48+l-7]->Fill(ep);
    ++counts[s][0];++counts[s][category];
  }
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int j=0;j<56;++j){
    const int n=hvSafeTotal[s][sec][j];
    const int d=hvSafeDead[s][sec][j];
    if(n==0){
      Warning("plot_tpc_epsilon","No pads in %s sector %d stripe %d",sides[s],sec,j+1); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      continue;
    }
    hvFraction[s][sec]->SetBinContent(j+1,double(d)/n);
    // Bin errors show binomial counting uncertainty (descriptive only).
    double f=double(d)/n;
    hvFraction[s][sec]->SetBinError(j+1,std::sqrt(f*(1-f)/n));
  }
  // Stage 1: HV mask from SAFE pads only; >=75% low-response.
  // Stage 2: evaluate FEE performance only among pads not shadowed by HV.
  bool hvMasked[2][12][56] = {{{false}}};
  int maskedStripes=0;
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int j=0;j<56;++j){
    if(hvSafeTotal[s][sec][j]>0 && double(hvSafeDead[s][sec][j])/hvSafeTotal[s][sec][j]>=hvThreshold){
      hvMasked[s][sec][j]=true;
      ++maskedStripes;
    }
  }
  // The FEE number is local to the EBDC. The raw FEE is recovered
  // from the inverse of the existing electronics permutation.
  const int feeTransform[26]={10,11,0,2,1,25,23,24,22,21,20,6,7,3,13,12,5,4,9,8,14,16,15,17,19,18};
  int inverseFee[26];
  for(int fee=0;fee<26;++fee) inverseFee[feeTransform[fee]]=fee;
  int feeTracking[24][26]={{0}};
  int feeShadowed[24][26]={{0}};
  int feeEligible[24][26]={{0}};
  int feeBad[24][26]={{0}};
  int feeZero[24][26]={{0}};
  std::array<std::array<std::unique_ptr<TH1F>,12>,2> feeFraction;
  std::array<std::array<std::unique_ptr<TH1F>,12>,2> feeBadCount;
  std::array<std::array<std::unique_ptr<TH1F>,12>,2> feeEligibleCount;
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int sec=mc_sectors[e%12];
    const int idx=phiIndex[e][b-1];
    const int hv=hvStripeIndex(l,idx);
    const int transformedFee=(b-1)/256;
    const int fee=inverseFee[transformedFee];
    ++feeTracking[e][fee];
    if(hvMasked[s][sec][hv]){++feeShadowed[e][fee];continue;}
    ++feeEligible[e][fee];
    const double r=response[e]->GetBinContent(b);
    const double ep=med[s][l]>0?r/med[s][l]:NAN;
    if(std::isfinite(ep)&&ep<0.20)++feeBad[e][fee];
    if(r==0)++feeZero[e][fee];
  }
  for(int e=0;e<24;++e){
    const int s=e<12?1:0;
    const int sec=mc_sectors[e%12];
    feeFraction[s][sec].reset(new TH1F(
      Form("%s_sector%02d_fee_bad_fraction",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: eligible FEE bad fraction;Raw FEE;Fraction with #epsilon < 0.20",run,sides[s],sec),26,-0.5,25.5)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    feeBadCount[s][sec].reset(new TH1F(
      Form("%s_sector%02d_fee_bad_count",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: bad eligible pads;Raw FEE;Bad eligible pads",run,sides[s],sec),26,-0.5,25.5)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    feeEligibleCount[s][sec].reset(new TH1F(
      Form("%s_sector%02d_fee_eligible_count",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: eligible pads;Raw FEE;Eligible pads",run,sides[s],sec),26,-0.5,25.5)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    feeFraction[s][sec]->SetMinimum(0);feeFraction[s][sec]->SetMaximum(1.05);
    for(int fee=0;fee<26;++fee){
      int n=feeEligible[e][fee];
      int d=feeBad[e][fee];
      feeFraction[s][sec]->SetBinContent(fee+1,n?double(d)/n:0);
      feeBadCount[s][sec]->SetBinContent(fee+1,d);
      feeEligibleCount[s][sec]->SetBinContent(fee+1,n);
    }
  }
  // Diagnostic only: residual poorly responding SAFE pads after HV and FEE masks.
  // Module = (side, offline sector, radial region R1/R2/R3).
  // HV/FEE decisions remain unchanged and are calculated from all tracking pads.
  int moduleEligible[2][12][3]={{{0}}};
  int moduleUO[2][12][3]={{{0}}};
  int moduleHV[2][12][3]={{{0}}};
  int moduleFEE[2][12][3]={{{0}}};
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int sec=mc_sectors[e%12];
    const int idx=phiIndex[e][b-1];
    const int region=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int fee=inverseFee[(b-1)/256];
    if(hvMasked[s][sec][hv]){++moduleHV[s][sec][region];continue;}
    if(feeEligible[e][fee]>0 &&
       double(feeBad[e][fee])/feeEligible[e][fee]>0.95){
      ++moduleFEE[s][sec][region];continue;
    }
    // Module UO diagnostic uses safe pads only: exclude edge and near-edge.
    const int nphi=padsInLayer(l);
    if(idx<2 || idx>=nphi-2)continue;
    ++moduleEligible[s][sec][region];
    const double r=response[e]->GetBinContent(b);
    const double ep=med[s][l]>0?r/med[s][l]:NAN;
    if(std::isfinite(ep)&&ep<0.20)++moduleUO[s][sec][region];
  }
  // SAMPA diagnostic: group safe, HV/FEE-eligible pads by (module, raw FEE, SAMPA).
  // SAMPA = floor(fee_channel / 32), 8 per FEE.
  int sampaEligible[2][12][3][26][8]={{{{{0}}}}};
  int sampaUO[2][12][3][26][8]={{{{{0}}}}};
  int feeRegionCount[2][12][3][26]={{{{0}}}};
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int sideValue=side[e][b-1];
    if(l<7||l>54||sideValue<0||sideValue>1)continue;
    const int sec=mc_sectors[e%12];
    const int idx=phiIndex[e][b-1];
    const int region=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int rawFee=inverseFee[(b-1)/256];
    const int sampa=((b-1)%256)/32;
    ++feeRegionCount[sideValue][sec][region][rawFee];
    if(hvMasked[sideValue][sec][hv])continue;
    if(feeEligible[e][rawFee]>0 &&
       double(feeBad[e][rawFee])/feeEligible[e][rawFee]>0.95)continue;
    const int nphi=padsInLayer(l);
    if(idx<2||idx>=nphi-2)continue;
    ++sampaEligible[sideValue][sec][region][rawFee][sampa];
    const double responseValue=response[e]->GetBinContent(b);
    const double ep=med[sideValue][l]>0?responseValue/med[sideValue][l]:NAN;
    if(std::isfinite(ep)&&ep<0.20)++sampaUO[sideValue][sec][region][rawFee][sampa];
  }
  std::array<std::array<std::array<std::unique_ptr<TH2F>,3>,12>,2> sampaFraction;
  std::ofstream sampaCsv(Form("../onlmon/csv/tpc_sampa_uo_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  sampaCsv<<"run,side,sector,region,fee_position,raw_fee,sampa,eligible_safe,uo_safe,uo_fraction,status\n";
  for(int sideValue=0;sideValue<2;++sideValue)for(int sec=0;sec<12;++sec)for(int region=0;region<3;++region){
    const int expected=feesInRegion(region);
    std::vector<int> fees;
    for(int rawFee=0;rawFee<26;++rawFee)
      if(feeRegionCount[sideValue][sec][region][rawFee])fees.push_back(rawFee);
    if((int)fees.size()!=expected){
      Error("plot_tpc_epsilon_hv_fee_sampa","%s sector %d R%d: %zu FEEs, expected %d", // NOLINT(hicpp-vararg) -- ROOT formatting API.
            sides[sideValue],sec,region+1,fees.size(),expected);return;
    }
    auto &hist=sampaFraction[sideValue][sec][region];
    hist.reset(new TH2F(Form("sampa_uo_%s_sec%02d_R%d",sides[sideValue],sec,region+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d R%d: safe-pad UO;Raw FEE;SAMPA (0-7)",run,sides[sideValue],sec,region+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      expected,0.5,expected+0.5,8,-0.5,7.5));
    hist->SetMinimum(0.);hist->SetMaximum(1.);
    for(int position=0;position<expected;++position){
      const int rawFee=fees[position];
      hist->GetXaxis()->SetBinLabel(position+1,Form("%d",rawFee)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      for(int chip=0;chip<8;++chip){
        const int n=sampaEligible[sideValue][sec][region][rawFee][chip];
        const int d=sampaUO[sideValue][sec][region][rawFee][chip];
        const double fraction=n?double(d)/n:0.;
        hist->SetBinContent(position+1,chip+1,fraction);
        sampaCsv<<run<<','<<sideValue<<','<<sec<<','<<region+1<<','<<position+1
                <<','<<rawFee<<','<<chip<<','<<n<<','<<d<<','<<fraction
                <<','<<(n?"assessable":"zero_eligible")<<'\n';
      }
    }
  }
  sampaCsv.close();
  // Stage 3: classify SAMPA chips from HV/FEE-eligible safe pads only.
  // A minimum of 8 eligible safe pads avoids declaring a chip dead based on
  // a very small surviving sample. Zero-denominator chips are not assessable.
  const int minSampaEligible=8;
  bool sampaMasked[2][12][3][26][8]={{{{{false}}}}};
  int deadSampas=0;
  std::ofstream deadSampaCsv(Form("../onlmon/csv/tpc_dead_sampa_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  deadSampaCsv<<"run,side,sector,region,raw_fee,sampa,eligible_safe,bad_safe,bad_fraction,dead,status\n";
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int r=0;r<3;++r)
    for(int fee=0;fee<26;++fee)if(feeRegionCount[s][sec][r][fee]>0)
      for(int chip=0;chip<8;++chip){
        const int n=sampaEligible[s][sec][r][fee][chip];
        const int d=sampaUO[s][sec][r][fee][chip];
        const bool dead=n>=minSampaEligible && double(d)/n>0.95;
        sampaMasked[s][sec][r][fee][chip]=dead;
        if(dead)++deadSampas;
        deadSampaCsv<<run<<','<<s<<','<<sec<<','<<r+1<<','<<fee<<','<<chip
          <<','<<n<<','<<d<<',';
        if(n)deadSampaCsv<<double(d)/n;else deadSampaCsv<<"NA";
        const char* sampaStatus=dead?"dead":"live";
        if (n==0)
        {
          sampaStatus="not_assessable";
        }
        else if (n<minSampaEligible)
        {
          sampaStatus="low_statistics";
        }
        deadSampaCsv<<','<<int(dead)<<','<<sampaStatus<<'\n';
      }
  deadSampaCsv.close();

  // Recompute module diagnostics after all three hardware masks.
  // Only safe pads enter the residual denominator; all tracking pads in a
  // declared-dead SAMPA are masked regardless of their individual response.
  int moduleResidualEligible[2][12][3]={{{0}}};
  int moduleResidualBad[2][12][3]={{{0}}};
  int moduleSampaMasked[2][12][3]={{{0}}};
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int sec=mc_sectors[e%12];
    const int idx=phiIndex[e][b-1];
    const int r=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int fee=inverseFee[(b-1)/256];
    const int chip=((b-1)%256)/32;
    if(hvMasked[s][sec][hv])continue;
    if(feeEligible[e][fee]>0 && double(feeBad[e][fee])/feeEligible[e][fee]>0.95)continue;
    if(sampaMasked[s][sec][r][fee][chip]){++moduleSampaMasked[s][sec][r];continue;}
    const int nphi=padsInLayer(l);
    if(idx<2||idx>=nphi-2)continue;
    ++moduleResidualEligible[s][sec][r];
    const double ep=med[s][l]>0?response[e]->GetBinContent(b)/med[s][l]:NAN;
    if(std::isfinite(ep)&&ep<0.20)++moduleResidualBad[s][sec][r];
  }
  std::array<std::unique_ptr<TH1F>,3> residualFraction;
  for(int r=0;r<3;++r){
    residualFraction[r].reset(new TH1F(
      Form("module_R%d_unassigned_fraction",r+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d R%d: unassigned low-response safe pads after HV/FEE/SAMPA;Module (side, sector);Unassigned / eligible safe pads",run,r+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      24,0.5,24.5));
    residualFraction[r]->SetMinimum(0.);
    for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec){
      const int bin=(s==1?0:12)+sec+1;
      residualFraction[r]->GetXaxis()->SetBinLabel(bin,Form("%c%d",s?'N':'S',sec)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      const int n=moduleResidualEligible[s][sec][r];
      if(n){
        const double f=double(moduleResidualBad[s][sec][r])/n;
        residualFraction[r]->SetBinContent(bin,f);
        residualFraction[r]->SetBinError(bin,std::sqrt(f*(1-f)/n));
      }
    }
  }
  std::ofstream residualCsv(Form("../onlmon/csv/tpc_module_unassigned_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  residualCsv<<"run,side,sector,region,hv_masked_all,fee_masked_after_hv_all,sampa_masked_after_hv_fee_all,eligible_safe,unassigned_bad_safe,unassigned_fraction,status\n";
  for(int s=1;s>=0;--s)for(int sec=0;sec<12;++sec)for(int r=0;r<3;++r){
    const int n=moduleResidualEligible[s][sec][r];
    residualCsv<<run<<','<<s<<','<<sec<<','<<r+1<<','<<moduleHV[s][sec][r]
      <<','<<moduleFEE[s][sec][r]<<','<<moduleSampaMasked[s][sec][r]
      <<','<<n<<','<<moduleResidualBad[s][sec][r]<<',';
    if(n)residualCsv<<double(moduleResidualBad[s][sec][r])/n<<",assessable\n";
    else residualCsv<<"NA,not_assessable\n";
  }
  residualCsv.close();
  std::array<std::unique_ptr<TH1F>,3> moduleFraction;
  for(int r=0;r<3;++r){
    moduleFraction[r].reset(new TH1F(
      Form("module_R%d_unexplained_fraction",r+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d R%d: safe-pad unexplained outages after HV/FEE masking;Module (side, sector);UO / eligible pads",run,r+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      24,0.5,24.5));
    moduleFraction[r]->SetMinimum(0.);
    for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec){
      const int bin=(s==1?0:12)+sec+1; // North sectors 0..11, then South 0..11
      moduleFraction[r]->GetXaxis()->SetBinLabel(bin,Form("%c%d",s?'N':'S',sec)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      const int n=moduleEligible[s][sec][r];
      if(n){
        const double f=double(moduleUO[s][sec][r])/n;
        moduleFraction[r]->SetBinContent(bin,f);
        moduleFraction[r]->SetBinError(bin,std::sqrt(f*(1-f)/n));
      }else{
        Warning("plot_tpc_epsilon","Module %c sector %d R%d has no eligible pads",s?'N':'S',sec,r+1); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      }
    }
  }
  std::ofstream moduleCsv(Form("../onlmon/csv/tpc_module_uo_safe_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  moduleCsv<<"run,side,sector,region,hv_masked_all_pads,fee_masked_after_hv_all_pads,eligible_safe,unexplained_outages_safe,uo_fraction_safe,status\n";
  for(int s=1;s>=0;--s)for(int sec=0;sec<12;++sec)for(int r=0;r<3;++r){
    const int n=moduleEligible[s][sec][r];
    moduleCsv<<run<<','<<s<<','<<sec<<','<<r+1<<','<<moduleHV[s][sec][r]
             <<','<<moduleFEE[s][sec][r]<<','<<n<<','<<moduleUO[s][sec][r]<<',';
    if(n)moduleCsv<<double(moduleUO[s][sec][r])/n<<",assessable\n";
    else moduleCsv<<"NA,not_assessable\n";
  }
  std::ofstream maskCsv(Form("../onlmon/csv/tpc_hv_mask_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  maskCsv<<"run,side,sector,hv_bin,region,stripe,half,n_pads,n_bad,f_bad,masked,all_n_pads,all_n_bad,all_f_bad\n";
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int j=0;j<56;++j){
    const int region=hvStripeRegion(j);
    const int stripe=hvStripeNumber(j);
    const char half=hvStripeHalf(j);
    const int n=hvSafeTotal[s][sec][j];
    const int d=hvSafeDead[s][sec][j];
    const int an=hvTotal[s][sec][j];
    const int ad=hvDead[s][sec][j];
    maskCsv<<run<<','<<s<<','<<sec<<','<<j+1<<','<<region<<','<<stripe<<','<<half
           <<','<<n<<','<<d<<','<<(n?double(d)/n:0)<<','<<int(hvMasked[s][sec][j])
           <<','<<an<<','<<ad<<','<<(an?double(ad)/an:0)<<'\n';
  }
  std::ofstream feeCsv(Form("../onlmon/csv/tpc_fee_fraction_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  feeCsv<<"run,side,sector,ebdc,raw_fee,tracking_pads,hv_shadowed,eligible_pads,bad_eligible,zero_eligible,bad_fraction,status\n";
  for(int e=0;e<24;++e)for(int fee=0;fee<26;++fee){
    const int s=e<12?1:0;
    const int sec=mc_sectors[e%12];
    const int n=feeEligible[e][fee];
    feeCsv<<run<<','<<s<<','<<sec<<','<<e<<','<<fee<<','<<feeTracking[e][fee]
          <<','<<feeShadowed[e][fee]<<','<<n<<','<<feeBad[e][fee]<<','<<feeZero[e][fee]<<',';
    if(n)feeCsv<<double(feeBad[e][fee])/n<<",assessable\n";
    else feeCsv<<"NA,not_assessable\n";
  }

  // ----------------------------------------------------------------------
  // RETROSPECTIVE / EXCLUSIVE DIAGNOSTICS (presentation only).
  // Freeze ALL original masks. No existing classifications are modified.
  // A WTF pad is a safe, low-response pad surviving HV/FEE/SAMPA masks.
  // Each diagnostic recalculates side/layer medians from its own eligible
  // population; it then recomputes epsilon and the low-response fraction.
  // ----------------------------------------------------------------------
  bool feeMasked[24][26]={{false}};
  for(int e=0;e<24;++e)for(int fee=0;fee<26;++fee)
    feeMasked[e][fee] = feeEligible[e][fee]>0 &&
      double(feeBad[e][fee])/feeEligible[e][fee]>0.95;

  // Pad-indexed classification and bookkeeping. Use EBDC/bin as the key.
  std::array<std::array<unsigned char,6656>,24> isWtf{};
  int wtfCount=0;
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int idx=phiIndex[e][b-1];
    const int nphi=padsInLayer(l);
    if(idx<2||idx>=nphi-2)continue; // WTF defined only for safe pads
    const int sec=mc_sectors[e%12];
    const int region=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int fee=inverseFee[(b-1)/256];
    const int chip=((b-1)%256)/32;
    if(hvMasked[s][sec][hv]||feeMasked[e][fee]||
       sampaMasked[s][sec][region][fee][chip])continue;
    const double ep=med[s][l]>0?response[e]->GetBinContent(b)/med[s][l]:NAN;
    if(std::isfinite(ep)&&ep<0.20){isWtf[e][b-1]=1;++wtfCount;}
  }

  // mode 0: HV (exclude bad FEE, SAMPA, WTF)
  // mode 1: FEE (exclude bad HV, SAMPA, WTF)
  // mode 2: SAMPA (exclude bad HV, FEE, WTF)
  auto exclusiveEligible = [&](int mode,int e,int b)->bool {
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)return false;
    const int idx=phiIndex[e][b-1];
    const int sec=mc_sectors[e%12];
    const int region=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int fee=inverseFee[(b-1)/256];
    const int chip=((b-1)%256)/32;
    //if(isWtf[e][b-1])return false;  // Allow the WTF to remain in the exclusive plots...
    if(mode!=0&&hvMasked[s][sec][hv])return false;
    if(mode!=1&&feeMasked[e][fee])return false;
    if(mode!=2&&sampaMasked[s][sec][region][fee][chip])return false;
    return true;
  };
  double exclusiveMed[3][2][55]={{{0}}};
  for(int mode=0;mode<3;++mode){
    std::array<std::array<std::vector<double>,55>,2> samples;
    for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
      if(!exclusiveEligible(mode,e,b))continue;
      const int l=layer[e][b-1];
      const int s=side[e][b-1];
      samples[s][l].push_back(response[e]->GetBinContent(b));
    }
    for(int sideValue=0;sideValue<2;++sideValue)
      for(int l=7;l<=54;++l)
        exclusiveMed[mode][sideValue][l]=median(samples[sideValue][l]);
  }

  std::array<std::array<std::unique_ptr<TH1F>,12>,2> exclusiveHv;
  std::array<std::array<std::unique_ptr<TH1F>,12>,2> exclusiveFee;
  std::array<std::array<std::array<std::unique_ptr<TH2F>,3>,12>,2> exclusiveSampa;
  int exHvN[2][12][56]={{{0}}};
  int exHvBad[2][12][56]={{{0}}};
  int exFeeN[24][26]={{0}};
  int exFeeBad[24][26]={{0}};
  int exSampaN[2][12][3][26][8]={{{{{0}}}}};
  int exSampaBad[2][12][3][26][8]={{{{{0}}}}};

  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    const int idx=phiIndex[e][b-1];
    const int sec=mc_sectors[e%12];
    const int region=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int fee=inverseFee[(b-1)/256];
    const int chip=((b-1)%256)/32;
    const int nphi=padsInLayer(l);
    const bool safe=idx>=2&&idx<nphi-2;
    const double r=response[e]->GetBinContent(b);
    if(safe&&exclusiveEligible(0,e,b)){
      const double m=exclusiveMed[0][s][l];
      if(std::isfinite(m)&&m>0){++exHvN[s][sec][hv];if(r/m<0.20)++exHvBad[s][sec][hv];}
    }
    if(exclusiveEligible(1,e,b)){
      const double m=exclusiveMed[1][s][l];
      if(std::isfinite(m)&&m>0){++exFeeN[e][fee];if(r/m<0.20)++exFeeBad[e][fee];}
    }
    if(safe&&exclusiveEligible(2,e,b)){
      const double m=exclusiveMed[2][s][l];
      if(std::isfinite(m)&&m>0){++exSampaN[s][sec][region][fee][chip];
        if(r/m<0.20)++exSampaBad[s][sec][region][fee][chip];}
    }
  }

  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec){
    exclusiveHv[s][sec].reset(new TH1F(
      Form("%s_sector%02d_hv_exclusive",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: EXCLUSIVE HV stripes;HV stripe;Fraction with #epsilon < 0.20",run,sides[s],sec),56,0.5,56.5)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    exclusiveHv[s][sec]->SetMinimum(0);exclusiveHv[s][sec]->SetMaximum(1.05);
    for(int j=0;j<56;++j){
      TString label;
      if(j<8)label=Form("R1-%d",j+1); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      else if(j<24)label=Form("R2-%d",j-7); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      else label=Form("R3-%d%c",(j-24)/2+1,(j%2?'b':'a')); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      exclusiveHv[s][sec]->GetXaxis()->SetBinLabel(j+1,label);
      const int n=exHvN[s][sec][j];
      const int d=exHvBad[s][sec][j];
      if(n){const double f=double(d)/n;exclusiveHv[s][sec]->SetBinContent(j+1,f);
        exclusiveHv[s][sec]->SetBinError(j+1,std::sqrt(f*(1-f)/n));}
    }
    const int e=s==1?(5-sec+12)%12:(5-sec+12)%12+12;
    exclusiveFee[s][sec].reset(new TH1F(
      Form("%s_sector%02d_fee_exclusive",sides[s],sec), // NOLINT(hicpp-vararg) -- ROOT formatting API.
      Form("Run %d %s sector %d: EXCLUSIVE FEE;Raw FEE;Fraction with #epsilon < 0.20",run,sides[s],sec),26,-0.5,25.5)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    exclusiveFee[s][sec]->SetMinimum(0);exclusiveFee[s][sec]->SetMaximum(1.05);
    for(int fee=0;fee<26;++fee){
      const int n=exFeeN[e][fee];
      const int d=exFeeBad[e][fee];
      if(n){const double f=double(d)/n;exclusiveFee[s][sec]->SetBinContent(fee+1,f);
        exclusiveFee[s][sec]->SetBinError(fee+1,std::sqrt(f*(1-f)/n));}
    }
    for(int region=0;region<3;++region){
      const int expected=feesInRegion(region);
      std::vector<int> fees;
      for(int fee=0;fee<26;++fee)if(feeRegionCount[s][sec][region][fee])fees.push_back(fee);
      if((int)fees.size()!=expected){
        Error("plot_tpc_epsilon_hv75_safe","Exclusive SAMPA: unexpected FEE count");return; // NOLINT(hicpp-vararg) -- ROOT formatting API.
      }
      exclusiveSampa[s][sec][region].reset(new TH2F(
        Form("sampa_exclusive_%s_sec%02d_R%d",sides[s],sec,region+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
        Form("Run %d %s sector %d R%d: EXCLUSIVE SAMPA;Raw FEE;SAMPA (0-7)",run,sides[s],sec,region+1), // NOLINT(hicpp-vararg) -- ROOT formatting API.
        expected,0.5,expected+0.5,8,-0.5,7.5));
      auto* h=exclusiveSampa[s][sec][region].get();
      h->SetMinimum(0);h->SetMaximum(1);
      for(int position=0;position<expected;++position){
        const int fee=fees[position];
        h->GetXaxis()->SetBinLabel(position+1,Form("%d",fee)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
        for(int chip=0;chip<8;++chip){
          const int n=exSampaN[s][sec][region][fee][chip];
          if(n)h->SetBinContent(position+1,chip+1,double(exSampaBad[s][sec][region][fee][chip])/n);
          // Zero-eligible cells remain blank/zero, as in the original plot.
        }
      }
    }
  }
  std::cout<<"Exclusive diagnostic: froze "<<wtfCount
           <<" residual low-response safe pads as WTF (this run only).\n";

  TFile output(Form("../onlmon/root/tpc_epsilon_%d.root",run),"RECREATE"); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  channels.Write();
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int k=0;k<2;++k){
    prePlots[s][sec][k]->Write();
    preProjections[s][sec][k]->Write();
  }
  for(int e=0;e<24;++e)for(int k=0;k<2;++k)halfResponse[e][k]->Write();
  for(auto &v:response)v->Write();
  for(auto &v:perlayer)v->Write();
  for(int s=0;s<2;++s)for(int k=0;k<4;++k)plots[s][k]->Write();
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)sectorSafe[s][sec]->Write();
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)hvFraction[s][sec]->Write();
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec){
    feeFraction[s][sec]->Write();feeBadCount[s][sec]->Write();feeEligibleCount[s][sec]->Write();
  }
  for(auto &h:moduleFraction)h->Write();
  for(auto &h:residualFraction)h->Write();
  for(auto &sideSet:sampaFraction)for(auto &sectorSet:sideSet)for(auto &h:sectorSet)h->Write();
  for(auto &v:exclusiveHv)for(auto &h:v)h->Write();
  for(auto &v:exclusiveFee)for(auto &h:v)h->Write();
  for(auto &v:exclusiveSampa)for(auto &w:v)for(auto &h:w)h->Write();
  output.Close();
  gStyle->SetOptStat(0);
  TCanvas canvas("c","TPC epsilon by pad category",1500,1050);
  canvas.Divide(2,2);
  canvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf[",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  // First eight pages: four independent half-sector epsilon maps,
  // followed by four projections with peak and acceptance band marked.
  TCanvas halfCanvas("c_pre_half","Half-sector BEFORE afterburner",1800,1250);
  halfCanvas.Divide(4,3);
  for(int s=1;s>=0;--s)for(int k=0;k<2;++k){
    for(int sec=0;sec<12;++sec){
      halfCanvas.cd(sec+1);
      gPad->SetLogz(true);gPad->SetRightMargin(.13);
      auto* hist=prePlots[s][sec][k].get();
      hist->SetMinimum(1);hist->Draw("COLZ");
    }
    halfCanvas.Print(pdfName);
  }
  for(int s=1;s>=0;--s)for(int k=0;k<2;++k){
    for(int sec=0;sec<12;++sec){
      halfCanvas.cd(sec+1);
      gPad->SetLogz(false);gPad->SetLogy(false);gPad->SetRightMargin(.08);
      const int e=(5-sec+12)%12+(s==0?12:0);
      const auto &result=norm[e][k];
      auto* hist=preProjections[s][sec][k].get();
      hist->SetLineColor(kBlue+1);hist->SetLineWidth(2);
      hist->Draw("HIST");
      if(std::isfinite(result.peak)){
        const double yMax=std::max(1.,hist->GetMaximum()*1.07);
        TLine guide;
        guide.SetLineColor(kOrange+7);guide.SetLineStyle(2);
        guide.DrawLine(LEFT*result.peak,0,LEFT*result.peak,yMax);
        guide.DrawLine(RIGHT*result.peak,0,RIGHT*result.peak,yMax);
        guide.SetLineColor(result.accepted?kGreen+2:kRed+1);
        guide.SetLineStyle(1);guide.SetLineWidth(2);
        guide.DrawLine(result.peak,0,result.peak,yMax);
      }
      TLatex annotation;
      annotation.SetNDC(true);annotation.SetTextSize(.048);
      int annotationColor=result.accepted?kGreen+2:kRed+1;
      const char* annotationStatus=result.accepted?"PASS":"FAIL";
      if (!applyHalfSectorCorrection)
      {
        annotationColor=kBlack;
        annotationStatus="DISABLED";
      }
      annotation.SetTextColor(annotationColor);
      annotation.DrawLatex(.32,.82,Form("%s  f=%.3f",annotationStatus,result.fraction)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
      annotation.SetTextColor(kBlack);
      annotation.DrawLatex(.32,.75,Form("peak=%.3f",result.peak)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    }
    halfCanvas.Print(pdfName);
  }

  for(int s=1;s>=0;--s){
    for(int k=0;k<4;++k){
      canvas.cd(k+1);gPad->SetLogz();gPad->SetRightMargin(.14);
      plots[s][k]->SetMinimum(1);plots[s][k]->Draw("COLZ");
    }
    canvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  // Append one 12-sector safe-pad diagnostic page for each side.
  TCanvas sectorsCanvas("c_sectors","Safe-pad response by sector",1800,1250);
  sectorsCanvas.Divide(4,3);
  for(int s=1;s>=0;--s){
    for(int sec=0;sec<12;++sec){
      sectorsCanvas.cd(sec+1);gPad->SetLogz();gPad->SetRightMargin(.13);
      sectorSafe[s][sec]->SetMinimum(1);
      sectorSafe[s][sec]->Draw("COLZ");
    }
    sectorsCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  // Two extra PDF pages: one HV dead-fraction panel per sector, by side.
  TCanvas hvCanvas("c_hv","Certainly-dead fraction by HV stripe",1800,1250);
  hvCanvas.Divide(4,3);
  for(int s=1;s>=0;--s){
    for(int sec=0;sec<12;++sec){
      hvCanvas.cd(sec+1);gPad->SetLogz(false);gPad->SetRightMargin(.04);
      gPad->SetBottomMargin(.19);
      auto* hist=hvFraction[s][sec].get();
      hist->GetXaxis()->SetLabelSize(.035);
      hist->GetXaxis()->LabelsOption("v");
      hist->GetYaxis()->SetTitleSize(.05);
      hist->GetYaxis()->SetLabelSize(.045);
      hist->SetLineColor(kBlue+1);
      hist->SetFillColor(kAzure-9);
      hist->Draw("HIST");
    }
    hvCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  // Two more PDF pages: eligible FEE bad fractions after HV masking.
  TCanvas feeCanvas("c_fee","FEE bad fraction excluding HV-shadowed pads",1800,1250);
  feeCanvas.Divide(4,3);
  for(int s=1;s>=0;--s){
    for(int sec=0;sec<12;++sec){
      feeCanvas.cd(sec+1);gPad->SetLogz(false);gPad->SetRightMargin(.05);
      auto* hist=feeFraction[s][sec].get();
      hist->SetLineColor(kBlue+1);hist->SetFillColor(kAzure-9);
      hist->Draw("HIST");
    }
    feeCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  // Three module-wide UO diagnostic plots, no module-level masking.
  TCanvas moduleCanvas("c_module_uo","Unexplained outages by module",1600,1150);
  moduleCanvas.Divide(1,3);
  for(int r=0;r<3;++r){
    moduleCanvas.cd(r+1);gPad->SetBottomMargin(.16);
    auto* hist=moduleFraction[r].get();
    hist->SetLineColor(kBlue+1);hist->SetFillColor(kAzure-9);
    hist->GetXaxis()->SetLabelSize(.05);
    hist->Draw("HIST");
  }
  moduleCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  // New final page: residual low-response fraction after all three masks.
  TCanvas residualCanvas("c_module_unassigned","Unassigned low-response pads by module",1600,1150);
  residualCanvas.Divide(1,3);
  for(int r=0;r<3;++r){
    residualCanvas.cd(r+1);gPad->SetBottomMargin(.16);
    auto* hist=residualFraction[r].get();
    hist->SetLineColor(kBlue+1);hist->SetFillColor(kAzure-9);
    hist->GetXaxis()->SetLabelSize(.05);
    hist->Draw("HIST");
  }
  residualCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  // Six PDF pages: each side and region, with 12 module SAMPA maps.
  TCanvas sampaCanvas("c_sampa_uo","SAMPA-level unexplained outages",1800,1250);
  sampaCanvas.Divide(4,3);
  for(int sideValue=1;sideValue>=0;--sideValue)for(int region=0;region<3;++region){
    for(int sec=0;sec<12;++sec){
      sampaCanvas.cd(sec+1);
      gPad->SetLogz(false);gPad->SetRightMargin(.14);gPad->SetBottomMargin(.16);
      auto* hist=sampaFraction[sideValue][sec][region].get();
      hist->GetXaxis()->SetLabelSize(.055);
      hist->GetYaxis()->SetLabelSize(.055);
      hist->GetZaxis()->SetLabelSize(.045);
      hist->Draw("COLZ");
    }
    sampaCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  // Machine-readable counts for future decisions; no stripe is killed here.
  std::ofstream hvCsv(Form("../onlmon/csv/tpc_hv_dead_fraction_%d.csv",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  hvCsv<<"run,side,sector,hv_bin,region,stripe,half,n_pads,n_certainly_dead,fraction,all_n_pads,all_n_bad,all_fraction\n";
  for(int s=0;s<2;++s)for(int sec=0;sec<12;++sec)for(int j=0;j<56;++j){
    int region=hvStripeRegion(j);
    int stripe=hvStripeNumber(j);
    char half=hvStripeHalf(j);
    int n=hvSafeTotal[s][sec][j];
    int d=hvSafeDead[s][sec][j];
    int an=hvTotal[s][sec][j];
    int ad=hvDead[s][sec][j];
    hvCsv<<run<<','<<s<<','<<sec<<','<<j+1<<','<<region<<','<<stripe<<','<<half
         <<','<<n<<','<<d<<','<<(n?double(d)/n:0)
         <<','<<an<<','<<ad<<','<<(an?double(ad)/an:0)<<'\n';
  }

  // Presentation-only exclusive pages: HV, FEE, then SAMPA.
  // Original pages and original masks above are untouched.
  TCanvas exHvCanvas("c_hv_exclusive","Exclusive HV stripes",1800,1250);
  exHvCanvas.Divide(4,3);
  for(int s=1;s>=0;--s){
    for(int sec=0;sec<12;++sec){
      exHvCanvas.cd(sec+1);gPad->SetLogz(false);gPad->SetRightMargin(.04);
      gPad->SetBottomMargin(.19);
      auto* h=exclusiveHv[s][sec].get();
      h->GetXaxis()->SetLabelSize(.035);h->GetXaxis()->LabelsOption("v");
      h->GetYaxis()->SetTitleSize(.05);h->GetYaxis()->SetLabelSize(.045);
      h->SetLineColor(kGreen+3);h->SetFillColor(kGreen-9);h->Draw("HIST");
    }
    exHvCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  TCanvas exFeeCanvas("c_fee_exclusive","Exclusive FEE fractions",1800,1250);
  exFeeCanvas.Divide(4,3);
  for(int s=1;s>=0;--s){
    for(int sec=0;sec<12;++sec){
      exFeeCanvas.cd(sec+1);gPad->SetLogz(false);gPad->SetRightMargin(.05);
      auto* h=exclusiveFee[s][sec].get();
      h->SetLineColor(kGreen+3);h->SetFillColor(kGreen-9);h->Draw("HIST");
    }
    exFeeCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }
  TCanvas exSampaCanvas("c_sampa_exclusive","Exclusive SAMPA response",1800,1250);
  exSampaCanvas.Divide(4,3);
  for(int s=1;s>=0;--s)for(int region=0;region<3;++region){
    for(int sec=0;sec<12;++sec){
      exSampaCanvas.cd(sec+1);gPad->SetLogz(false);
      gPad->SetRightMargin(.14);gPad->SetBottomMargin(.16);
      auto* h=exclusiveSampa[s][sec][region].get();
      h->GetXaxis()->SetLabelSize(.055);h->GetYaxis()->SetLabelSize(.055);
      h->GetZaxis()->SetLabelSize(.045);h->Draw("COLZ");
    }
    exSampaCanvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  }

  canvas.Print(Form("../onlmon/pdf/tpc_epsilon_%d.pdf]",run)); // NOLINT(hicpp-vararg) -- ROOT formatting API.

  // ----------------------------------------------------------------------
  // SPARSE RUN-WISE DEAD-CHANNEL EXPORT (output only; no mask changes).
  // Priority: HV > FEE > SAMPA > WTF. Hardware masks cover all tracking
  // pads, including edge pads; WTF is defined only for SAFE pads.
  // The summary is written only after the detailed CSV has been completed.
  // ----------------------------------------------------------------------
  const TString deadPath=Form("../onlmon/csv/tpc_dead_channels_%d.csv",run); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  const TString summaryPath=Form("../onlmon/csv/tpc_run_summary_%d.csv",run); // NOLINT(hicpp-vararg) -- ROOT formatting API.
  std::ofstream deadOut(deadPath.Data());
  if(!deadOut){Error("dead_export","Cannot create %s",deadPath.Data());return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  deadOut << "run,side,sector,ebdc,root_bin,layer,phi_index,local_phi,"
             "raw_fee,fee_channel,sampa,region,hv_stripe_bin,safe,"
             "classification,response,epsilon\n";
  deadOut << std::setprecision(17);
  long long deadCounts[4]={0,0,0,0}; // HV, FEE, SAMPA, WTF
  long long trackingPads=0;
  for(int e=0;e<24;++e)for(int b=1;b<=6656;++b){
    const int l=layer[e][b-1];
    const int s=side[e][b-1];
    if(l<7||l>54||s<0||s>1)continue;
    ++trackingPads;
    const int sec=mc_sectors[e%12];
    const int idx=phiIndex[e][b-1];
    const int region=regionIndex(l);
    const int hv=hvStripeIndex(l,idx);
    const int fee=inverseFee[(b-1)/256];
    const int feeChannel=(b-1)%256;
    const int chip=feeChannel/32;
    const int nphi=padsInLayer(l);
    const bool safe=idx>=2&&idx<nphi-2;
    int category=-1;
    if(hvMasked[s][sec][hv])category=0;
    else if(feeMasked[e][fee])category=1;
    else if(sampaMasked[s][sec][region][fee][chip])category=2;
    else if(isWtf[e][b-1])category=3;
    if(category<0)continue;
    ++deadCounts[category];
    const double r=response[e]->GetBinContent(b);
    const double ep=med[s][l]>0?r/med[s][l]:NAN;
    const char* className[4]={"HV","FEE","SAMPA","WTF"};
    deadOut << run<<','<<s<<','<<sec<<','<<e<<','<<b<<','<<l<<','<<idx<<','
            <<localPhi[e][b-1]<<','<<fee<<','<<feeChannel<<','<<chip<<','
            <<region+1<<','<<hv+1<<','<<int(safe)<<','<<className[category]
            <<','<<r<<',';
    if(std::isfinite(ep))deadOut<<ep;else deadOut<<"NA";
    deadOut<<'\n';
  }
  deadOut.close();
  if(!deadOut){Error("dead_export","Write failed for %s",deadPath.Data());return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  if(deadCounts[3]!=wtfCount){
    Error("dead_export","WTF count mismatch: records=%lld mask=%d",deadCounts[3],wtfCount); // NOLINT(hicpp-vararg) -- ROOT formatting API.
    return;
  }
  const long long totalDead=deadCounts[0]+deadCounts[1]+deadCounts[2]+deadCounts[3];
  std::ofstream summaryOut(summaryPath.Data());
  if(!summaryOut){Error("dead_export","Cannot create %s",summaryPath.Data());return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  summaryOut << "run,status,tracking_pads,hv_dead,fee_dead,sampa_dead,wtf_dead,total_dead,not_classified_dead\n";
  summaryOut << run<<",COMPLETE,"<<trackingPads<<','<<deadCounts[0]<<','
             <<deadCounts[1]<<','<<deadCounts[2]<<','<<deadCounts[3]<<','
             <<totalDead<<','<<trackingPads-totalDead<<'\n';
  summaryOut.close();
  if(!summaryOut){Error("dead_export","Write failed for %s",summaryPath.Data());return;} // NOLINT(hicpp-vararg) -- ROOT formatting API.
  std::cout << "Sparse dead-channel export: "<<deadPath<<" ("<<totalDead
            <<" records: HV="<<deadCounts[0]<<" FEE="<<deadCounts[1]
            <<" SAMPA="<<deadCounts[2]<<" WTF="<<deadCounts[3]
            <<"); summary: "<<summaryPath<<" [COMPLETE]\n";
  for(int s=1;s>=0;--s){
    std::cout<<(s?"North":"South")<<" counts: ";
    for(int k=0;k<4;++k)std::cout<<categories[k]<<"="<<counts[s][k]<<" ";
    std::cout<<"\n";
  }
  for(int s=1;s>=0;--s)for(int l=7;l<=54;++l)
    std::cout<<(s?"N":"S")<<" layer "<<l<<" pads "<<values[s][l].size()<<" median "<<med[s][l]<<"\n";
  std::cout<<"Classified "<<deadSampas<<" dead SAMPA groups (minimum "<<minSampaEligible<<" eligible safe pads).\n";
  std::cout<<"HV safe-pad threshold >= "<<hvThreshold<<"; masked "<<maskedStripes<<" stripes.\n";
  std::cout<<"Afterburner diagnostics: ../onlmon/csv/tpc_afterburner_"<<run<<".csv and .log\n";
  std::cout<<"Masked "<<maskedStripes<<" HV stripes. Wrote tpc_epsilon_"<<run<<".root, .pdf (34 pages), tpc_hv_dead_fraction_"<<run<<".csv, tpc_hv_mask_"<<run<<".csv, tpc_fee_fraction_"<<run<<".csv, tpc_module_uo_safe_"<<run<<".csv, tpc_sampa_uo_"<<run<<".csv, tpc_dead_sampa_"<<run<<".csv, tpc_module_unassigned_"<<run<<".csv\n";
}
