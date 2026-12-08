void hd(const char* f, const char* o){ TFile* F=TFile::Open(f); FILE* fo=fopen(o,"w");
 for(int ie=0;ie<24;++ie) for(int ip=0;ip<64;++ip){ TH1* h=(TH1*)F->Get(Form("h_channel_%d_%d",ie,ip)); if(!h){fprintf(fo,"%d %d 0 0 0 0\n",ie,ip);continue;}
  int nb=h->GetNbinsX(); double lo=h->GetXaxis()->GetXmin(), hi=h->GetXaxis()->GetXmax(), m=0,n=0,e=0;
  for(int it=0;it<7;++it){ double s=0,s2=0,w=0; for(int b=1;b<=nb;++b){ double x=h->GetBinCenter(b),c=h->GetBinContent(b); if(it>0&&(x<0.5*m||x>2*m)) continue; s+=c*x; s2+=c*x*x; w+=c;} if(w<=0)break; m=s/w; n=w; e=sqrt(fabs(s2/w-m*m)/w);} 
  int bm=1; TH1* hc=(TH1*)h->Clone("hc"); hc->Rebin(5); bm=hc->GetMaximumBin(); double mp=hc->GetBinCenter(bm); delete hc;
  fprintf(fo,"%d %d %.0f %.5f %.5f %.4f\n",ie,ip,h->GetEntries(),m,e,mp);} fclose(fo);}
