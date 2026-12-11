// fit_lce.C -- the actual LiteCaloEval tower-slope fit (mode 110) on a LiteCaloEval-format spectra file, for several lower edges.
//   det 0 = IHCal, 1 = OHCal; binwidth (production: OHCal 0.08, IHCal 0.05); fitmax (production: OHCal 2.5, IHCal 1.0)
// Output: <outdir>/lce_<tag>_<det>_<edge>.root (corrPat).
#include <litecaloeval/LiteCaloEval.h>
R__LOAD_LIBRARY(libLiteCaloEvalTowSlope.so)
void fit_lce(const char *in, const char *outdir, const char *tag, int det, double binwidth, double fitmax, const char *edges)
{
  gSystem->mkdir(outdir, true);
  std::istringstream es(edges); double e;
  while (es >> e)
  {
    std::string out = Form("%s/lce_%s_%s_%.2f_%.2f.root", outdir, tag, det ? "oh" : "ih", e, fitmax);
    LiteCaloEval h; h.CaloType(det ? LiteCaloEval::HCALOUT : LiteCaloEval::HCALIN); h.set_spectra_binWidth(binwidth);
    h.Get_Histos(in, out.c_str()); h.setFitMin(e); h.setFitMax(fitmax);
    h.FitRelativeShifts(&h, 110);
    std::cout << "done edge " << e << " -> " << out << std::endl;
  }
}
