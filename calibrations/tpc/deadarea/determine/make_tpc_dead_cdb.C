#include <cdbobjects/CDBTTree.h>
#include <TSystem.h>
#include <TFile.h>
#include <TTree.h>
#include <TLeaf.h>
#include <cstdint>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
R__LOAD_LIBRARY(libcdbobjects.so)

namespace tpc_dead_cdb {
using Row = std::map<std::string,std::string>;
std::vector<std::string> split(std::string s) {
  if (!s.empty() && s.back()=='\r') s.pop_back();
  std::vector<std::string> v; std::istringstream in(s); std::string x;
  while(std::getline(in,x,',')) v.push_back(x);
  return v;
}
std::vector<Row> read(const std::string& path) {
  std::ifstream in(path); std::string line;
  if(!std::getline(in,line)) throw std::runtime_error("Cannot read "+path);
  auto h=split(line); std::vector<Row> rows;
  while(std::getline(in,line)) {
    auto v=split(line); if(v.size()!=h.size()) throw std::runtime_error("Malformed CSV: "+path);
    Row r; for(size_t i=0;i<h.size();++i) r.emplace(h[i],v[i]); rows.push_back(r);
  }
  return rows;
}
int integer(const Row& r,const std::string& k) {
  size_t n=0; const auto& s=r.at(k); int v=std::stoi(s,&n);
  if(n!=s.size()) throw std::runtime_error("Invalid integer: "+k); return v;
}
struct Channel { int side,sector,layer,pad,reason; float epsilon; };
}

