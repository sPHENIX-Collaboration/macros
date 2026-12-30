// Export the exact TPC_FEE_CHANNEL_MAP used by Fun4All.
// Usage: root -l -b -q 'export_tpc_fee_cdb.C("ProdA_2024", 123456)'
// Supply the SAME global tag and timestamp as your usual reconstruction job.
//#include <cdbobjects/CDBInterface.h>

#include <ffamodules/CDBInterface.h>

#include <cdbobjects/CDBTTree.h>
#include <phool/recoConsts.h>
#include <TSystem.h>
#include <fstream>
#include <iostream>
#include <string>

void export_tpc_fee_cdb(const char* globaltag="newcdbtag", unsigned long long timestamp=79513,
                        const char* output="tpc_fee_cdb.csv")
{
  if (!globaltag || !globaltag[0]) {
    std::cerr << "ERROR: provide the reconstruction CDB_GLOBALTAG\n";
    return;
  }
  auto* rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", globaltag);
  rc->set_uint64Flag("TIMESTAMP", timestamp);
  std::string url = CDBInterface::instance()->getUrl("TPC_FEE_CHANNEL_MAP");
  if (url.empty() || url[0] != '/') {
    std::cerr << "ERROR: CDB did not return a local calibration file: " << url << '\n';
    return;
  }
  CDBTTree tree(url);
  tree.LoadCalibrations();
  std::ofstream out(output);
  if (!out) { std::cerr << "ERROR: cannot write " << output << '\n'; return; }
  out << "poms_x,layer,cdb_phi\n";
  unsigned int active=0;
  unsigned int inactive=0;
  for (unsigned int key=0; key<6656; ++key) {
    const int layer = tree.GetIntValue(key,"layer");
    const double phi = tree.GetDoubleValue(key,"phi");
    out << key << ',' << layer << ',' << phi << '\n';
    if (layer >= 7 && layer <= 54) ++active; else ++inactive;
  }
  std::cout << "Wrote " << output << " (6656 keys; " << active
            << " instrumented, " << inactive << " other)\n";
  std::cout << "CDB source: " << url << '\n';
}
