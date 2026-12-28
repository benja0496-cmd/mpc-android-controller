/* Dessin a la resolution du telephone. L'interface reste calculee en points de la NanoPi (480 de haut) ; ECH = points reels par point. */
static int DW=1800,DH=1080;static float ECH=2.25f;
#define DV(v) ((int)floorf((v)*ECH+.5f))
#define DC(v) (((v)+.5f)*ECH-.5f)
static int X8(int x){return x*W/800;}                          /* abscisse prevue pour 800 points de large */
static void rect(int x,int y,int w,int h,u32 c){
  int x0=clampi(DV(x),0,DW),x1=clampi(DV(x+w),0,DW),y0=clampi(DV(y),0,DH),y1=clampi(DV(y+h),0,DH);
  for(;y0<y1;y0++){u32*p=px+(size_t)y0*DW;for(int i=x0;i<x1;i++)p[i]=c;}
}
static void frame(int x,int y,int w,int h,int t,u32 c){rect(x,y,w,t,c);rect(x,y+h-t,w,t,c);rect(x,y,t,h,c);rect(x+w-t,y,t,h,c);}
static void mpt(int x,int y,u32 c,int a){                     /* melange un point reel, a de 0 a 255 */
  if(a<=0||x<0||y<0||x>=DW||y>=DH)return;u32*p=px+(size_t)y*DW+x;if(a>=255){*p=c;return;}
  u32 b=*p;*p=((b&0xff00ff)*(256-a)+(c&0xff00ff)*a>>8&0xff00ff)|((b&0xff00)*(256-a)+(c&0xff00)*a>>8&0xff00);
}
static void rondf(float cx,float cy,float r,float t,u32 c){    /* disque, ou anneau d'epaisseur t si t>0 */
  cx=DC(cx);cy=DC(cy);r=r*ECH+.5f*(ECH-1);t*=ECH;
  for(int y=(int)(cy-r-1);y<=cy+r+1;y++){float dy=y-cy,q=(r+1)*(r+1)-dy*dy;if(q<=0)continue;q=sqrtf(q);
    for(int x=(int)(cx-q);x<=cx+q;x++){float dx=x-cx,d2=dx*dx+dy*dy;
      if(t<=0&&r>1&&d2<(r-1)*(r-1)){mpt(x,y,c,255);continue;}
      if(t>0&&r-t>1&&d2<(r-t-1)*(r-t-1))continue;
      float d=sqrtf(d2),a=r-d+.5f;if(t>0){float b=d-(r-t)+.5f;if(b<a)a=b;}mpt(x,y,c,a>=1?255:(int)(a*255));}}
}
static void disc(int cx,int cy,int r,u32 c){rondf(cx,cy,r,0,c);}
static void trait(float x0,float y0,float x1,float y1,float e,u32 c){  /* trait a bouts ronds */
  x0=DC(x0);y0=DC(y0);x1=DC(x1);y1=DC(y1);float r=e*ECH/2,dx=x1-x0,dy=y1-y0,l=dx*dx+dy*dy;
  for(int y=(int)(fminf(y0,y1)-r-1);y<=fmaxf(y0,y1)+r+1;y++)for(int x=(int)(fminf(x0,x1)-r-1);x<=fmaxf(x0,x1)+r+1;x++){
    float t=l>0?((x-x0)*dx+(y-y0)*dy)/l:0;t=t<0?0:t>1?1:t;float ex=x-x0-t*dx,ey=y-y0-t*dy,a=r-sqrtf(ex*ex+ey*ey)+.5f;mpt(x,y,c,a>=1?255:(int)(a*255));}
}
static void poly(const float*P,int n,u32 c){                   /* polygone convexe lisse, points x,y en unites de l'interface */
  float Q[16],a0=0,X0=1e9f,X1=-1e9f,Y0=1e9f,Y1=-1e9f;
  for(int i=0;i<n;i++){float x=Q[2*i]=P[2*i]*ECH,y=Q[2*i+1]=P[2*i+1]*ECH;X0=fminf(X0,x);X1=fmaxf(X1,x);Y0=fminf(Y0,y);Y1=fmaxf(Y1,y);}
  for(int i=0;i<n;i++){int j=(i+1)%n;a0+=Q[2*i]*Q[2*j+1]-Q[2*j]*Q[2*i+1];}
  for(int y=(int)Y0-1;y<=Y1+1;y++)for(int x=(int)X0-1;x<=X1+1;x++){float a=1;
    for(int i=0;i<n;i++){int j=(i+1)%n;float ex=Q[2*j]-Q[2*i],ey=Q[2*j+1]-Q[2*i+1],l=sqrtf(ex*ex+ey*ey);if(l<.01f)continue;
      float d=(ex*(y+.5f-Q[2*i+1])-ey*(x+.5f-Q[2*i]))/l*(a0<0?-1:1)+.5f;if(d<a)a=d;}
    if(a>0)mpt(x,y,c,(int)(a*255));}
}
static void rrect(int x,int y,int w,int h,int r_,u32 c){       /* rectangle aux coins ronds */
  if(w<=0||h<=0)return;int x0=DV(x),y0=DV(y),x1=DV(x+w),y1=DV(y+h),r=DV(r_);
  if(r>(x1-x0)/2)r=(x1-x0)/2;if(r>(y1-y0)/2)r=(y1-y0)/2;
  for(int j=y0<0?0:y0;j<y1&&j<DH;j++){int k=j-y0<r?r-(j-y0):j>=y1-r?j-(y1-1-r):0,i=0;     /* k : ligne dans l'arrondi */
    if(k){float dy=k-.5f;for(;i<r;i++){float dx=r-i-.5f,a=r-sqrtf(dx*dx+dy*dy)+.5f;if(a>=1)break;int v=(int)(a*255);mpt(x0+i,j,c,v);mpt(x1-1-i,j,c,v);}}
    int a=clampi(x0+i,0,DW),b=clampi(x1-i,0,DW);u32*p=px+(size_t)j*DW;for(;a<b;a++)p[a]=c;}
}
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#include "police.h"
/* memes tailles que font.py : hauteur de ligne, taille du caractere */
typedef struct{int h,t;}Font;
static const Font FP={15,12},FT={17,14},FS={21,17},FM={29,24},FL={48,40};
static struct{u8*b;int w,h,x,y,ok;float adv;}gl_[5][256];static stbtt_fontinfo gl_f_;
static int gl_no(const Font*f){return f->t==12?0:f->t==14?1:f->t==17?2:f->t==24?3:4;}
static float gl_k(const Font*f){return stbtt_ScaleForMappingEmToPixels(&gl_f_,f->t*ECH);}
static void gl_vider(void){for(int i=0;i<5;i++)for(int j=0;j<256;j++){free(gl_[i][j].b);}memset(gl_,0,sizeof gl_);stbtt_InitFont(&gl_f_,police_ttf,0);}
static int gl_lire(const Font*f,int i){int n=gl_no(f);
  if(!gl_[n][i].ok){int cp=i<95?i+32:i-95+160,a,l;float k=gl_k(f);stbtt_GetCodepointHMetrics(&gl_f_,cp,&a,&l);gl_[n][i].adv=a*k;
    gl_[n][i].b=stbtt_GetCodepointBitmap(&gl_f_,k,k,cp,&gl_[n][i].w,&gl_[n][i].h,&gl_[n][i].x,&gl_[n][i].y);gl_[n][i].ok=1;}
  return n;
}
static int nextc(const char**s){
  int c=(u8)*(*s)++;
  if(c>=0xc0&&**s){int d=(u8)*(*s)++;c=((c&31)<<6)|(d&63);}
  if(c>=32&&c<127)return c-32;
  if(c>=160&&c<256)return c-160+95;
  return '?'-32;
}
static float textf(const Font*f,const char*s){float w=0;while(*s){int i=nextc(&s);w+=gl_[gl_lire(f,i)][i].adv;}return w;}    /* en points reels */
#include "langue.h"
static int textw(const Font*f,const char*s){return (int)ceilf(textf(f,tr(s))/ECH);}
static void texte_(const Font*f,float X,int y,const char*s,u32 c){
  int a,d,g;stbtt_GetFontVMetrics(&gl_f_,&a,&d,&g);int Y=(int)(y*ECH+a*gl_k(f)+.5f);
  while(*s){int i=nextc(&s),n=gl_lire(f,i);const u8*b=gl_[n][i].b;int w=gl_[n][i].w,h=gl_[n][i].h,x0=(int)(X+.5f)+gl_[n][i].x,y0=Y+gl_[n][i].y;
    if(b)for(int v=0;v<h;v++)for(int u=0;u<w;u++)if(b[v*w+u])mpt(x0+u,y0+v,c,b[v*w+u]);
    X+=gl_[n][i].adv;}
}
static void text(const Font*f,int x,int y,const char*s,u32 c){texte_(f,x*ECH,y,tr(s),c);}
static void ctext(const Font*f,int cx,int cy,const char*s,u32 c,int maxw){
  char b[120];snprintf(b,sizeof b,"%s",tr(s));
  while(maxw&&*b&&(int)ceilf(textf(f,b)/ECH)>maxw){int n=strlen(b)-1;while(n>0&&((u8)b[n]&0xc0)==0x80)n--;b[n]=0;}
  texte_(f,cx*ECH-textf(f,b)/2,cy-f->h/2,b,c);
}
static void image(const u32*s,int sw,int sh,int pas,int x0,int y0,int w,int h){      /* image agrandie, lissee ; position et taille en points reels */
  static short xi[8192];static u8 xf[8192];if(w>8192||sw<2||sh<2)return;
  for(int i=0;i<w;i++){float p=(i+.5f)*sw/w-.5f;if(p<0)p=0;if(p>sw-1.001f)p=sw-1.001f;xi[i]=(short)p;xf[i]=(u8)((p-(int)p)*255);}
  for(int j=0;j<h;j++){int Y=y0+j;if(Y<0||Y>=DH)continue;float q=(j+.5f)*sh/h-.5f;if(q<0)q=0;if(q>sh-1.001f)q=sh-1.001f;int yi=(int)q,fy=(int)((q-yi)*256);
    const u32*a=s+(size_t)yi*pas,*b=a+pas;u32*d=px+(size_t)Y*DW;
    for(int i=0;i<w;i++){int X=x0+i;if(X<0||X>=DW)continue;int k=xi[i],f=xf[i];u32 o=0;
      u32 A=a[k],B=a[k+1],C=b[k],D=b[k+1];
#define MX2(p,q,f) ((((p)&0xff00ff)*(256-(f))+((q)&0xff00ff)*(f)>>8&0xff00ff)|(((p)&0xff00)*(256-(f))+((q)&0xff00)*(f)>>8&0xff00))
      u32 u=MX2(A,B,f),v=MX2(C,D,f);o=MX2(u,v,fy);d[X]=o;}}
}
