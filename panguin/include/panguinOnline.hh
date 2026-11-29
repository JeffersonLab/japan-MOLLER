///////////////////////////////////////////////////////////////////
//  Macro to help with online analysis
//    B. Moffit  Oct. 2003
#ifndef panguinOnline_h
#define panguinOnline_h 1

#include <TTree.h>
#include <TFile.h>
#ifdef QW_ENABLE_MAPFILE
#include <TMapFile.h>
class TMemFile;
#endif
// RNTuple support - only if available in ROOT version
#ifdef HAS_RNTUPLE_SUPPORT
#include "ROOT/RNTuple.hxx"
#include "ROOT/RNTupleReader.hxx"
#include "ROOT/RNTupleModel.hxx"
#endif
// RDataFrame support
#include "ROOT/RDataFrame.hxx"
#include <TGButton.h>
#include <TGFrame.h>
#include <TRootEmbeddedCanvas.h>
#include "TGLabel.h"
#include "TGString.h"
#include <RQ_OBJECT.h>
#include <TQObject.h>
#include <vector>
#include <map>
#include <set>
#include <deque>
#include <TString.h>
#include <TCut.h>
#include <TTimer.h>
#include "TH1.h"
#include "TH2.h"
#include "TH3.h"
#include "TAttLine.h"
#include "TAttFill.h"
#include "TAttMarker.h"
#include "panguinOnlineConfig.hh"

#define UPDATETIME 1000

class OnlineGUI {
  // Class that takes care of the GUI
  RQ_OBJECT("OnlineGUI")
private:
  TGMainFrame                      *fMain;
  TGHorizontalFrame                *fTopframe;
  TGVerticalFrame                  *vframe;
  TGRadioButton                    *fRadioPage[50];
  TGPictureButton                  *wile;
  TGTextButton                     *fNow; // current time
  TGTextButton                     *fLastUpdated; // plots last updated
  TGTextButton                     *fRootFileLastUpdated; // Root file last updated
  TRootEmbeddedCanvas              *fEcanvas;
  TGHorizontalFrame                *fBottomFrame;
  TGHorizontalFrame                *hframe;
  TGTextButton                     *fNext;
  TGTextButton                     *fPrev;
  TGTextButton                     *fExit;
  TGLabel                          *fRunNumber;
  TGTextButton                     *fPrint;
  TCanvas                          *fCanvas; // Present Embedded canvas
  OnlineConfig                     *fConfig;
  UInt_t                            current_page;
  TFile*                            fRootFile;
  TFile*                            fGoldenFile;
#ifdef QW_ENABLE_MAPFILE
  // When the configured rootfile is a TMapFile (shared-memory producer
  // file, conventionally named *.map or living under /dev/shm/), fRootFile
  // stays null and we read histograms from fMapFile instead.
  TMapFile*                         fMapFile;
  std::unique_ptr<TMemFile>         fRNTupleMemFile;
  Bool_t                            fIsMapFile;
#endif
  Bool_t                            doGolden;
  std::vector <TTree*>                   fRootTree;
  std::vector <Int_t>                    fTreeEntries;
#ifdef HAS_RNTUPLE_SUPPORT
  // RNTuple support
  std::vector <std::unique_ptr<ROOT::RNTupleReader>> fRootNTuple;
  std::vector <TString>                  fRootNTupleNames;
  std::vector <Int_t>                    fNTupleEntries;
#endif // HAS_RNTUPLE_SUPPORT
  // RDataFrame support for large datasets
  std::unique_ptr<ROOT::RDataFrame>      fDataFrame;
#ifdef HAS_RNTUPLE_SUPPORT
  std::vector < std::vector <TString> >       ntupleVars;
  // For each RNTuple: TTree-style variable names (channel, channel.leaf,
  // channel_value) mapped to RDataFrame expressions (field or field[i])
  std::vector < std::map <TString,TString> >  fNTupleAliases;
  // For each RNTuple: std::vector<double> fields (correlator matrices/vectors)
  std::vector < std::set <TString> >          fNTupleVectorFields;
  std::vector < ULong64_t >                   fNTupleNEntries;
  // For each RNTuple: RDataFrame reused by all plots, because opening one
  // deserializes the page list of every column
  std::vector < std::unique_ptr<ROOT::RDataFrame> > fNTupleDataFrames;
  // For each RNTuple: compiled Filter nodes, keyed by the translated cut
  std::vector < std::map <TString, ROOT::RDF::RNode> > fNTupleFilters;
  // For each RNTuple: the files holding it, read as one dataset (the main
  // file, then the segment files written by qwparity --rntuple-segment-seconds)
  std::vector < std::vector <std::string> >   fNTupleFiles;
  // For each RNTuple: the number of entries in all of its files
  std::vector < ULong64_t >                   fNTupleTotalEntries;
  // The completed segment files found by the last GetRootNTuple()
  std::vector <TString>                       fNTupleSegments;
#endif // HAS_RNTUPLE_SUPPORT
  std::vector < std::vector <TString> >       treeVars;
  std::vector < std::pair <TString,TString> > fileObjects;
  UInt_t                            runNumber;
  TTimer                           *timer;
  TTimer                           *timerNow; // used to update time
  Bool_t                            fUpdate;
  Bool_t                            fFileAlive;
  Bool_t                            fPrintOnly;
  TH1D                             *mytemp1d;
  TH2D                             *mytemp2d;
  TH3D                             *mytemp3d;
  TH1D                             *mytemp1d_golden;
  TH2D                             *mytemp2d_golden;
  TH3D                             *mytemp3d_golden;

