// Compare every histogram and every other non-tree object (lists,
// directories) of two JAPAN output files.  Histograms must have identical
// bin contents, errors and entries.
//
//   root -l -b -q 'compare_objects.C("a/isu_sample_4.root", "b/isu_sample_4.root")'
//
// The run condition list (condition_<run>) records the command line and the
// time, so it differs between any two runs; differences of such objects are
// listed but not counted.  Returns the number of differing or missing
// histograms.
#include <TDirectory.h>
#include <TFile.h>
#include <TH1.h>
#include <TKey.h>
#include <TList.h>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

namespace {
struct Stats {
  long hists = 0, histSame = 0, histDiff = 0, other = 0, otherSame = 0, otherDiff = 0, missing = 0, extra = 0;
  int shown = 0;
};

bool SameD(double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); }

std::string ListText(TList* l) {
  std::string s;
  TIter it(l);
  while (TObject* o = it()) { s += o->ClassName(); s += ':'; s += o->GetName(); s += '|'; s += o->GetTitle(); s += '\n'; }
  return s;
}

bool IsData(const std::string& cn) { return cn == "TTree" || cn == "ROOT::RNTuple"; }

void Walk(TDirectory* a, TDirectory* b, const std::string& path, Stats& st, int maxShow) {
  std::map<std::string, TKey*> ka, kb;
  for (auto k : *a->GetListOfKeys()) { auto key = (TKey*)k; if (!IsData(key->GetClassName())) ka[key->GetName()] = key; }
  if (b) for (auto k : *b->GetListOfKeys()) { auto key = (TKey*)k; if (!IsData(key->GetClassName())) kb[key->GetName()] = key; }
  for (auto& [name, key] : ka) {
    std::string p = path + "/" + name;
    std::string cn = key->GetClassName();
    auto it = kb.find(name);
    if (it == kb.end()) {
      st.missing++;
      if (st.shown++ < maxShow) printf("  MISSING in the second file: %s (%s)\n", p.c_str(), cn.c_str());
      continue;
    }
    if (cn == "TDirectoryFile" || cn == "TDirectory") {
      Walk((TDirectory*)a->Get(name.c_str()), (TDirectory*)b->Get(name.c_str()), p, st, maxShow);
      continue;
    }
    TObject* oa = key->ReadObj();
    TObject* ob = it->second->ReadObj();
    if (oa->InheritsFrom(TH1::Class())) {
      st.hists++;
      auto ha = (TH1*)oa;
      auto hb = dynamic_cast<TH1*>(ob);
      bool same = hb && ha->GetNcells() == hb->GetNcells() && SameD(ha->GetEntries(), hb->GetEntries());
      if (same)
        for (int i = 0; i < ha->GetNcells(); i++)
          if (!SameD(ha->GetBinContent(i), hb->GetBinContent(i)) || !SameD(ha->GetBinError(i), hb->GetBinError(i))) { same = false; break; }
      if (same) st.histSame++;
      else {
        st.histDiff++;
        if (st.shown++ < maxShow) printf("  HISTOGRAM DIFFERS: %s (entries %g vs %g)\n", p.c_str(), ha->GetEntries(), hb ? hb->GetEntries() : -1.0);
      }
    } else {
      st.other++;
      std::string ta = oa->InheritsFrom(TList::Class()) ? ListText((TList*)oa) : std::string(oa->ClassName()) + oa->GetTitle();
      std::string tb = ob->InheritsFrom(TList::Class()) ? ListText((TList*)ob) : std::string(ob->ClassName()) + ob->GetTitle();
      if (ta == tb) st.otherSame++;
      else {
        st.otherDiff++;
        printf("  OBJECT DIFFERS: %s (%s)%s\n", p.c_str(), cn.c_str(),
               name.rfind("condition_", 0) == 0 ? " -- expected: it records the command line and time" : "");
      }
    }
    delete oa;
    delete ob;
  }
  for (auto& [name, key] : kb)
    if (!ka.count(name)) {
      st.extra++;
      if (st.shown++ < maxShow) printf("  only in the second file: %s/%s (%s)\n", path.c_str(), name.c_str(), key->GetClassName());
    }
}
}  // namespace

int compare_objects(const char* fileA, const char* fileB, int maxShow = 10) {
  TH1::AddDirectory(false);
  TFile A(fileA), B(fileB);
  if (A.IsZombie() || B.IsZombie()) { printf("cannot open the files\n"); return 1; }
  Stats st;
  Walk(&A, &B, "", st, maxShow);
  printf("Histograms: %ld compared, %ld identical, %ld differ\n", st.hists, st.histSame, st.histDiff);
  printf("Other objects: %ld compared, %ld identical, %ld differ\n", st.other, st.otherSame, st.otherDiff);
  printf("Missing from the second file: %ld; only in the second file: %ld\n", st.missing, st.extra);
  const long problems = st.histDiff + st.missing;
  printf("%s\n", problems ? "-- PROBLEMS" : "-- OK");
  return (int)problems;
}
