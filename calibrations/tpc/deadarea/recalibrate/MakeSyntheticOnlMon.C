#include <TFile.h>
#include <TH1D.h>
#include <TH2D.h>
#include <TNamed.h>
#include <TSystem.h>
#include <TString.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace SyntheticOnlMon {
void require(bool ok, const char* msg) { if (!ok) { throw std::runtime_error(msg); } }
int pads(int l) {
  if (l<23) { return 94; }
  if (l<39) { return 128; }
  return 192;
}
int half(int b) { return b<=1024 || (b>=2561 && b<=3584) || b>=5377 ? 1 : 0; }
std::vector<std::string> split(std::string line) {
  if (!line.empty() && line.back()=='\r') { line.pop_back(); }
  std::istringstream in(line); std::vector<std::string> v; std::string x;
  while (std::getline(in,x,',')) { v.push_back(x); }
  return v;
}
}

void MakeSyntheticOnlMon(int run=79513,
                         const char* input="../validate/TpcHitPruner_79513_0_qa.root",
                         const char* directory="synthetic_TPCMON",
                         const char* mapfile="../tpc_electronics_with_cdb.csv") {
  using SyntheticOnlMon::require;
  using SyntheticOnlMon::pads;
  using SyntheticOnlMon::half;
  using SyntheticOnlMon::split;
  try {
    require(run>0,"Invalid run");
    std::unique_ptr<TFile> f(TFile::Open(input,"READ"));
    require(f && !f->IsZombie(),"Cannot open occupancy input");
    auto* meta=f->Get<TH1D>("h_TpcHitPruner_Metadata");
    require(meta && meta->GetNbinsX()>=4 && std::string(meta->GetXaxis()->GetBinLabel(3))=="Events" && meta->GetBinContent(3)>0,"Missing or empty event metadata");
    // Run number is supplied explicitly: additive metadata is not reliable after hadd.
    TH2D* before[2][12]{};
    double total=0;
    for (int s=0;s<2;++s) for (int sec=0;sec<12;++sec) {
      auto* h=f->Get<TH2D>(Form("h_TpcHitPruner_Before_side%d_sector%d",s,sec)); // NOLINT(hicpp-vararg) -- ROOT formatting API
      require(h && h->GetNbinsX()==192 && h->GetNbinsY()==48,"Missing or incompatible BEFORE histogram");
      require(h->GetXaxis()->GetXmin()==-.5 && h->GetXaxis()->GetXmax()==191.5 && h->GetYaxis()->GetXmin()==6.5 && h->GetYaxis()->GetXmax()==54.5,"Unexpected axes");
      require(h->Integral()==h->GetEntries() && h->Integral(0,193,0,49)==h->GetEntries(),"Inconsistent entries or overflow");
      for (int l=7;l<=54;++l) for (int p=0;p<192;++p) {
        double v=h->GetBinContent(p+1,l-6);
        require(std::isfinite(v) && v>=0 && std::floor(v)==v,"Invalid occupancy");
        require(p<pads(l) || v==0,"Occupied nonphysical bin");
      }
      before[s][sec]=h; total+=h->Integral();
    }
    require(total>0,"Empty occupancy");
    std::ifstream in(mapfile); std::string line;
    require(bool(std::getline(in,line)),"Cannot read mapping CSV");
    auto header=split(line); std::map<std::string,size_t> col;
    for (size_t i=0;i<header.size();++i) { col.emplace(header[i],i); }
    std::array<std::array<std::vector<std::pair<double,int>>,48>,24> groups;
    bool seen[24][6656]{}; int rows=0;
    while (std::getline(in,line)) {
      auto v=split(line); require(v.size()==header.size(),"Malformed mapping row");
      auto get=[&](const char* k){return std::stoi(v.at(col.at(k)));};
      int e=get("ebdc");
      int b=get("root_bin");
      int s=get("side");
      int sec=get("sector");
      int l=get("layer");
      require(e>=0 && e<24 && b>=1 && b<=6656,"Invalid electronics address");
      require(s==(e<12?1:0) && sec==(17-e%12)%12 && get("poms_x")==b-1,"Inconsistent mapping");
      require(!seen[e][b-1],"Duplicate electronics bin"); seen[e][b-1]=true; ++rows;
      if (l>=7 && l<=54) {
        double phi=std::stod(v.at(col.at("cdb_phi"))); require(std::isfinite(phi),"Invalid phi");
        groups[e][l-7].emplace_back(phi,b);
      }
    }
    require(rows==159744,"Wrong electronics row count");
    std::array<std::unique_ptr<TH1D>,48> hist;
    for (auto& h:hist) { h=std::make_unique<TH1D>("Channels_in_Packet","Synthetic BEFORE occupancy",6656,-.5,6655.5); h->SetDirectory(nullptr); }
    int mapped=0; double translated=0;
    for (int e=0;e<24;++e) for (int l=7;l<=54;++l) {
      auto& g=groups[e][l-7]; int n=pads(l);
      int s=e<12?1:0;
      int sec=(17-e%12)%12;
      require(int(g.size())==n,"Incorrect layer multiplicity"); std::sort(g.begin(),g.end());
      for (int i=0;i<n;++i) {
        require(i==0 || std::abs(g[i].first-g[i-1].first)>=1e-10,"Duplicate phi");
        int b=g[i].second;
        int p=s==0?i:n-1-i;
        double v=before[s][sec]->GetBinContent(p+1,l-6);
        hist[e+24*half(b)]->SetBinContent(b,v); translated+=v; ++mapped;
      }
    }
    require(mapped==158976 && translated==total,"Translation count mismatch");
    require(gSystem->mkdir(directory,true)==0 || !gSystem->AccessPathName(directory,kWritePermission),"Cannot create output directory");
    auto name=[&](int server){return std::string(Form("%s/Run_%d-TPCMON_%d.root",directory,run,server));}; // NOLINT(hicpp-vararg) -- ROOT formatting API
    for (int j=0;j<48;++j) { require(gSystem->AccessPathName(name(j).c_str()),"Output already exists"); }
    for (int j=0;j<48;++j) {
      TFile out(name(j).c_str(),"CREATE"); require(!out.IsZombie(),"Cannot create synthetic file");
      TH1D always("Channels_Always","Synthetic unity normalization",6656,-.5,6655.5); always.SetDirectory(nullptr);
      for (int b=1;b<=6656;++b) { always.SetBinContent(b,1); }
      hist[j]->SetEntries(hist[j]->Integral());
      require(hist[j]->Write()>0 && always.Write()>0 && TNamed("SyntheticOccupancySource",input).Write()>0,"Write failed"); out.Close();
      TFile check(name(j).c_str(),"READ"); auto* p=check.Get<TH1D>("Channels_in_Packet"); auto* a=check.Get<TH1D>("Channels_Always");
      require(p && a && a->GetBinContent(1)==1 && p->GetNbinsX()==6656,"Readback failed");
      for (int b=1;b<=6656;++b) { require(p->GetBinContent(b)==hist[j]->GetBinContent(b),"Readback bin mismatch"); }
    }
    std::cout<<"PASS: "<<mapped<<" pads, "<<std::fixed<<total<<" BEFORE hits, 48 synthetic files written and read back\n";
  } catch (const std::exception& e) { std::cerr<<"MakeSyntheticOnlMon: "<<e.what()<<std::endl; gSystem->Exit(1); }
}
