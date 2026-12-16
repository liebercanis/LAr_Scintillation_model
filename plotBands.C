// Overlay the fitted light from each wavelength band, plus the total, for every
// dopant value in fit_distributions.root. One canvas per ppm, one pad per channel.
//
//   root -l plotBands.C
//   root -l 'plotBands.C("BTB_fit_plots/fit_distributions.root", 600, 4500)'
//
// digiMin, digiMax set the x range in digitizer samples (2 ns each).
// Legend numbers are integrals over the full waveform, not just the x range shown.
// Writes bands_by_ppm.pdf (one page per ppm) next to the input file.
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>
#include "TCanvas.h"
#include "TFile.h"
#include "TH1D.h"
#include "TKey.h"
#include "TLegend.h"
#include "TROOT.h"
#include "TStyle.h"
#include "TSystem.h"

void plotBands(TString fileName = "BTB_fit_plots/fit_distributions.root",
               double digiMin = 600, double digiMax = 4500)
{
  struct Curve
  {
    TString name, label;
    int color, style, width;
  };
  const std::vector<Curve> curves = {
      {"light_vs_digi", "Total", kBlack, 1, 3},
      {"light_vs_digi_128nm", "128 nm (Ar_{2}*)", kAzure + 1, 1, 2},
      {"light_vs_digi_149nm", "149 nm (ArXe*)", kOrange + 1, 1, 2},
      {"light_vs_digi_175nm", "175 nm (Xe_{2}*)", kRed + 1, 1, 2},
      {"light_vs_digi_vis_280_780nm", "280-780 nm (visible)", kGreen + 2, 2, 2},
      {"light_vs_digi_nir_780_900nm", "780-900 nm (Xe NIR)", kViolet + 1, 2, 2}};
  const std::vector<std::pair<TString, TString>> channels = {
      {"bare_10cm", "Top (10 cm, bare)"},
      {"bare_20cm", "Middle (20 cm, bare)"},
      {"bare_30cm", "Bottom (30 cm, bare)"},
      {"quartz_10cm", "Ch 8 (10 cm, quartz)"}};

  TFile *fin = TFile::Open(fileName, "READ");
  if (!fin || fin->IsZombie())
  {
    printf("cannot open %s\n", fileName.Data());
    return;
  }

  // Dopant values come from the directory names, e.g. ppm_0p01 -> 0.01
  std::vector<std::pair<double, TString>> dopants;
  TDirectory *first = fin->GetDirectory(channels[0].first);
  if (!first)
  {
    printf("no directory %s in %s\n", channels[0].first.Data(), fileName.Data());
    return;
  }
  for (TObject *obj : *first->GetListOfKeys())
  {
    TString tag = obj->GetName();
    if (!tag.BeginsWith("ppm_"))
      continue;
    TString val = tag(4, tag.Length());
    val.ReplaceAll("p", ".");
    dopants.push_back({val.Atof(), tag});
  }
  std::sort(dopants.begin(), dopants.end());
  if (dopants.empty())
  {
    printf("no ppm directories found\n");
    return;
  }

  gStyle->SetOptStat(0);
  gStyle->SetPaperSize(26, 18); // cm, same shape as the canvas
  TString pdf = gSystem->GetDirName(fileName) + "/bands_by_ppm.pdf";

  for (size_t i = 0; i < dopants.size(); ++i)
  {
    const TString &tag = dopants[i].second;
    TCanvas *can = new TCanvas("bands_" + tag, Form("%g ppm Xe", dopants[i].first), 1300, 900);
    can->Divide(2, 2);

    for (size_t c = 0; c < channels.size(); ++c)
    {
      TVirtualPad *pad = can->cd(c + 1);
      pad->SetLogy();
      pad->SetGrid();
      pad->SetLeftMargin(0.12);
      pad->SetRightMargin(0.03);

      TLegend *leg = new TLegend(0.60, 0.62, 0.96, 0.89);
      bool drawn = false;
      for (const Curve &cv : curves)
      {
        TString path = channels[c].first + "/" + tag + "/" + cv.name;
        TH1D *h = nullptr;
        fin->GetObject(path, h);
        if (!h)
        {
          printf("missing %s\n", path.Data());
          continue;
        }
        h->SetDirectory(nullptr); // keep it after the file is closed
        h->SetLineColor(cv.color);
        h->SetLineStyle(cv.style);
        h->SetLineWidth(cv.width);
        if (!drawn)
        {
          h->SetTitle(Form("%s, %g ppm Xe;digi time (2 ns samples);PDEs / bin",
                           channels[c].second.Data(), dopants[i].first));
          h->GetXaxis()->SetRangeUser(digiMin, digiMax);
          h->SetMinimum(1e-4); // same y range everywhere, so pads can be compared
          h->SetMaximum(20.);
        }
        h->Draw(drawn ? "hist same" : "hist");
        drawn = true;
        leg->AddEntry(h, Form("%s: %.1f PDE", cv.label.Data(), h->Integral(1, h->GetNbinsX())), "l");
      }
      leg->Draw();
    }
    can->Update();

    TString page = pdf;
    if (dopants.size() > 1 && i == 0)
      page += "(";
    if (dopants.size() > 1 && i + 1 == dopants.size())
      page += ")";
    printf("writing %s\n", page.Data());
    can->Print(page, Form("Title:%g ppm", dopants[i].first));
  }
  fin->Close();
}
