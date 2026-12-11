// dump corrPat (24x64) of LCE fit files: label v[1536]
void dumpcp(const char* list, const char* out){
  FILE* o=fopen(out,"w"); std::ifstream in(list); std::string lab,f;
  while(in>>lab>>f){ TFile F(f.c_str()); TH2* h=(TH2*)F.Get("corrPat"); if(!h){printf("missing %s\n",f.c_str()); continue;}
    fprintf(o,"%s 0",lab.c_str()); for(int e=0;e<24;e++) for(int p=0;p<64;p++) fprintf(o," %.7g",h->GetBinContent(e+1,p+1)); fprintf(o,"\n"); }
  fclose(o);
}