void make_tpc_dead_cdb(int run=79513) {
  using tpc_dead_cdb::Channel;
  using tpc_dead_cdb::integer;
  using tpc_dead_cdb::read;
  // Zero denotes the run-integrated default; future values are GL1 BCO interval starts.
  constexpr uint64_t run_integrated_bco = 0;
  std::string tag=std::to_string(run);
  std::string output="../DeadAnalysis/CDB_Files/tpc_dead_channels_"+tag+".root";
  std::string temp=output+".tmp.root";
  try {
    auto summaries=read("../onlmon/csv/tpc_run_summary_"+tag+".csv");
    if(summaries.size()!=1) throw std::runtime_error("Expected one summary row");
    const auto& s=summaries.front();
    if(integer(s,"run")!=run || s.at("status")!="COMPLETE" || integer(s,"tracking_pads")!=158976)
      throw std::runtime_error("Invalid run summary");
    auto rows=read("../onlmon/csv/tpc_dead_channels_"+tag+".csv");
    std::vector<Channel> channels; std::set<std::array<int,3>> seen;
    std::map<std::string,int> counts;
    const std::map<std::string,int> reasons={{"HV",1},{"FEE",2},{"SAMPA",4},{"WTF",0}};
    for(const auto& r:rows) {
      int side=integer(r,"side");
      int sector=integer(r,"sector");
      int layer=integer(r,"layer");
      int phi=integer(r,"phi_index");
      if(integer(r,"run")!=run || side<0 || side>1 || sector<0 || sector>11 || layer<7 || layer>54)
        throw std::runtime_error("Invalid channel address");
      int n=192;
      if (layer<=22)
      {
        n=94;
      }
      else if (layer<=38)
      {
        n=128;
      }
      if(phi<0 || phi>=n) throw std::runtime_error("Invalid phi_index");
      // OnlMon local phi ordering is reversed relative to reconstruction on side 1 only.
      int pad=(side==0) ? sector*n+phi : (sector+1)*n-1-phi;
      if(!seen.insert({side,layer,pad}).second) throw std::runtime_error("Duplicate channel");
      auto cls=r.at("classification"); int reason=reasons.at(cls); ++counts[cls];
      const auto& es=r.at("epsilon"); size_t used=0;
      float eps=es=="NA"?NAN:std::stof(es,&used);
      if(es!="NA" && (used!=es.size() || !std::isfinite(eps))) throw std::runtime_error("Invalid epsilon");
      if(reason==0 && (!std::isfinite(eps) || eps>0.2F)) throw std::runtime_error("Invalid WTF epsilon");
      channels.push_back({side,sector,layer,pad,reason,eps});
    }
    if(channels.empty() || channels.size()!=size_t(integer(s,"total_dead")) ||
       counts["HV"]!=integer(s,"hv_dead") || counts["FEE"]!=integer(s,"fee_dead") ||
       counts["SAMPA"]!=integer(s,"sampa_dead") || counts["WTF"]!=integer(s,"wtf_dead") ||
       integer(s,"not_classified_dead")+integer(s,"total_dead")!=158976)
      throw std::runtime_error("CSV/summary count mismatch");
    if(!gSystem->AccessPathName(output.c_str())) throw std::runtime_error("Output already exists: "+output);
    if(!gSystem->AccessPathName(temp.c_str())) throw std::runtime_error("Temporary file already exists: "+temp);
    {
      CDBTTree cdb(temp);
      cdb.SetSingleIntValue("TotalDeadChannels",int(channels.size()));
      for(size_t i=0;i<channels.size();++i) {
        const auto& c=channels[i];
        cdb.SetUInt64Value(i,"bco",run_integrated_bco);
        cdb.SetIntValue(i,"side",c.side); cdb.SetIntValue(i,"sector",c.sector);
        cdb.SetIntValue(i,"layer",c.layer); cdb.SetIntValue(i,"pad",c.pad);
        cdb.SetIntValue(i,"reason",c.reason); cdb.SetFloatValue(i,"epsilon",c.epsilon);
      }
      cdb.Commit(); cdb.CommitSingle(); cdb.WriteCDBTTree();
    }
    {
      TFile f(temp.c_str(),"READ");
      auto* t=dynamic_cast<TTree*>(f.Get("Multiple"));
      auto* single=dynamic_cast<TTree*>(f.Get("Single"));
      if(f.IsZombie() || !t || !single || t->GetEntries()!=Long64_t(channels.size()) || single->GetEntries()!=1)
        throw std::runtime_error("ROOT structure validation failed");
      auto* bco_leaf=t->GetLeaf("gbco");
      if(!bco_leaf || std::string(bco_leaf->GetTypeName())!="ULong_t")
        throw std::runtime_error("Missing or incorrect uint64 BCO branch");
    }
    {
      CDBTTree check(temp);
      if(check.GetSingleIntValue("TotalDeadChannels")!=int(channels.size())) throw std::runtime_error("Readback count mismatch");
      for(size_t i=0;i<channels.size();++i) {
        const auto& c=channels[i]; float e=check.GetFloatValue(i,"epsilon");
        if(check.GetUInt64Value(i,"bco")!=run_integrated_bco ||
           check.GetIntValue(i,"side")!=c.side || check.GetIntValue(i,"sector")!=c.sector ||
           check.GetIntValue(i,"layer")!=c.layer || check.GetIntValue(i,"pad")!=c.pad ||
           check.GetIntValue(i,"reason")!=c.reason || !(e==c.epsilon || (std::isnan(e)&&std::isnan(c.epsilon))))
          throw std::runtime_error("Readback mismatch at row "+std::to_string(i));
      }
    }
    if(gSystem->Rename(temp.c_str(),output.c_str())!=0) throw std::runtime_error("Cannot rename temporary payload");
    std::cout<<"HV="<<counts["HV"]<<" FEE="<<counts["FEE"]<<" SAMPA="<<counts["SAMPA"]<<" WTF="<<counts["WTF"]<<" TOTAL="<<channels.size()<<"\nVALIDATED "<<output<<std::endl;
  } catch(const std::exception& e) {
    std::cerr<<"FAILED run "<<run<<": "<<e.what()<<std::endl; gSystem->Exit(1);
  }
}
