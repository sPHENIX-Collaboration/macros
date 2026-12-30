#include <TFile.h>
#include <TSystem.h>
#include <TH2D.h>
#include <TH1D.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <TTree.h>
#include <TNamed.h>
#include <TParameter.h>
#include <TCanvas.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TString.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

const double recalibrationThreshold = 1.0;

namespace PrunerAnalysis {
int pads(int l) {
  if (l<23) {
    return 94;
  }
  if (l<39) {
    return 128;
  }
  return 192;
}
int reasonIndex(int r) {
  switch (r) {
  case -1: return 0;
  case 0: return 1;
  case 1: return 2;
  case 2: return 3;
  default: return 4;
  }
}
struct Channel { double before=0, after=0, eps=1; int reason=-1; };
using Grid = std::array<std::array<std::vector<Channel>,48>,2>;
double median(std::vector<double> v) {
  if(v.empty()) return 0;
  std::sort(v.begin(),v.end());
  return (v[(v.size()-1)/2]+v[v.size()/2])/2.;
}
void require(bool ok,const char* msg) { if(!ok) throw std::runtime_error(msg); }
}

void Analyze_TpcHitPruner(const char* input="TpcHitPruner_79513_0_qa.root",
                          const char* output="TpcHitPrunerAnalysis.root",
                          double minMedianOccupancy=100.) {
 using PrunerAnalysis::Grid;
 using PrunerAnalysis::median;
 using PrunerAnalysis::pads;
 using PrunerAnalysis::reasonIndex;
 using PrunerAnalysis::require;
 try {
  require(std::isfinite(recalibrationThreshold) && recalibrationThreshold>=0 && recalibrationThreshold<=1,"Invalid threshold");
  require(std::isfinite(minMedianOccupancy) && minMedianOccupancy>0,"Invalid minimum occupancy");
  std::unique_ptr<TFile> f(TFile::Open(input,"READ"));
  require(f && !f->IsZombie(),"Cannot open occupancy file");
   const bool managed = f->Get<TH1D>("h_TpcHitPruner_Metadata") != nullptr;
   const std::string prefix = managed ? "h_TpcHitPruner_" : "";
   auto* path=f->Get<TNamed>((prefix+"DeadMapPath").c_str());
   double removed=0;
   double events=0;
   double missingEvents=0;
   bool hasMissingMetadata=false;
   if (managed) {
     auto* meta=f->Get<TH1D>("h_TpcHitPruner_Metadata");
     require((meta->GetNbinsX()==4 || meta->GetNbinsX()==5),"Invalid metadata histogram");
     require(std::string(meta->GetXaxis()->GetBinLabel(3))=="Events" && std::string(meta->GetXaxis()->GetBinLabel(4))=="RemovedHits","Invalid metadata labels");
     events=meta->GetBinContent(3); removed=meta->GetBinContent(4);
      if(meta->GetNbinsX()==5) {
        require(std::string(meta->GetXaxis()->GetBinLabel(5))=="EventsWithoutCalibration","Invalid calibration metadata label");
        missingEvents=meta->GetBinContent(5);
        hasMissingMetadata=true;
      }
   } else {
     auto* oldRemoved=f->Get<TParameter<Long64_t>>("RemovedHits");
     auto* oldEvents=f->Get<TParameter<Long64_t>>("Events");
     require(oldRemoved && oldEvents,"Missing legacy metadata");
     removed=oldRemoved->GetVal(); events=oldEvents->GetVal();
   }
   require(path && std::isfinite(events) && std::isfinite(removed) && events>=0 && removed>=0 && std::floor(events)==events && std::floor(removed)==removed,"Invalid pruner metadata");
   const bool noCalibration=std::string(path->GetTitle()).empty();
   if(!hasMissingMetadata && noCalibration) missingEvents=events;
   require(std::isfinite(missingEvents) && missingEvents>=0 && missingEvents<=events && std::floor(missingEvents)==missingEvents,"Invalid missing-calibration event count");
   require(noCalibration ? missingEvents==events && removed==0 : missingEvents==0,"Mixed or inconsistent calibration metadata; analyze separate inputs");
   std::cout<<"Events without calibration: "<<missingEvents<<std::endl;
   if(noCalibration) std::cout<<"WARNING: No CDB calibration; empty mask, epsilon=1 is a proxy only. Not physics-certified."<<std::endl;
  Grid grid;
  for(int s=0;s<2;++s) for(int l=7;l<=54;++l) grid[s][l-7].resize(12*pads(l));
  for(int s=0;s<2;++s) for(int sec=0;sec<12;++sec) {
   auto* b=f->Get<TH2D>(Form("%sBefore_side%d_sector%d",prefix.c_str(),s,sec)); // NOLINT(hicpp-vararg)
   auto* a=f->Get<TH2D>(Form("%sAfter_side%d_sector%d",prefix.c_str(),s,sec)); // NOLINT(hicpp-vararg)
   for(auto* h:{b,a}) {
    require(h && h->GetNbinsX()==192 && h->GetNbinsY()==48,"Missing or incompatible histogram");
    require(h->GetXaxis()->GetXmin()==-0.5 && h->GetXaxis()->GetXmax()==191.5 && h->GetYaxis()->GetXmin()==6.5 && h->GetYaxis()->GetXmax()==54.5,"Unexpected axes");
    require(h->Integral(0,193,0,49)==h->GetEntries(),"Non-unit weights or inconsistent entries");
    require(h->Integral()==h->GetEntries(),"Underflow or overflow entries");
   }
   for(int l=7;l<=54;++l) for(int p=0;p<192;++p) {
    double nb=b->GetBinContent(p+1,l-6);
    double na=a->GetBinContent(p+1,l-6);
    require(std::isfinite(nb)&&std::isfinite(na)&&nb>=0&&na>=0,"Invalid occupancy");
    if(p>=pads(l)) { require(nb==0&&na==0,"Occupied nonphysical bin"); continue; }
    auto& c=grid[s][l-7][sec*pads(l)+p]; c.before=nb; c.after=na;
   }
  }
  int count=0;
  if(!noCalibration) {
   std::unique_ptr<TFile> db(TFile::Open(path->GetTitle(),"READ"));
   require(db && !db->IsZombie(),"Cannot open CDB payload");
   auto* single=db->Get<TTree>("Single"); auto* tree=db->Get<TTree>("Multiple");
   count=-1;
   require(single && single->GetEntries()==1 && single->SetBranchAddress("ITotalDeadChannels",&count)>=0,"Invalid Single tree");
   single->GetEntry(0);
   require(count>=0 && (tree ? tree->GetEntries()==count : count==0),"CDB row count mismatch");
   int s;
   int sec;
   int l;
   int p;
   int r; float eps; ULong_t bco;
   if(tree) {
    require(tree->SetBranchAddress("Iside",&s)>=0 && tree->SetBranchAddress("Isector",&sec)>=0 && tree->SetBranchAddress("Ilayer",&l)>=0 && tree->SetBranchAddress("Ipad",&p)>=0 && tree->SetBranchAddress("Ireason",&r)>=0 && tree->SetBranchAddress("Fepsilon",&eps)>=0 && tree->SetBranchAddress("gbco",&bco)>=0,"Missing CDB branches");
    for(Long64_t i=0;i<tree->GetEntries();++i) {
     require(tree->GetEntry(i)>0,"Cannot read CDB row");
     require(bco==0,"This analysis supports run-integrated masks only");
     require(s>=0&&s<2&&sec>=0&&sec<12&&l>=7&&l<=54&&p>=sec*pads(l)&&p<(sec+1)*pads(l),"Invalid CDB address");
     require(r==0||r==1||r==2||r==4,"Unknown CDB reason");
     require(r!=0||(std::isfinite(eps)&&eps<=0.2F),"Invalid WTF epsilon");
     auto& c=grid[s][l-7][p]; require(c.reason==-1,"Duplicate CDB channel"); c.reason=r; c.eps=eps;
    }
   }
  }
  // Include zero on a bin center; overflow is retained and reported.
  auto h1=std::make_unique<TH2D>("EpsilonBefore_vs_EpsilonCDB","Calibration validation;#epsilon_{CDB};#epsilon_{Before}",301,-.005,3.005,301,-.005,3.005);
  auto h2=std::make_unique<TH2D>("EpsilonAfter_vs_EpsilonBefore","Pruner validation;#epsilon_{Before};#epsilon_{After}",301,-.005,3.005,301,-.005,3.005);
  auto h1safe=std::make_unique<TH2D>("EpsilonBefore_vs_EpsilonCDB_Safe","Calibration validation (safe pads);#epsilon_{CDB};#epsilon_{Before}",301,-.005,3.005,301,-.005,3.005);
  auto h2safe=std::make_unique<TH2D>("EpsilonAfter_vs_EpsilonBefore_Safe","Pruner validation (safe pads);#epsilon_{Before};#epsilon_{After}",301,-.005,3.005,301,-.005,3.005);
  for(auto* h:{h1.get(),h2.get(),h1safe.get(),h2safe.get()}) h->SetDirectory(nullptr);
  // Side-resolved copies with identical binning and normalization.
  std::array<std::array<std::unique_ptr<TH2D>,4>,2> bySide;
  const std::array<TH2D*,4> prototypes{h1.get(),h2.get(),h1safe.get(),h2safe.get()};
  for(int side=0;side<2;++side) for(int k=0;k<4;++k) {
   auto* proto=prototypes[k];
   const TString name=Form("%s_side%d",proto->GetName(),side); // NOLINT(hicpp-vararg)
   bySide[side][k].reset(static_cast<TH2D*>(proto->Clone(name)));
   auto* h=bySide[side][k].get(); h->SetDirectory(nullptr); h->Reset();
   h->SetTitle(Form("%s - side %d",proto->GetTitle(),side)); // NOLINT(hicpp-vararg)
  }
  TH2D medB("MedianBefore","Nonzero median BEFORE;Layer;Side",48,6.5,54.5,2,-.5,1.5);
  TH2D medA("MedianAfter","Nonzero median AFTER;Layer;Side",48,6.5,54.5,2,-.5,1.5);
  medB.SetDirectory(nullptr); medA.SetDirectory(nullptr);
  struct Stats { long channels=0, zero=0, bad=0; double before=0,after=0; };
  std::array<Stats,5> stats{};
  const char* names[]={"Unlisted","WTF","HV","FEE","SAMPA"};
  long missingEps=0;
  long undefinedB=0;
  long undefinedA=0;
  long channels=0;
  long safeChannels=0;
  for(int side=0;side<2;++side) for(int layer=7;layer<=54;++layer) {
   auto& row=grid[side][layer-7]; std::vector<double> vb;
   std::vector<double> va;
   for(const auto& c:row) { if(c.before>0) vb.push_back(c.before); if(c.after>0) va.push_back(c.after); }
   double mb=median(vb);
   double ma=median(va);
   medB.SetBinContent(layer-6,side+1,mb); medA.SetBinContent(layer-6,side+1,ma);
   for(size_t ip=0;ip<row.size();++ip) {
    const auto& c=row[ip];
    const int local=ip%pads(layer);
    const bool safe=local>=2 && local<pads(layer)-2;
    safeChannels+=safe;
    ++channels;
    int k=reasonIndex(c.reason);
    auto& st=stats[k]; ++st.channels; st.before+=c.before; st.after+=c.after; st.zero+=(c.before==0);
    st.bad+=(c.after!=(k==0?c.before:0));
    if(!std::isfinite(c.eps)) ++missingEps;
    if(mb==0) ++undefinedB;
    if(ma==0) ++undefinedA;
    if(mb>0&&std::isfinite(c.eps)) h1->Fill(c.eps,c.before/mb);
    if(mb>0&&ma>0) h2->Fill(c.before/mb,c.after/ma);
    if(safe && mb>0 && std::isfinite(c.eps)) h1safe->Fill(c.eps,c.before/mb);
    if(safe && mb>0 && ma>0) h2safe->Fill(c.before/mb,c.after/ma);
    if(mb>0 && std::isfinite(c.eps)) bySide[side][0]->Fill(c.eps,c.before/mb);
    if(mb>0 && ma>0) bySide[side][1]->Fill(c.before/mb,c.after/ma);
    if(safe && mb>0 && std::isfinite(c.eps)) bySide[side][2]->Fill(c.eps,c.before/mb);
    if(safe && mb>0 && ma>0) bySide[side][3]->Fill(c.before/mb,c.after/ma);
   }
  }
  require(channels==158976,"Physical channel count mismatch");
  require(safeChannels==154368,"Safe channel count mismatch");
  std::cout<<"Safe channels: "<<safeChannels<<"; excluded edge channels: "<<channels-safeChannels<<std::endl;
  double totalB=0;
  double totalA=0; long bad=0;
  std::cout<<"Events: "<<events<<"  CDB rows: "<<count<<"\nReason Channels ZeroBefore Before After Removed Violations\n";
  for(int k=0;k<5;++k) { const auto& st=stats[k]; totalB+=st.before; totalA+=st.after; bad+=st.bad;
   printf("%-9s %7ld %7ld %12.0f %12.0f %12.0f %7ld\n",names[k],st.channels,st.zero,st.before,st.after,st.before-st.after,st.bad); } // NOLINT(hicpp-vararg)
  printf("Total before %.0f after %.0f removed %.0f; metadata %lld\n",totalB,totalA,totalB-totalA,(long long)removed); // NOLINT(hicpp-vararg)
  printf("Raw pruning check: %s (%ld channel violations)\n",bad==0&&totalB-totalA==removed?"PASS":"FAIL",bad); // NOLINT(hicpp-vararg)
  printf("Nonfinite CDB epsilon: %ld; undefined BEFORE/AFTER normalization: %ld / %ld channels\n",missingEps,undefinedB,undefinedA); // NOLINT(hicpp-vararg)
  for(auto* h:{h1.get(),h2.get(),h1safe.get(),h2safe.get()}) printf("%s: %.0f entries, %.0f outside plotted range\n",h->GetName(),h->GetEntries(),h->GetEntries()-h->Integral()); // NOLINT(hicpp-vararg)
  for(int k=0;k<4;++k) {
   require(bySide[0][k]->GetEntries()+bySide[1][k]->GetEntries()==prototypes[k]->GetEntries(),"Side histogram entry mismatch");
   for(int side=0;side<2;++side) {
    auto* h=bySide[side][k].get();
    printf("%s: %.0f entries, %.0f outside plotted range\n",h->GetName(),h->GetEntries(),h->GetEntries()-h->Integral()); // NOLINT(hicpp-vararg)
   }
  }
  require(gSystem->AccessPathName(output),"Analysis output already exists");
  // Diagnostic only: keep the existing normalization and all physics plots.
  TString reportName(output); if(reportName.EndsWith(".root")) reportName.Remove(reportName.Length()-5);
  reportName+="_Discrepancies.txt";
  std::ofstream report(reportName.Data()); require(bool(report),"Cannot create discrepancy report");
  report<<std::setprecision(9)<<"Unlisted CDB epsilon=1 is a proxy, not a measurement.\n"
    <<"Excluded side 0 sector 10 R1 from diagnostics only.\n"
    <<"A: dead CDB/live BEFORE; B: live CDB/dead BEFORE; C: listed live CDB/live BEFORE.\n"
    <<"Neighbor format: local:epsCDB:epsBefore:reason. No sector wrapping.\n";
  auto kind=[](double e,double b,int reason) {
    if(!std::isfinite(e)||!std::isfinite(b)) return -1;
    if(e<0.2 && b>0.8) return 0;
    if(e>0.8 && b<0.2) return 1;
    if(e>0.8 && b>0.8 && reason!=-1) return 2;
    return -1;
  };
  // Independent zero-offset assessment, including all sectors.
  struct Assessment { long eligible=0, evaluated=0, lowStats=0, a=0, b=0, c=0; };
  Assessment assessment[2][3]{};
  Assessment overall;
  for(int side=0;side<2;++side) for(int layer=7;layer<=54;++layer) {
    auto& st=assessment[side][(layer-7)/16];
    double mb=medB.GetBinContent(layer-6,side+1);
    const auto& row=grid[side][layer-7];
    int n=pads(layer);
    for(size_t p=0;p<row.size();++p) {
      int local=p%n;
      if(local<2 || local>=n-2) continue;
      ++st.eligible;
      if(mb<minMedianOccupancy) ++st.lowStats;
      const auto& c=row[p];
      if(noCalibration || mb<minMedianOccupancy || !std::isfinite(c.eps)) continue;
      ++st.evaluated;
      int t=kind(c.eps,c.before/mb,c.reason);
      if(t==0) ++st.a;
      if(t==1) ++st.b;
      if(t==2) ++st.c;
    }
  }
  auto fraction=[](const Assessment& st) {
    return st.evaluated ? double(st.a+st.b+st.c)/st.evaluated : -1.;
  };
  auto recommendation=[&](const Assessment& st) {
    if(noCalibration) return 1;
    if(bad!=0 || totalB-totalA!=removed || !st.evaluated) return -1;
    if(fraction(st)>=recalibrationThreshold) return 1;
    return st.lowStats ? -1 : 0;
  };
  auto statusName=[](int v) {
    if (v==1) {
      return "YES";
    }
    if (v==0) {
      return "NO";
    }
    return "INDETERMINATE";
  };
  std::ostringstream assessmentReport;
  assessmentReport<<std::setprecision(9)
    <<"\nRecalibration assessment: zero offset, safe pads, all sectors\n"
    <<"Threshold fraction: "<<recalibrationThreshold<<"; minimum layer median: "<<minMedianOccupancy<<"\n"
    <<"Nonfinite CDB epsilon excluded; fraction -1 means no evaluated channels.\n"
    <<"Side Region Eligible Evaluated LowStatistics A B C Fraction Recommendation\n";
  bool anyYes=false;
  bool anyUnknown=false;
  auto printAssessment=[&](const Assessment& st) {
    int status=recommendation(st);
    anyYes|=status==1; anyUnknown|=status==-1;
    assessmentReport<<st.eligible<<' '<<st.evaluated<<' '<<st.lowStats<<' '
      <<st.a<<' '<<st.b<<' '<<st.c<<' '<<fraction(st)<<' '<<statusName(status)<<'\n';
  };
  for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) {
    const auto& st=assessment[side][reg];
    overall.eligible+=st.eligible; overall.evaluated+=st.evaluated;
    overall.lowStats+=st.lowStats; overall.a+=st.a; overall.b+=st.b; overall.c+=st.c;
    assessmentReport<<side<<' '<<reg+1<<' '; printAssessment(st);
  }
  assessmentReport<<"Overall "; printAssessment(overall);
  int finalStatus=anyUnknown?-1:0;
  if (anyYes) {
    finalStatus=1;
  }
  assessmentReport<<"Recalibration recommended (overall or any region): "<<statusName(finalStatus)<<'\n';
  std::cout<<assessmentReport.str();
  report<<assessmentReport.str();
  auto reasonName=[&](int r){return names[reasonIndex(r)];};
  struct Scan { long a=0,b=0,c=0,compared=0,finite=0; };
  Scan scan[2][3][3]{};
   std::unique_ptr<TH1D> sh[2][3][3][3];
   for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) for(int d=-1;d<=1;++d) for(int k=0;k<3;++k) {
     int n=pads(7+16*reg);
     sh[side][reg][d+1][k]=std::make_unique<TH1D>(Form("SafeShift_%d_side%d_R%d_%c",d,side,reg+1,'A'+k),";Local pad;Channels",n-6,2.5,n-3.5); // NOLINT(hicpp-vararg)
     sh[side][reg][d+1][k]->SetDirectory(nullptr);
   }
   TString safeReportName(output); if(safeReportName.EndsWith(".root")) safeReportName.Remove(safeReportName.Length()-5);
   safeReportName+="_SafeDiscrepancies.txt";
   std::ofstream safeReport(safeReportName.Data()); require(bool(safeReport),"Cannot create safe report");
   safeReport<<std::setprecision(9)<<"Common safe targets: local 3 through n-4; all three source epsilons finite. Unlisted epsilon=1 is a proxy. Excluded side 0 sector 10 R1.\nshift type side sector region layer targetGlobal targetLocal sourceGlobal sourceLocal sourcePhi epsCDB epsBefore rawBefore rawAfter sourceReason leftEpsCDB rightEpsCDB leftEpsBefore rightEpsBefore\n";
  long totals[2][3][3]{};
  std::array<std::array<std::array<std::unique_ptr<TH1D>,3>,3>,2> dh;
  for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) for(int k=0;k<3;++k) {
    int n=pads(7+16*reg);
    dh[side][reg][k]=std::make_unique<TH1D>(Form("Discrepancy_%c_side%d_R%d",'A'+k,side,reg+1),Form("Side %d R%d type %c;Local pad;Channels",side,reg+1,'A'+k),n,-.5,n-.5); // NOLINT(hicpp-vararg)
    dh[side][reg][k]->SetDirectory(nullptr);
  }
  report<<"type side sector region layer global local phi safe epsCDB epsBefore rawBefore rawAfter reason left right\n";
  for(int k=0;k<3;++k) for(int side=0;side<2;++side) for(int sec=0;sec<12;++sec) for(int layer=7;layer<=54;++layer) {
    int reg=(layer-7)/16;
    int n=pads(layer);
    if(side==0&&sec==10&&reg==0) continue;
    double mb=medB.GetBinContent(layer-6,side+1); if(mb<=0) continue;
    const auto& row=grid[side][layer-7];
    for(int local=0;local<n;++local) {
      int p=sec*n+local; const auto& c=row[p]; double b=c.before/mb;
       // All three source pads and the target must be safe. Use a common finite sample.
       if(k==0 && local>=3 && local<n-3) for(int d=-1;d<=1;++d) {
         auto& st=scan[side][reg][d+1]; const auto& src=row[p-d]; ++st.compared;
         if(!std::isfinite(row[p-1].eps)||!std::isfinite(c.eps)||!std::isfinite(row[p+1].eps)) continue;
         ++st.finite;
         int t=kind(src.eps,b,src.reason); if(t==0) ++st.a; if(t==1) ++st.b; if(t==2) ++st.c;
         if(t>=0) {
           sh[side][reg][d+1][t]->Fill(local);
           safeReport<<d<<' '<<char('A'+t)<<' '<<side<<' '<<sec<<' '<<reg+1<<' '<<layer<<' '<<p<<' '<<local<<' '<<p-d<<' '<<local-d<<' '<<(side==0?local-d:n-1-local+d)<<' '<<src.eps<<' '<<b<<' '<<c.before<<' '<<c.after<<' '<<reasonName(src.reason)<<' '<<row[p-d-1].eps<<' '<<row[p-d+1].eps<<' '<<row[p-1].before/mb<<' '<<row[p+1].before/mb<<'\n';
         }
       }
      if(kind(c.eps,b,c.reason)!=k) continue;
      ++totals[side][reg][k]; dh[side][reg][k]->Fill(local);
      report<<char('A'+k)<<' '<<side<<' '<<sec<<' '<<reg+1<<' '<<layer<<' '<<p<<' '<<local<<' '<<(side==0?local:n-1-local)<<' '<<(local>=2&&local<n-2)<<' '<<c.eps<<' '<<b<<' '<<c.before<<' '<<c.after<<' '<<reasonName(c.reason);
      for(int d:{-1,1}) {
        if(local+d<0||local+d>=n) report<<" NA";
        else { const auto& q=row[p+d]; report<<' '<<local+d<<':'<<q.eps<<':'<<q.before/mb<<':'<<reasonName(q.reason); }
      }
      report<<'\n';
    }
  }
  std::ostringstream summary;
  summary<<"\nAll-pad discrepancy totals (excluded module omitted)\nside region A B C\n";
  for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) summary<<side<<' '<<reg+1<<' '<<totals[side][reg][0]<<' '<<totals[side][reg][1]<<' '<<totals[side][reg][2]<<'\n';
  summary<<"\nOffset scan: common safe target pads (local 3 through n-4), common finite sample; +1 moves CDB address up\nside region shift compared finite A B A+B C\n";
  for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) for(int d=-1;d<=1;++d) {
    const auto& st=scan[side][reg][d+1]; summary<<side<<' '<<reg+1<<' '<<d<<' '<<st.compared<<' '<<st.finite<<' '<<st.a<<' '<<st.b<<' '<<st.a+st.b<<' '<<st.c<<'\n';
  }
   safeReport<<summary.str(); safeReport.close(); require(bool(safeReport),"Safe report write failed");
   report<<summary.str(); report.close(); require(bool(report),"Discrepancy report write failed");
  std::cout<<summary.str()<<"Wrote "<<reportName<<std::endl;
  TFile out(output,"CREATE"); require(!out.IsZombie(),"Cannot create analysis output (already exists?)");
  h1->Write(); h2->Write(); h1safe->Write(); h2safe->Write(); medB.Write(); medA.Write();
  TNamed("DeadMapPath",path->GetTitle()).Write(); TNamed("OccupancyInput",input).Write();
  TParameter<Long64_t>("EventsWithoutCalibration",static_cast<Long64_t>(missingEvents)).Write();
  TParameter<int>("CalibrationAvailable",!noCalibration).Write();
  TParameter<Long64_t>("PruningViolations",bad).Write();
  TParameter<int>("BookkeepingPass",totalB-totalA==removed).Write();
  TParameter<double>("RecalibrationThreshold",recalibrationThreshold).Write();
  TParameter<double>("RecalibrationMinMedianOccupancy",minMedianOccupancy).Write();
  TParameter<int>("RecalibrationRecommended",finalStatus).Write();
  auto writeAssessment=[&](const char* label,const Assessment& st) {
    TParameter<Long64_t>(Form("Recalibration_%s_Eligible",label),st.eligible).Write(); // NOLINT(hicpp-vararg)
    TParameter<Long64_t>(Form("Recalibration_%s_Evaluated",label),st.evaluated).Write(); // NOLINT(hicpp-vararg)
    TParameter<Long64_t>(Form("Recalibration_%s_LowStatistics",label),st.lowStats).Write(); // NOLINT(hicpp-vararg)
    TParameter<Long64_t>(Form("Recalibration_%s_A",label),st.a).Write(); // NOLINT(hicpp-vararg)
    TParameter<Long64_t>(Form("Recalibration_%s_B",label),st.b).Write(); // NOLINT(hicpp-vararg)
    TParameter<Long64_t>(Form("Recalibration_%s_C",label),st.c).Write(); // NOLINT(hicpp-vararg)
    TParameter<double>(Form("Recalibration_%s_Fraction",label),fraction(st)).Write(); // NOLINT(hicpp-vararg)
    TParameter<int>(Form("Recalibration_%s_Status",label),recommendation(st)).Write(); // NOLINT(hicpp-vararg)
  };
  writeAssessment("Overall",overall);
  for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) {
    std::string label="Side"+std::to_string(side)+"_R"+std::to_string(reg+1);
    writeAssessment(label.c_str(),assessment[side][reg]);
  }
  gStyle->SetOptStat(0);
  auto* canvas=new TCanvas("cPrunerCorrelations","TPC pruner correlations",1400,650); canvas->Divide(2,1);
  canvas->cd(1); gPad->SetLogz(); gPad->SetRightMargin(.15); h1->DrawCopy("COLZ");
  canvas->cd(2); gPad->SetLogz(); gPad->SetRightMargin(.15); h2->DrawCopy("COLZ");
  canvas->Write();
  auto* safeCanvas=new TCanvas("cPrunerCorrelationsSafe","TPC pruner correlations - safe pads",1400,650); safeCanvas->Divide(2,1);
  safeCanvas->cd(1); gPad->SetLogz(); gPad->SetRightMargin(.15); h1safe->DrawCopy("COLZ");
  safeCanvas->cd(2); gPad->SetLogz(); gPad->SetRightMargin(.15); h2safe->DrawCopy("COLZ");
  safeCanvas->Write();
  for(auto& side:bySide) for(auto& h:side) h->Write();
  std::array<TCanvas*,2> sideCanvases{};
  for(int safe=0;safe<2;++safe) {
   auto* c=new TCanvas(safe?"cPrunerSafeBySide":"cPrunerBySide",safe?"Safe pads by side":"All pads by side",1400,1200);
   sideCanvases[safe]=c; c->Divide(2,2);
   for(int k=0;k<2;++k) {
    const int idx=2*safe+k;
    const double zmax=std::max(1.01,std::max(bySide[0][idx]->GetMaximum(),bySide[1][idx]->GetMaximum()));
    for(int side=0;side<2;++side) {
     c->cd(2*side+k+1); gPad->SetLogz(); gPad->SetRightMargin(.15);
     auto* h=bySide[side][idx].get(); h->SetMinimum(1); h->SetMaximum(zmax); h->DrawCopy("COLZ");
    }
   }
   c->Write();
  }
  auto* dc=new TCanvas("cDiscrepancies","Discrepancies by local pad",1500,850); dc->Divide(3,2);
  for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) {
    dc->cd(side*3+reg+1);
    double ymax=1; for(auto& h:dh[side][reg]) ymax=std::max(ymax,h->GetMaximum());
    for(int k=0;k<3;++k) { auto* h=dh[side][reg][k].get(); h->SetLineColor(k+2); h->SetMaximum(1.15*ymax); h->SetTitle(Form("Side %d R%d;Local pad;Channels",side,reg+1)); h->Write(); h->DrawCopy(k==0?"HIST":"HIST SAME"); } // NOLINT(hicpp-vararg)
    auto* legend=new TLegend(.65,.72,.89,.89); for(int k=0;k<3;++k) legend->AddEntry(dh[side][reg][k].get(),Form("Type %c",'A'+k),"l"); legend->Draw(); // NOLINT(hicpp-vararg)
  }
  dc->Write(); TString dp(output); if(dp.EndsWith(".root")) dp.Remove(dp.Length()-5); dp+="_Discrepancies.png"; dc->SaveAs(dp);
   for(int d=-1;d<=1;++d) {
     auto* sc=new TCanvas(Form("cSafeShift%d",d),Form("Safe pad shift %+d",d),1500,850); sc->Divide(3,2); // NOLINT(hicpp-vararg)
     for(int side=0;side<2;++side) for(int reg=0;reg<3;++reg) {
       sc->cd(side*3+reg+1);
       double ymax=1;
       for(int j=0;j<3;++j) for(int k=0;k<3;++k) ymax=std::max(ymax,sh[side][reg][j][k]->GetMaximum());
       auto* legend=new TLegend(.62,.70,.89,.89);
       for(int k=0;k<3;++k) {
         auto* h=sh[side][reg][d+1][k].get();
         h->SetLineColor(k+2); h->SetMinimum(0); h->SetMaximum(1.15*ymax);
         h->SetTitle(Form("Side %d R%d shift %+d;Local pad;Channels",side,reg+1,d)); // NOLINT(hicpp-vararg)
         h->Write(); auto* drawn=h->DrawCopy(k==0?"HIST":"HIST SAME");
         legend->AddEntry(drawn,Form("Type %c (%ld)",'A'+k,(long)h->GetEntries()),"l"); // NOLINT(hicpp-vararg)
       }
       legend->Draw();
     }
     sc->Write(); TString sp(output); if(sp.EndsWith(".root")) sp.Remove(sp.Length()-5);
     const char* shiftName="zero";
     if (d<0) {
       shiftName="minus1";
     } else if (d>0) {
       shiftName="plus1";
     }
     sp+=Form("_SafeShift_%s.png",shiftName); sc->SaveAs(sp); // NOLINT(hicpp-vararg)
   }
  out.Close();
  TString png(output); if(png.EndsWith(".root")) png.Remove(png.Length()-5); png+=".png"; canvas->SaveAs(png);
  TString safePng(output); if(safePng.EndsWith(".root")) safePng.Remove(safePng.Length()-5); safePng+="_Safe.png"; safeCanvas->SaveAs(safePng);
  for(int safe=0;safe<2;++safe) {
   TString sidePng(output); if(sidePng.EndsWith(".root")) sidePng.Remove(sidePng.Length()-5);
   sidePng+=safe?"_Safe_BySide.png":"_BySide.png";
   sideCanvases[safe]->SaveAs(sidePng); std::cout<<"Wrote "<<sidePng<<std::endl;
  }
  std::cout<<"Wrote "<<output<<", "<<png<<" and "<<safePng<<std::endl;
 } catch(const std::exception& e) { std::cerr<<"Analyze_TpcHitPruner: "<<e.what()<<std::endl; }
}
