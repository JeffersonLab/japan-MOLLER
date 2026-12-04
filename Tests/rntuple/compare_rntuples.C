// Compare the RNTuples of a JAPAN output file with those of a reference file,
// entry by entry and field by field (raw bytes; std::vector<double> fields by
// content).  The file to check may have RNTuple segment files
// (qwparity --rntuple-segment-seconds): its RNTuples are then read from the
// file and all of its <name>.rntNNNN.root segments, in order.
//
//   root -l -b -q 'compare_rntuples.C("reference/isu_sample_4.root", "other/isu_sample_4.root")'
//
// Prints one line per RNTuple and a TOTAL line ending in "-- OK" when all
// entries and values are identical; returns the number of problems.
#include <ROOT/REntry.hxx>
#include <ROOT/RNTupleReader.hxx>
#include <TFile.h>
#include <TKey.h>
#include <TString.h>
#include <TSystem.h>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {
std::vector<std::string> NTupleNames(const std::string& file) {
  std::vector<std::string> names;
  TFile f(file.c_str(), "READ");
  if (f.IsZombie()) return names;
  TIter next(f.GetListOfKeys());
  while (TKey* key = (TKey*)next())
    if (TString(key->GetClassName()).Contains("RNTuple")) names.push_back(key->GetName());
  return names;
}
}  // namespace

int compare_rntuples(const char* reference, const char* file) {
  std::string base = file;
  if (base.size() > 5 && base.compare(base.size() - 5, 5, ".root") == 0) base.resize(base.size() - 5);
  std::vector<std::string> segments;
  for (int n = 0;; n++) {
    std::string s = Form("%s.rnt%04d.root", base.c_str(), n);
    if (gSystem->AccessPathName(s.c_str())) break;
    segments.push_back(s);
  }
  std::cout << "segment files: " << segments.size() << std::endl;
  long long problems = 0;
  if (!gSystem->AccessPathName(Form("%s.rnt%04d.root.part", base.c_str(), (int)segments.size()))) {
    std::cout << "INCOMPLETE segment file (.part) left behind" << std::endl;
    problems++;
  }

  // Files of the checked output holding each RNTuple
  std::map<std::string, std::vector<std::string>> files;
  for (auto& n : NTupleNames(file)) files[n].push_back(file);
  for (auto& s : segments)
    for (auto& n : NTupleNames(s)) files[n].push_back(s);

  const std::vector<std::string> refNames = NTupleNames(reference);
  long long totalValues = 0, totalDiffs = 0;
  for (auto& name : refNames) {
    if (files.count(name) == 0) {
      std::cout << name << ": MISSING" << std::endl;
      problems++;
      continue;
    }
    auto refReader = ROOT::RNTupleReader::Open(name, reference);
    auto refEntry = refReader->CreateEntry();
    const long long nref = refReader->GetNEntries();
    long long iref = 0, diffs = 0, values = 0;
    std::string where;
    for (auto& f : files[name]) {
      auto reader = ROOT::RNTupleReader::Open(name, f);
      auto entry = reader->CreateEntry();
      for (long long i = 0; i < (long long)reader->GetNEntries() && iref < nref; i++, iref++) {
        refReader->LoadEntry(iref, *refEntry);
        reader->LoadEntry(i, *entry);
        for (const auto& value : *refEntry) {
          const std::string field = value.GetField().GetFieldName();
          const std::string type = value.GetField().GetTypeName();
          const void* a = value.GetPtr<void>().get();
          const void* b = entry->GetPtr<void>(field).get();
          bool same;
          if (type.rfind("std::vector<", 0) == 0) {
            same = (*static_cast<const std::vector<double>*>(a) == *static_cast<const std::vector<double>*>(b));
          } else {
            same = (std::memcmp(a, b, value.GetField().GetValueSize()) == 0);
          }
          values++;
          if (!same) {
            if (diffs == 0) where = field + " entry " + std::to_string(iref);
            diffs++;
          }
        }
      }
    }
    std::cout << name << ": entries " << nref << " / " << iref << " in " << files[name].size()
              << " file(s), values " << values << ", diffs " << diffs
              << (diffs ? " (first: " + where + ")" : "") << std::endl;
    if (iref != nref || diffs) problems++;
    totalValues += values;
    totalDiffs += diffs;
  }
  for (auto& f : files)
    if (std::find(refNames.begin(), refNames.end(), f.first) == refNames.end()) {
      std::cout << f.first << ": EXTRA (not in the reference)" << std::endl;
      problems++;
    }
  std::cout << "TOTAL values " << totalValues << " diffs " << totalDiffs
            << (problems ? " -- PROBLEMS " + std::to_string(problems) : " -- OK") << std::endl;
  return (int)std::min<long long>(problems, 1000000);
}