  // Baseline snapshots for the per-plot "-delta" option.  Keyed by
  // page+object-name, each entry stores a rolling history of private clones
  // of the histogram as it was on the previous updates (oldest at front,
  // newest at back).  HistDraw() draws (current - snapshot from N updates
  // ago) to show what has been added over the last N refreshes.
  std::map<TString, std::deque<TH1*> > fPrevHist;

  int fVerbosity;

  // ROOT's default drawing attributes at start-up.  TTree::Draw uses the
  // TTree's attributes, which JAPAN TTrees get from that style; RNTuple
  // plots use these so they look the same (PrintPages changes gStyle).
  TAttLine                          fTreeLineAtt;
  TAttFill                          fTreeFillAtt;
  TAttMarker                        fTreeMarkerAtt;

public:
  OnlineGUI(OnlineConfig&, Bool_t,int);
  void CreateGUI(const TGWindow *p, UInt_t w, UInt_t h);
  virtual ~OnlineGUI();
  void DoDraw();
  void DrawPrev();
  void DrawNext();
  void DoRadio();
  void CheckPageButtons();
  // Specific Draw Methods
  Bool_t IsHistogram(TString);
  void GetFileObjects();
  void GetTreeVars();
  void GetRootTree();
#ifdef HAS_RNTUPLE_SUPPORT
  // RNTuple support methods
  void GetRootNTuple();
  void GetNTupleVars();
  UInt_t GetNTupleIndex(TString);
  void NTupleDraw(std::vector <TString>);
  // Translation of TTree-style draw expressions for RNTuples
  void BuildNTupleAliases();
  Bool_t ResolveNTupleName(UInt_t iNTuple, const TString& name, const TString& leaf, TString& expr);
  Bool_t TranslateNTupleExpression(UInt_t iNTuple, const TString& in, TString& out, TString& missing);
  UInt_t FindNTupleForExpression(TString expr, const TString& ntupleName);
  // Completed RNTuple segment files of the configured ROOT file
  // (<name>.rntNNNN.root next to <name>.root), in order
  std::vector<TString> FindNTupleSegments() const;
#endif // HAS_RNTUPLE_SUPPORT
  // Open the configured ROOT file as fRootFile; while it is not readable yet
  // (run in progress), open the first RNTuple segment file instead
  Bool_t OpenRootFileOrSegment();
#ifdef QW_ENABLE_MAPFILE
  Bool_t LoadRNTupleSnapshot();
#endif
  // RDataFrame support methods
  void InitializeDataFrame();
  void DataFrameDraw(std::vector <TString>);
  UInt_t GetTreeIndex(TString);
  UInt_t GetTreeIndexFromName(TString);
  void TreeDraw(std::vector <TString>);
  void HistDraw(std::vector <TString>);
  // Build the "what's new" histogram for the -delta option: returns a
  // private clone of (current - snapshot from nIter updates ago) and pushes
  // the current state onto the stored history for the given key.  Until
  // nIter snapshots have accumulated, the oldest available snapshot is used
  // as the baseline; on the very first call the full current histogram is
  // returned (no baseline to subtract yet).
  TH1* MakeDelta(TH1* current, const TString& key, Int_t nIter = 1);
  void MacroDraw(std::vector <TString>);
  void LoadDraw(std::vector <TString>);
  void LoadLib(std::vector <TString>);
  void DoDrawClear();
  void TimerUpdate();
  void UpdateCurrentTime();  // update current time
  void BadDraw(TString);
  void CheckRootFile();
  Int_t OpenRootFile();
#ifdef QW_ENABLE_MAPFILE
  // Returns kTRUE when path looks like a TMapFile (i.e., ends in .map
  // or lives under /dev/shm/).
  static Bool_t LooksLikeMapFile(const TString& path);
  // Fetch a histogram by name from whichever input is currently open.
  // For a TFile this calls gDirectory->Get(); for a TMapFile it calls
  // TMapFile::Get() which clones the object out of shared memory.
  TObject* GetObjectFromFile(const TString& name);
#endif
  void PrintToFile();
  void PrintPages();
  void MyCloseWindow();
  void CloseGUI();
  void SetVerbosity(int ver){fVerbosity=ver;}
  ClassDef(OnlineGUI,0);
};
#endif //panguinOnline_h
