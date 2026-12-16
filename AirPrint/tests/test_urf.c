#include "printer_driver.h"
#include "raster.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern const printer_driver_t jadens_c10_driver;
static int in(void *f,uint8_t *b,size_t n){size_t k=fread(b,1,n,f);return ferror(f)?-1:(int)k;}
static int out(void *f,const uint8_t *b,size_t n){return fwrite(b,1,n,f)==n?0:-1;}
static int begin(void *j,const raster_page_t *p){if(p->dpi!=300)return RASTER_ERR_UNSUPPORTED;return jadens_c10_driver.page_begin(j,p->width,p->height,p->bytes_pp);}
static int line(void *j,int y,const uint8_t *b){return jadens_c10_driver.page_line(j,y,b);}
static int end(void *j,const raster_page_t *p){(void)p;return jadens_c10_driver.page_end(j);}
int main(int count,char **argv){
 if(count!=3)return 2;
 FILE *f=fopen(argv[1],"rb"),*o=fopen(argv[2],"wb");assert(f&&o);
 const raster_cb_t callbacks={begin,line,end};printer_io_t io={.write=out,.ctx=o};
 void *j=jadens_c10_driver.job_begin(&jadens_c10_driver,&io,300,0);assert(j);
 int r=raster_decode(in,f,&callbacks,j);
 jadens_c10_driver.job_end(j);fclose(f);fclose(o);
 return r==1?0:1;
}
