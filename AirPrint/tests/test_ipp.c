#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "airprint.h"
#include "printer_driver.h"
extern const printer_driver_t jadens_c10_driver;
static const char *out;
static FILE *job;
static int open_job(void *ctx) { job = fopen(out,"ab"); return job ? 0 : -1; }
static int write_job(void *ctx,const uint8_t *b,size_t n) { return fwrite(b,1,n,job)==n ? 0 : -1; }
static int sync_job(void *ctx,const char *reason) { return fflush(job); }
static void close_job(void *ctx,bool ok) { fclose(job); job=NULL; }
static void status(void *ctx,airprint_status_t *s) { s->connected=true; }
int main(int argc,char **argv)
{
    if (argc!=3) return 2;
    out=argv[2];
    static airprint_config_t cfg={ .name="JADENS C10 AirPrint Beta", .make_model="JADENS C10",
        .uuid="891d0680-ff2d-44bd-a027-000000000000", .driver=&jadens_c10_driver,
        .device_id="MFG:JADENS;MDL:C10;CMD:URF,PWG;CLS:PRINTER;",
        .get_status=status,.job_open=open_job,.job_write=write_job,.job_sync=sync_job,.job_close=close_job };
    cfg.port=atoi(argv[1]);
    if (airprint_start(&cfg)) return 1;
    for (;;) pause();
}
