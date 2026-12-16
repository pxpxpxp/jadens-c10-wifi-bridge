// Experimental 4x6 JADENS C10 TSPL driver for the ESP32 AirPrint stack.
// Host-validated only. Keep separate from the stable raw 9100 bridge.
#include "printer_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif
enum { TARGET_W=812, TARGET_H=1218, BYTES_W=(TARGET_W+7)/8, NATIVE_W=1200, NATIVE_H=1800, MAX_INPUT=5400, FIT_INSET=12 };
typedef struct {
    printer_io_t io;
    uint8_t *bitmap;
    int next_y, next_out, bytes_pp;
    int src_w, src_h, fit_w, fit_h, left, top;
    bool page_open;
} c10_job_t;

static void *c10_begin(const printer_driver_t *d, const printer_io_t *io, int dpi, int paper)
{
    (void)d;
    if (dpi!=300 || paper!=0 || !io || !io->write) return NULL;
    c10_job_t *j=calloc(1,sizeof(*j));
    if (!j) return NULL;
    j->io=*io;
    return j;
}

static int c10_page_begin(void *ctx, int w, int h, int bpp)
{
    c10_job_t *j=ctx;
    if (j->page_open || w < 1 || h < 1 || w > MAX_INPUT || h > MAX_INPUT || (bpp!=1 && bpp!=3)) return -1;
    const int safe_w=TARGET_W-2*FIT_INSET, safe_h=TARGET_H-2*FIT_INSET;
    j->src_w=w; j->src_h=h;
    if (w==NATIVE_W && h==NATIVE_H) {
        j->fit_w=TARGET_W; j->fit_h=TARGET_H;
    } else if (w*203 <= safe_w*300 && h*203 <= safe_h*300) {
        j->fit_w=(w*203+150)/300; j->fit_h=(h*203+150)/300;
    } else if (safe_w*h <= safe_h*w) {
        j->fit_w=safe_w; j->fit_h=(safe_w*h+w/2)/w;
    } else {
        j->fit_h=safe_h; j->fit_w=(safe_h*w+h/2)/h;
    }
    if (!j->fit_w) j->fit_w=1;
    if (!j->fit_h) j->fit_h=1;
    j->left=(TARGET_W-j->fit_w)/2;
    j->top=(TARGET_H-j->fit_h)/2;
    if (!j->bitmap) {
#ifdef ESP_PLATFORM
        j->bitmap=heap_caps_malloc(BYTES_W*TARGET_H,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
        j->bitmap=malloc(BYTES_W*TARGET_H);
#endif
    }
    if (!j->bitmap) return -1;
    memset(j->bitmap,0xff,BYTES_W*TARGET_H); // TSPL W-space: 1=white, 0=black; padding stays white.
    j->next_y=0; j->next_out=0; j->bytes_pp=bpp; j->page_open=true;
    return 0;
}

static int c10_line(void *ctx, int y, const uint8_t *px)
{
    c10_job_t *j=ctx;
    if (!j->page_open || y!=j->next_y || y>=j->src_h) return -1;
    j->next_y++;
    while (j->next_out<j->fit_h && ((2*j->next_out+1)*j->src_h)/(2*j->fit_h)==y) {
        uint8_t *out=j->bitmap+(j->top+j->next_out)*BYTES_W;
        if (px) for (int x=0; x<j->fit_w; x++) {
            int dx=j->left+x;
            int sx=((2*x+1)*j->src_w)/(2*j->fit_w)*j->bytes_pp;
            unsigned white=j->bytes_pp==1 ? px[sx] : (77u*px[sx]+150u*px[sx+1]+29u*px[sx+2])>>8;
            if (white<128) out[dx/8]&=(uint8_t)~(0x80u>>(dx&7));
        }
        j->next_out++;
    }
    return 0;
}

static int c10_page_end(void *ctx)
{
    c10_job_t *j=ctx;
    if (!j->page_open || j->next_y!=j->src_h || j->next_out!=j->fit_h) return -1;
    j->page_open=false;
    // Stage the entire page before sending print data. A truncated raster prints nothing.
    char head[128];
    int n=snprintf(head,sizeof(head),
        "SIZE 101.6 mm,152.4 mm\r\nGAP 3 mm,0 mm\r\nDIRECTION 1\r\nCLS\r\nBITMAP 0,0,%d,%d,1,",
        BYTES_W,TARGET_H);
    if (n<0 || (size_t)n>=sizeof(head) || j->io.write(j->io.ctx,(const uint8_t*)head,(size_t)n)<0) return -1;
    for (size_t at=0; at<BYTES_W*TARGET_H;) {
        size_t left=BYTES_W*TARGET_H-at, take=left>4096 ? 4096 : left;
        if (j->io.write(j->io.ctx,j->bitmap+at,take)<0) return -1;
        at+=take;
    }
    static const uint8_t trailer[]="\r\nPRINT 1,1\r\n";
    if (j->io.write(j->io.ctx,trailer,sizeof(trailer)-1)<0) return -1;
    return j->io.sync ? j->io.sync(j->io.ctx,"C10 label") : 0;
}

static int c10_end(void *ctx)
{
    c10_job_t *j=ctx;
    if (j) {free(j->bitmap); free(j);}
    return 0;
}

static const printer_paper_t paper[]={{"4x6","na_index-4x6_4x6in",10160,15240}};
const printer_driver_t jadens_c10_driver={
    .id="jadens-c10", .make_model="JADENS C10 (experimental)", .usb_mfg="Beeprt", .usb_mdl="BY-C10",
    .usb_vid=0x353d, .usb_pid=0x124d, .color=false, .scanner=false,
    .resolutions={300}, .nresolutions=1, .papers=paper, .npapers=1,
    .job_begin=c10_begin, .page_begin=c10_page_begin, .page_line=c10_line, .page_end=c10_page_end, .job_end=c10_end
};
