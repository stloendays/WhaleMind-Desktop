#include "wm_core.h"
#include <stdarg.h>
/* WhaleMind quote checker: local only, C17. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#endif

enum { MAX_COLS=64, MAX_FIELD=4096, MAX_ROWS=1000 };
typedef struct { char v[MAX_COLS][MAX_FIELD+1]; size_t n; } Row;
typedef struct { char *name, *scope, *ccy, *tax; double kg, total; size_t row; int ok; const char *status; } Quote;
enum {NAME,SCOPE,CCY,TAX,KG,TOTAL,COLS};
static const char *headers[COLS][2]={
 {"Facility","机构"},{"Scope comparison ID","服务范围编号"},{"Currency","币种"},{"Tax treatment","税费口径"},
 {"Qualified net delivery (kg)","合格净交付量（kg）"},{"Total quote","报价总额"}
};
static char *copy(const char *s) {
 size_t n=strlen(s)+1; char *p=malloc(n); if(p)memcpy(p,s,n);return p;
}
static char *trim(char *p) {
 while(*p==' '||*p=='\t') ++p;
 size_t n=strlen(p);while(n&&(p[n-1]==' '||p[n-1]=='\t'))p[--n]=0;
 return p;
}
static int put(Row*r,size_t i,size_t *len,int c) {
 if(!c||*len>=MAX_FIELD)return 0;
 r->v[i][(*len)++]=(char)c;return 1;
}
static int csv(FILE *f, Row *r) {
 enum { START,PLAIN,QUOTED,CLOSED } state=START;
 size_t i=0,len=0; int c,seen=0;
 r->n=0;
 for(;;) {
  c=fgetc(f);
  if(c==EOF) {
   if(ferror(f)||state==QUOTED)return -1;
   if(!seen)return 0;
   break;
  }
  seen=1;
  if(state==QUOTED) {
   if(c=='"')state=CLOSED;else if(!put(r,i,&len,c))return -1;
  } else if(state==CLOSED&&c=='"') {
   if(!put(r,i,&len,c))return -1;
   state=QUOTED;
  } else if(c==','||c=='\r'||c=='\n') {
   if(c!=','){
    if(c=='\r'){int x=fgetc(f);if(x!='\n'&&x!=EOF)ungetc(x,f);}
    break;
   }
   r->v[i][len]=0;if(++i>=MAX_COLS)return -1;len=0;state=START;
  } else if(c=='"'&&state==START) {
   state=QUOTED;
  } else if(state==CLOSED||c=='"') {
   return -1;
  } else {
   if(!put(r,i,&len,c))return -1;
   state=PLAIN;
  }
 }
 r->v[i][len]=0;r->n=i+1;return 1;
}
static int valid_utf8(const unsigned char *p) {
 while(*p){
  unsigned c=*p++, lo=0x80, hi=0xBF, n;
  if(c<0x80)continue;
  if(c>=0xC2&&c<=0xDF)n=1;
  else if(c>=0xE0&&c<=0xEF){n=2;if(c==0xE0)lo=0xA0;if(c==0xED)hi=0x9F;}
  else if(c>=0xF0&&c<=0xF4){n=3;if(c==0xF0)lo=0x90;if(c==0xF4)hi=0x8F;}
  else return 0;
  if(*p<lo||*p>hi)return 0;
  ++p;
  for(unsigned i=1;i<n;i++,p++)if(*p<0x80||*p>0xBF)return 0;
 }
 return 1;
}
static int decimal(const char *s,double *value,double maximum) {
 const char *p=s; unsigned before=0,after=0;
 while(*p>='0'&&*p<='9'){p++;before++;}
 if(*p=='.'){p++;while(*p>='0'&&*p<='9'){p++;after++;}}
 if(*p||!before||after>6||before+after>15)return 0;
 errno=0; double x=strtod(s,NULL);
 if(errno||!isfinite(x)||x<=0||x>maximum)return 0;
 *value=x;return 1;
}
static int currency(const char*s) { if(strlen(s)!=3)return 0; for(unsigned i=0;i<3;i++)if(s[i]<'A'||s[i]>'Z')return 0;return 1; }
static int tax_basis(const char*s){return !strcmp(s,"含税")||!strcmp(s,"不含税")||!strcmp(s,"INCLUDED")||!strcmp(s,"EXCLUDED");}
static const char *normal_tax(const char*s){return (!strcmp(s,"含税")||!strcmp(s,"INCLUDED"))?"INCLUDED":"EXCLUDED";}
static int same(const Quote*a,const Quote*b){return !strcmp(a->scope,b->scope)&&!strcmp(a->ccy,b->ccy)&&!strcmp(normal_tax(a->tax),normal_tax(b->tax));}
static int by_price(const void *a,const void *b){
 const Quote *x=*(const Quote *const *)a,*y=*(const Quote *const *)b;
 double left=x->total*y->kg,right=y->total*x->kg;
 if(left<right)return -1;
 if(left>right)return 1;
 return x->row<y->row?-1:x->row>y->row;
}
static void write_text(wm_emit emit,void *context,const char *s){emit(context,s,strlen(s));}
static void write_format(wm_emit emit,void *context,const char *format,...){
 char data[256]; va_list ap;va_start(ap,format);
 int n=vsnprintf(data,sizeof data,format,ap);va_end(ap);
 if(n>0)emit(context,data,(size_t)n<sizeof data?(size_t)n:sizeof data-1);
}
static void safe_text(wm_emit emit,void *context,const char*s){for(;*s;s++){unsigned char c=(unsigned char)*s;if(c<32||c==127)c=' ';{char ch=(char)c;emit(context,&ch,1);}}}
int wm_compare_file(FILE*f,const char*target_text,wm_emit emit,void *context) {
 double target;
 if(!decimal(target_text,&target,1e8)){write_text(emit,context,"目标须为大于 0 的 kg 数值，最多 6 位小数。\n");return 2;}
 int a=fgetc(f),b=fgetc(f),c=fgetc(f);
 if(a!=239||b!=187||c!=191){ if(fseek(f,0,SEEK_SET)){write_text(emit,context,"文件不可定位。\n");return 3;} }
 Row *r=malloc(sizeof *r);
 Quote *q=calloc(MAX_ROWS,sizeof *q);
 Quote **rank=calloc(MAX_ROWS,sizeof *rank);
 size_t n=0,k=0;
 int ret=3,g,idx[COLS],inclusive_header=0;
 if(!r||!q||!rank){write_text(emit,context,"内存不足。\n");goto out;}
 if(csv(f,r)!=1){write_text(emit,context,"缺少有效 CSV 标题行。\n");goto out;}
 size_t width=r->n;
 for(int h=0;h<COLS;h++)idx[h]=-1;
 for(size_t i=0;i<width;i++){
  if(!valid_utf8((unsigned char *)r->v[i])){write_text(emit,context,"标题不是有效 UTF-8；请另存为 CSV UTF-8。\n");goto out;}
  char *v=trim(r->v[i]);
  for(int h=0;h<COLS;h++){
   int inc=h==TOTAL&&(!strcmp(v,"Tax-inclusive total")||!strcmp(v,"含税总额"));
   int alias=(h==SCOPE&&(!strcmp(v,"Service scope")||!strcmp(v,"服务范围")))||(h==KG&&!strcmp(v,"Accepted net delivery (kg)"));
   if(!inc&&!alias&&strcmp(v,headers[h][0])&&strcmp(v,headers[h][1]))continue;
   if(idx[h]!=-1){write_text(emit,context,"重复标题，无法判断口径。\n");goto out;}
   idx[h]=(int)i;if(inc)inclusive_header=1;
  }
 }
 int absent=0;
 for(int h=0;h<COLS;h++)if(idx[h]<0){write_format(emit,context,"缺少列：%s（%s）\n",headers[h][1],headers[h][0]);absent=1;}
 if(absent){write_text(emit,context,"官网下载表可原样保留；请另加缺失列后再比价。未报价不排名。\n");goto out;}
 for(size_t row=2;(g=csv(f,r))!=0;row++){
  if(g<0){write_format(emit,context,"第 %zu 条 CSV 记录格式错误或超出大小限制。\n",row);goto out;}
  if(r->n==1&&!r->v[0][0])continue;
  if(r->n!=width||n>=MAX_ROWS){write_format(emit,context,"第 %zu 条 CSV 记录的列数不一致，或机构数超过 %d。\n",row,MAX_ROWS);goto out;}
  for(size_t i=0;i<r->n;i++)if(!valid_utf8((unsigned char *)r->v[i])){write_format(emit,context,"第 %zu 条记录不是有效 UTF-8。\n",row);goto out;}
  char *v[COLS];for(int h=0;h<COLS;h++)v[h]=trim(r->v[idx[h]]);
  Quote *x=&q[n++];x->row=row;x->name=copy(v[NAME]);x->scope=copy(v[SCOPE]);x->ccy=copy(v[CCY]);x->tax=copy(v[TAX]);
  if(!x->name||!x->scope||!x->ccy||!x->tax){write_text(emit,context,"内存不足。\n");goto out;}
  if(!*x->name)x->status="缺少机构";
  else if(!*x->scope)x->status="缺少服务范围编号";
  else if(!currency(x->ccy)||!tax_basis(x->tax))x->status="币种或税费口径缺失／格式不符";
  else if(inclusive_header&&strcmp(normal_tax(x->tax),"INCLUDED"))x->status="含税报价列与不含税标记冲突";
  else if(!decimal(v[KG],&x->kg,1e8))x->status="合格净交付量缺失或无效";
  else if(!decimal(v[TOTAL],&x->total,1e12))x->status="报价总额缺失或无效";
  else if(x->kg<target)x->status="未达到目标合格净交付量";
  else{x->status="满足目标";x->ok=1;rank[k++]=x;}
 }
 write_format(emit,context,"WhaleMind | 目标合格净交付量 %.6g kg | %zu 条报价\n",target,n);
 for(size_t i=0;i<n;i++){
  Quote*x=&q[i];write_format(emit,context,"[%zu] ",x->row);safe_text(emit,context,x->name);write_format(emit,context,"：%s",x->status);
  if(x->kg>0&&x->total>0)write_format(emit,context,"；%.2f %s/kg（合格净量 %.6g kg）",x->total/x->kg,x->ccy,x->kg);
  write_text(emit,context,"\n");
 }
 if(k<2){write_text(emit,context,"不排名：不足两条满足目标且信息完整的报价。\n");ret=4;goto out;}
 for(size_t i=1;i<k;i++)if(!same(rank[0],rank[i])){
  write_text(emit,context,"不排名：满足目标的报价没有统一服务范围、币种和税费口径。\n");ret=4;goto out;
 }
 qsort(rank,k,sizeof *rank,by_price);
 write_format(emit,context,"可比报价（%s，%s；按每合格 kg 价格排序）：\n",rank[0]->ccy,normal_tax(rank[0]->tax));
 for(size_t i=0;i<k;i++){
  write_format(emit,context,"%zu. ",i+1);safe_text(emit,context,rank[i]->name);
  write_format(emit,context," | %.2f %s/kg | %.6g kg\n",rank[i]->total/rank[i]->kg,rank[i]->ccy,rank[i]->kg);
 }
 ret=0;
out:
 for(size_t i=0;i<n;i++){free(q[i].name);free(q[i].scope);free(q[i].ccy);free(q[i].tax);}
 free(q);free(r);free(rank);return ret;
}
#ifndef WM_NO_CLI
static void console_output(void *ctx,const char *s,size_t n){fwrite(s,1,n,(FILE*)ctx);}

#ifdef _WIN32
int wmain(int argc,wchar_t **argv) {
 SetConsoleOutputCP(CP_UTF8);
 char target[64];
 if(argc!=3){fputs("用法：whalemind.exe 报价表.csv 目标公斤数\n",stderr);return 2;}
 if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,argv[2],-1,target,sizeof target,NULL,NULL))return 2;
 FILE *f=_wfopen(argv[1],L"rb");
#else
int main(int argc,char **argv) {
 if(argc!=3){fputs("用法：whalemind 报价表.csv 目标公斤数\n",stderr);return 2;}
 const char *target=argv[2]; FILE *f=fopen(argv[1],"rb");
#endif
 if(!f){perror("打开报价表失败");return 3;}
 int rc=wm_compare_file(f,target,console_output,stdout);fclose(f);return rc;
}

#endif
