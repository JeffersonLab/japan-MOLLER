// Check that every value stored in the TTrees of a JAPAN output file is also
// stored, entry by entry, in the RNTuples of an RNTuple-mode output file of
// the same run.  Handles both RNTuple layouts (one Double_t field per value,
// or one std::array<double,N> field per channel with the element names in the
// field description).  Memory use is independent of the number of entries.
//
//   root -l -b -q 'compare_ttree_rntuple.C("ttree/isu_sample_4.root", "rntuple/isu_sample_4.root")'
//
// Prints one line per TTree: the matching RNTuple(s), entries, columns, and
// how many columns are identical (OK), differ (DIFF) or are missing (MISS);
// the TOTAL line counts the differing and missing values.  Returns the number
// of differing and missing columns.#include <ROOT/RNTupleReader.hxx>
#include <ROOT/RNTupleView.hxx>
#include <TBranch.h>
#include <TFile.h>
#include <TKey.h>
#include <TLeaf.h>
#include <TTree.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

bool Same(double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); }

uint64_t Mix(uint64_t x) {
  x ^= x >> 33; x *= 0xff51afd7ed558ccdULL; x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL; x ^= x >> 33;
  return x;
}
uint64_t Bits(double v) {
  if (std::isnan(v)) return 0x7ff8000000000000ULL;
  if (v == 0) return 0;
  uint64_t u; std::memcpy(&u, &v, 8); return u;
}

// One RNTuple field, expanded into named per-value columns
struct NtField {
  int nt;                                   // index of the RNTuple
  // Value of element j of this field at entry e
  std::function<double(Long64_t, size_t)> get;
  double Get(Long64_t e, size_t j) { return get(e, j); }
};

// Reader for a scalar field of type T
template <class T>
std::function<double(Long64_t, size_t)> ScalarGetter(ROOT::RNTupleReader& r, const std::string& name) {
  auto v = std::make_shared<ROOT::RNTupleView<T>>(r.GetView<T>(name));
  return [v](Long64_t e, size_t) { return static_cast<double>((*v)(e)); };
}

struct NtColumn { size_t field; size_t element; };

// One value slot of the TTree (leaf element, or one half of a split 64-bit sum)
struct TtColumn {
  std::string key;
  std::vector<std::string> alias;
  TLeaf* leaf;
  int kind;            // 0 plain element j, 1 low 32 bits, 2 high 32 bits, 3 variable-length leaf
  int j;
  int map = -1;        // index into the NtColumn table
  long values = 0, diffs = 0;
  std::string first;
};

}  // namespace

