
#include <ffamodules/CDBInterface.h>
#include <phool/recoConsts.h>

#include <iostream>
#include <string>

void CheckTpcCDB(int runnumber = 79514,
                 const std::string& tag = "2026p001")
{
  auto *rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", tag);
  rc->set_uint64Flag("TIMESTAMP", runnumber);

  const char* keys[] = {
    "TPC_DEADCHANNELMAP",
    "TPC_HOTCHANNELMAP",
    "TPC_FEE_CHANNEL_MAP",
    "TPC_DECODER_BAD_FEE"
  };

  std::cout << "Run " << runnumber
            << "  CDB tag " << tag << std::endl;

  for (const auto* key : keys)
  {
    std::string url = CDBInterface::instance()->getUrl(key);
    std::cout << key << " : "
              << (url.empty() ? "MISSING" : url)
              << std::endl;
  }
}
