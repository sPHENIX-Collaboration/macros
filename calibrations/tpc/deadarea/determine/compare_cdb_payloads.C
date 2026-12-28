#include <TFile.h>
#include <TTree.h>
#include <TLeaf.h>
#include <TSystem.h>

#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace tpc_cdb_compare
{
  using Schema = std::map<std::string, std::string>;

  const Schema single_schema = {
      {"ITotalDeadChannels", "Int_t"}};

  const Schema multiple_schema = {
      {"Fepsilon", "Float_t"},
      {"IID", "Int_t"},
      {"Ilayer", "Int_t"},
      {"Ipad", "Int_t"},
      {"Ireason", "Int_t"},
      {"Isector", "Int_t"},
      {"Iside", "Int_t"},
      {"gbco", "ULong_t"}};

  TTree* get_tree(TFile& file,
                  const std::string& name,
                  const Schema& schema)
  {
    auto* tree = dynamic_cast<TTree*>(file.Get(name.c_str()));

    if (!tree)
    {
      throw std::runtime_error("Missing tree: " + name);
    }

    if (tree->GetListOfBranches()->GetEntries() !=
        static_cast<int>(schema.size()))
    {
      throw std::runtime_error("Branch count mismatch: " + name);
    }

    for (const auto& [branch, type] : schema)
    {
      auto* leaf = tree->GetLeaf(branch.c_str());

      if (!tree->GetBranch(branch.c_str()) ||
          !leaf ||
          type != leaf->GetTypeName() ||
          leaf->GetLenStatic() != 1 ||
          leaf->GetLeafCount())
      {
        std::string message = "Invalid branch: ";
        message += name;
        message += '/';
        message += branch;
        throw std::runtime_error(message);
      }
    }

    return tree;
  }

  struct Channel
  {
    Int_t id = 0;
    Int_t side = 0;
    Int_t sector = 0;
    Int_t layer = 0;
    Int_t pad = 0;
    Int_t reason = 0;
    ULong_t bco = 0;
    Float_t epsilon = 0;
  };

  template <class T>
  void bind(TTree* tree, const char* name, T* address)
  {
    if (tree->SetBranchAddress(name, address) < 0)
    {
      throw std::runtime_error(
          std::string("Cannot bind branch: ") + name);
    }
  }

  void bind_channel(TTree* tree, Channel& c)
  {
    bind(tree, "IID", &c.id);
    bind(tree, "Iside", &c.side);
    bind(tree, "Isector", &c.sector);
    bind(tree, "Ilayer", &c.layer);
    bind(tree, "Ipad", &c.pad);
    bind(tree, "Ireason", &c.reason);
    bind(tree, "gbco", &c.bco);
    bind(tree, "Fepsilon", &c.epsilon);
  }

  void compare_run(const std::string& reference,
                   int run,
                   Long64_t& compared_rows)
  {
    const std::string filename =
        "tpc_dead_channels_" + std::to_string(run) + ".root";

    const std::string oldpath =
        reference + "/DeadAnalysis/CDB_Files/" + filename;

    const std::string newpath =
        "../DeadAnalysis/CDB_Files/" + filename;

    TFile oldfile(oldpath.c_str(), "READ");
    TFile newfile(newpath.c_str(), "READ");

    if (oldfile.IsZombie() || newfile.IsZombie())
    {
      throw std::runtime_error("Cannot open payload");
    }

    auto* oldsingle = get_tree(oldfile, "Single", single_schema);
    auto* newsingle = get_tree(newfile, "Single", single_schema);

    auto* oldmultiple =
        get_tree(oldfile, "Multiple", multiple_schema);

    auto* newmultiple =
        get_tree(newfile, "Multiple", multiple_schema);

    if (oldsingle->GetEntries() != 1 ||
        newsingle->GetEntries() != 1)
    {
      throw std::runtime_error("Invalid Single entry count");
    }

    Int_t oldcount = 0;
    Int_t newcount = 0;

    bind(oldsingle, "ITotalDeadChannels", &oldcount);
    bind(newsingle, "ITotalDeadChannels", &newcount);

    if (oldsingle->GetEntry(0) <= 0 ||
        newsingle->GetEntry(0) <= 0)
    {
      throw std::runtime_error("Cannot read Single tree");
    }

    if (oldcount < 0 ||
        oldcount != newcount ||
        oldmultiple->GetEntries() != oldcount ||
        newmultiple->GetEntries() != newcount)
    {
      throw std::runtime_error("Dead-channel count mismatch");
    }

    Channel a;
    Channel b;

    bind_channel(oldmultiple, a);
    bind_channel(newmultiple, b);

    for (Long64_t i = 0; i < oldcount; ++i)
    {
      if (oldmultiple->GetEntry(i) <= 0 ||
          newmultiple->GetEntry(i) <= 0)
      {
        throw std::runtime_error(
            "Cannot read entry " + std::to_string(i));
      }

      const bool same_epsilon =
          a.epsilon == b.epsilon ||
          (std::isnan(a.epsilon) && std::isnan(b.epsilon));

      if (a.id != b.id ||
          a.side != b.side ||
          a.sector != b.sector ||
          a.layer != b.layer ||
          a.pad != b.pad ||
          a.reason != b.reason ||
          a.bco != b.bco ||
          !same_epsilon)
      {
        throw std::runtime_error(
            "Calibration mismatch at entry " + std::to_string(i));
      }
    }

    compared_rows += oldcount;
  }
}

void compare_cdb_payloads(const std::string& reference,
                          int run = 0)
{
  std::vector<int> runs;

  if (run > 0)
  {
    runs.push_back(run);
  }
  else
  {
    std::ifstream input("../alltpc_runlist_CDB.txt");

    int r = 0;
    while (input >> r)
    {
      runs.push_back(r);
    }

    if (runs.empty() || !input.eof())
    {
      std::cerr << "ERROR: Invalid CDB run list" << std::endl;
      gSystem->Exit(1);
      return;
    }
  }

  size_t passed = 0;
  size_t failed = 0;
  Long64_t compared_rows = 0;

  const auto start = std::chrono::steady_clock::now();

  std::cout << "Reference: " << reference << "\n"
            << "Runs:      " << runs.size() << std::endl;

  for (size_t i = 0; i < runs.size(); ++i)
  {
    try
    {
      tpc_cdb_compare::compare_run(reference, runs[i], compared_rows);
      ++passed;
    }
    catch (const std::exception& e)
    {
      ++failed;
      std::cerr << "FAILED run " << runs[i]
                << ": " << e.what() << std::endl;
    }

    const size_t done = i + 1;

    if (done % 100 == 0 || done == runs.size())
    {
      const double elapsed =
          std::chrono::duration<double>(
              std::chrono::steady_clock::now() - start).count();

      const double remaining =
          elapsed * (runs.size() - done) / done;

      std::cout << "Runs: " << done << "/" << runs.size()
                << "  Passed: " << passed
                << "  Failed: " << failed
                << "  Rows: " << compared_rows
                << "  Elapsed: " << std::fixed
                << std::setprecision(1) << elapsed << " s"
                << "  ETA: " << remaining << " s"
                << std::endl;
    }
  }

  std::cout << "\n"
            << "Runs:          " << runs.size() << "\n"
            << "Passed:        " << passed << "\n"
            << "Failed:        " << failed << "\n"
            << "Compared rows: " << compared_rows
            << std::endl;

  gSystem->Exit(failed ? 1 : 0);
}