int compare_ttree_rntuple(const char* ttfile, const char* ntfile, int maxShow = 6) {
  TFile ft(ttfile), fn(ntfile);
  std::set<std::string> ntNames;
  for (auto k : *fn.GetListOfKeys())
    if (std::string(((TKey*)k)->GetClassName()) == "ROOT::RNTuple") ntNames.insert(((TKey*)k)->GetName());

  long gValues = 0, gMissing = 0, gDiff = 0, gMissCols = 0, gDiffCols = 0;
  std::set<std::string> covered;
  printf("%-15s %-24s %7s %7s %6s %11s | %6s %6s %6s %10s\n", "TTree", "RNTuple(s)", "TT ent", "NT ent", "cols", "values", "OK", "DIFF", "MISS", "miss vals");

  std::regex reSumSq("SumSq_([0-9]+)"), reRaw("Raw(Min|Max)_([0-9]+)");

  for (auto k : *ft.GetListOfKeys()) {
    auto key = (TKey*)k;
    if (std::string(key->GetClassName()) != "TTree") continue;
    const std::string tn = key->GetName();
    std::unique_ptr<TTree> t((TTree*)ft.Get(tn.c_str()));
    const Long64_t E = t->GetEntries();

    std::vector<std::string> cands = (tn == "pr") ? std::vector<std::string>{"pr_yield", "pr_asym"}
                                                  : std::vector<std::string>{tn, "burst_" + tn};
    // RNTuple with the tree's own name; older files split "pr" into pr_yield
    // and pr_asym, and doubled the burst_ prefix of data-handler RNTuples
    if (ntNames.count(tn)) cands = {tn};
    std::vector<std::string> nts;
    for (auto& c : cands) if (ntNames.count(c)) { nts.push_back(c); covered.insert(c); }

    // RNTuple side: readers and expanded column names
    std::vector<std::unique_ptr<ROOT::RNTupleReader>> readers;
    std::vector<NtField> fields;
    std::vector<NtColumn> ntcols;
    std::unordered_map<std::string, size_t> ntcolByName;
    std::string ntEntries;
    Long64_t NE = -1;
    for (size_t i = 0; i < nts.size(); i++) {
      readers.push_back(ROOT::RNTupleReader::Open(nts[i], ntfile));
      auto& r = readers.back();
      Long64_t ne = r->GetNEntries();
      ntEntries += (ntEntries.empty() ? "" : "/") + std::to_string(ne);
      NE = (NE < 0) ? ne : std::min(NE, ne);
      for (const auto& fd : r->GetDescriptor().GetTopLevelFields()) {
        std::string fname = fd.GetFieldName(), tname = fd.GetTypeName();
        NtField f; f.nt = (int)i;
        std::vector<std::string> names;
        if (tname.rfind("std::array<double,", 0) == 0) {
          size_t N = std::stoul(tname.substr(18, tname.size() - 19));
          auto buf = std::make_shared<std::vector<double>>(N);
          auto loaded = std::make_shared<Long64_t>(-1);
          auto view = std::make_shared<ROOT::RNTupleView<void>>(r->GetView(fname, buf->data(), tname));
          f.get = [buf, loaded, view](Long64_t e, size_t j) {
            if (*loaded != e) { (*view)(e); *loaded = e; }
            return (*buf)[j];
          };
          std::string d = fd.GetFieldDescription();
          std::vector<std::string> el;
          for (size_t p = 0; p <= d.size();) { size_t q = d.find(':', p); if (q == std::string::npos) q = d.size(); el.push_back(d.substr(p, q - p)); p = q + 1; }
          for (size_t j = 0; j < N; j++) {
            std::string en = j < el.size() ? el[j] : std::to_string(j);
            names.push_back(en == "value" ? fname : fname + "_" + en);
          }
        } else if (tname == "std::vector<double>") {
          // Matrix or vector: column name[j]; length taken from the first entry
          auto view = std::make_shared<ROOT::RNTupleView<std::vector<double>>>(r->GetView<std::vector<double>>(fname));
          f.get = [view](Long64_t e, size_t j) {
            const auto& v = (*view)(e);
            return j < v.size() ? v[j] : std::nan("");
          };
          size_t N = ne > 0 ? (*view)(0).size() : 0;
          for (size_t j = 0; j < N; j++) names.push_back(fname + "[" + std::to_string(j) + "]");
        } else {
          if (tname == "double" || tname == "Double_t") f.get = ScalarGetter<double>(*r, fname);
          else if (tname == "float") f.get = ScalarGetter<float>(*r, fname);
          else if (tname == "std::int32_t") f.get = ScalarGetter<std::int32_t>(*r, fname);
          else if (tname == "std::uint32_t") f.get = ScalarGetter<std::uint32_t>(*r, fname);
          else if (tname == "std::int64_t") f.get = ScalarGetter<std::int64_t>(*r, fname);
          else if (tname == "std::uint64_t") f.get = ScalarGetter<std::uint64_t>(*r, fname);
          else { printf("  UNSUPPORTED field type %s:%s %s\n", nts[i].c_str(), fname.c_str(), tname.c_str()); continue; }
          names.push_back(fname);
        }
        for (size_t j = 0; j < names.size(); j++) {
          ntcolByName.emplace(names[j], ntcols.size());
          ntcols.push_back({fields.size(), j});
        }
        fields.push_back(std::move(f));
      }
    }
    if (NE < 0) NE = 0;

    // TTree side: every leaf element, with the RNTuple column names it may have
    std::vector<TtColumn> cols;
    for (auto b : *t->GetListOfBranches()) {
      auto br = (TBranch*)b; std::string bn = br->GetName();
      int nl = br->GetListOfLeaves()->GetEntries();
      for (auto l : *br->GetListOfLeaves()) {
        auto lf = (TLeaf*)l; std::string ln = lf->GetName();
        std::string base = (nl == 1) ? bn : bn + "_" + ln;
        std::smatch m;
        if (lf->GetLeafCount()) {
          cols.push_back({base + "[]", {base}, lf, 3, 0});
        } else if (nl > 1 && std::regex_match(ln, m, reSumSq)) {
          cols.push_back({base + "(low32)", {bn + "_sumsq" + m[1].str() + "_low"}, lf, 1, 0});
          cols.push_back({base + "(high32)", {bn + "_sumsq" + m[1].str() + "_high"}, lf, 2, 0});
        } else {
          std::string nm = base;
          if (nl > 1 && std::regex_match(ln, m, reRaw)) nm = bn + (m[1] == "Min" ? "_min" : "_max") + m[2].str();
          int len = lf->GetLen() > 0 ? lf->GetLen() : 1;
          for (int j = 0; j < len; j++) {
            if (len > 1) cols.push_back({base + "[" + std::to_string(j) + "]", {nm + "_" + std::to_string(j), nm + std::to_string(j), nm + "[" + std::to_string(j) + "]"}, lf, 0, j});
            else cols.push_back({base, {nm, nm + "_hw_sum"}, lf, 0, 0});
          }
        }
      }
    }
    for (auto& c : cols) {
      // RNTuple field names drop the "|stat" branch prefix of the burst trees
      std::vector<std::string> aliases = c.alias;
      for (auto& a : c.alias) {
        auto p = a.find("|stat");
        if (p != std::string::npos) aliases.push_back(a.substr(0, p) + a.substr(p + 5));
      }
      for (auto& a : aliases) { auto it = ntcolByName.find(a); if (it != ntcolByName.end()) { c.map = (int)it->second; break; } }
    }

    // Entry-by-entry comparison
    const Long64_t nCompare = std::min(E, NE);
    // Order-independent fingerprint of every TTree value, for run-to-run comparison
    uint64_t treeHash = Mix((uint64_t)E + 0x51ed27);
    for (Long64_t e = 0; e < E; e++) {
      t->GetEntry(e);
      for (size_t ci = 0; ci < cols.size(); ci++) {
        auto& c = cols[ci];
        double tv;
        if (c.kind == 3) { c.values += c.leaf->GetLen(); continue; }   // never mapped here
        if (c.kind == 0) tv = c.leaf->GetValue(c.j);
        else { Long64_t s = c.leaf->GetValueLong64(); tv = (c.kind == 1) ? (double)(s & 0xffffffff) : (double)(s >> 32); }
        treeHash += Mix(Bits(tv) ^ Mix((uint64_t)ci * 0x9E3779B97F4A7C15ULL + (uint64_t)e));
        c.values++;
        if (c.map < 0 || e >= nCompare) continue;
        const auto& nc = ntcols[c.map];
        double nv = fields[nc.field].Get(e, nc.element);
        if (!Same(tv, nv)) {
          if (c.diffs++ == 0) c.first = Form("entry %lld: tree=%.17g rntuple=%.17g", e, tv, nv);
        }
      }
    }

    long ok = 0, diff = 0, miss = 0, values = 0, missValues = 0;
    std::vector<std::string> exDiff, exMiss;
    for (auto& c : cols) {
      values += c.values;
      bool tailMissing = (c.map >= 0 && E > nCompare);
      if (c.map < 0 || tailMissing) {
        miss++;
        missValues += (c.map < 0) ? c.values : (c.values * (E - nCompare)) / std::max<Long64_t>(E, 1);
        if ((int)exMiss.size() < maxShow) exMiss.push_back(c.key + Form(" (%ld values)", c.values));
      } else if (c.diffs) {
        diff++;
        if ((int)exDiff.size() < maxShow) exDiff.push_back(c.key + Form(": %ld of %ld values differ; first at %s", c.diffs, c.values, c.first.c_str()));
      } else ok++;
    }
    gValues += values; gMissing += missValues; gMissCols += miss; gDiffCols += diff;
    for (auto& c : cols) gDiff += c.diffs;
    std::string ntl; for (auto& n : nts) ntl += (ntl.empty() ? "" : "+") + n;
    if (ntl.empty()) { ntl = "(none)"; ntEntries = "-"; }
    printf("%-15s %-24s %7lld %7s %6zu %11ld | %6ld %6ld %6ld %10ld\n", tn.c_str(), ntl.c_str(), E, ntEntries.c_str(), cols.size(), values, ok, diff, miss, missValues);
    for (auto& s : exDiff) printf("      DIFF  %s\n", s.c_str());
    for (auto& s : exMiss) printf("      MISS  %s\n", s.c_str());
    printf("HASH %s %016llx\n", tn.c_str(), (unsigned long long)treeHash);
  }
  printf("RNTuples without a TTree counterpart:");
  for (auto& n : ntNames) if (!covered.count(n)) printf(" %s", n.c_str());
  printf("\nTOTAL: %ld TTree values checked; %ld differing values in %ld columns; %ld values (%ld columns) not present in the RNTuples\n",
         gValues, gDiff, gDiffCols, gMissing, gMissCols);
  return (int)std::min<long>(gDiffCols + gMissCols, 1000000);
}
