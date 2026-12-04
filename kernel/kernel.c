#include <stdint.h>
#include <stddef.h>

#define W 800
#define H 600
#define HEAP_SIZE 65536
#define MAX_FILES 4
#define TAU 628

static uint32_t *fb;
static uint32_t pitch, screen_w, screen_h, bpp;
static uint8_t heap[HEAP_SIZE] __attribute__((aligned(16)));
static size_t heap_used;
static volatile uint32_t frame;
static uint16_t *vga = (uint16_t *)0xB8000;

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1" : : "a"(v), "Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline void wait_io(void) { outb(0x80, 0); }

static void serial_init(void) {
    outb(0x3F9,0); outb(0x3FB,0x80); outb(0x3F8,3); outb(0x3F9,0);
    outb(0x3FB,3); outb(0x3FA,0xC7); outb(0x3FC,0x0B);
}
static void serial_put(char c) { for (int i=0;i<100000 && !(inb(0x3FD)&0x20);i++); outb(0x3F8,(uint8_t)c); }
static void log(const char *s) { while(*s) serial_put(*s++); }
static void *alloc(size_t n) {
    n=(n+15)&~(size_t)15;
    if (heap_used+n>HEAP_SIZE) return 0;
    void *p=&heap[heap_used]; heap_used+=n; return p;
}

static int str_eq(const char *a,const char *b) { while(*a&&*b&&*a==*b){a++;b++;} return *a==*b; }
typedef struct { const char *name; const char *data; size_t size; } file_t;
static file_t *files;
static const char readme[]="BLACK APPLE // tiny freestanding C demo\nA procedural monochrome scene with square-wave sound.\n";
static const char score[]="A4 C5 E5 G5 | E5 C5 A4 E4 | A4 C5 D5 E5 | G5 E5 C5 A4\n";
static void fs_init(void) {
    files=alloc(sizeof(file_t)*2);
    if(!files)return;
    files[0]=(file_t){"README.TXT",readme,sizeof(readme)-1};
    files[1]=(file_t){"SCORE.TXT",score,sizeof(score)-1};
}
static const file_t *fs_open(const char *name) {
    if(!files)return 0;
    for(int i=0;i<2;i++) if(str_eq(files[i].name,name))return &files[i];
    return 0;
}

static void pixel(int x,int y,uint32_t c) {
    if(fb && x>=0&&y>=0&&(uint32_t)x<screen_w&&(uint32_t)y<screen_h)
        *(uint32_t*)((uint8_t*)fb+(uint32_t)y*pitch+(uint32_t)x*(bpp/8))=c;
}
static void rect(int x,int y,int w,int h,uint32_t c) { for(int j=0;j<h;j++)for(int i=0;i<w;i++)pixel(x+i,y+j,c); }
static void line(int x0,int y0,int x1,int y1,uint32_t c) {
    int dx=x1>x0?x1-x0:x0-x1, sx=x0<x1?1:-1;
    int dy=y1>y0?y0-y1:y1-y0, sy=y0<y1?1:-1, err=dx+dy;
    for(;;){pixel(x0,y0,c);if(x0==x1&&y0==y1)break;int e=2*err;if(e>=dy){err+=dy;x0+=sx;}if(e<=dx){err+=dx;y0+=sy;}}
}
static void circle(int cx,int cy,int r,uint32_t c) {
    for(int y=-r;y<=r;y++) for(int x=-r;x<=r;x++) if(x*x+y*y<=r*r)pixel(cx+x,cy+y,c);
}
/* Compact 5x7 glyphs: digits and the handful of letters used in the HUD. */
static const uint8_t glyphs[18][5]={
 {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x62,0x51,0x49,0x49,0x46},{0x22,0x41,0x49,0x49,0x36},
 {0x18,0x14,0x12,0x7f,0x10},{0x2f,0x49,0x49,0x49,0x31},{0x3e,0x49,0x49,0x49,0x32},{0x01,0x71,0x09,0x05,0x03},
 {0x36,0x49,0x49,0x49,0x36},{0x26,0x49,0x49,0x49,0x3e},{0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},
 {0x7f,0x09,0x09,0x09,0x01},{0x7f,0x40,0x40,0x40,0x40},{0x7f,0x09,0x19,0x29,0x46},{0x3e,0x41,0x41,0x41,0x3e},
 {0x7f,0x09,0x19,0x29,0x46},{0x7f,0x08,0x08,0x08,0x7f}};
static void text(int x,int y,const char *s,uint32_t c) {
    while(*s){unsigned k=(unsigned char)*s++;int idx=-1;
        if(k>='0'&&k<='9')idx=(int)(k-'0');
        else if(k=='A')idx=10;else if(k=='B')idx=11;else if(k=='C')idx=12;else if(k=='D')idx=13;else if(k=='E')idx=14;else if(k=='F')idx=15;else if(k=='G')idx=16;else if(k=='H')idx=17;
        if(idx>=0)for(int col=0;col<5;col++)for(int row=0;row<7;row++)if(glyphs[idx][col]&(1u<<row))rect(x+col*2,y+row*2,2,2,c);
        x+=13;
    }
}
static int wave(int x) { x%=TAU;if(x<0)x+=TAU;return x<TAU/2?1:-1; }
static int abs_i(int x){return x<0?-x:x;}

/* The scene is a tiny procedural animation, not a copy of the original film. */
static void draw_scene(uint32_t t) {
    rect(0,0,(int)screen_w,(int)screen_h,0x000509);
    int cx=(int)screen_w/2, cy=(int)screen_h/2+20;
    /* slow film-grain stars */
    for(int i=0;i<70;i++){int x=(i*137+t*3)%((int)screen_w-20)+10;int y=(i*71+t/3)%((int)screen_h-80)+20;if((i+t/5)%3==0)pixel(x,y,0x536070);}
    /* moon / apple halo */
    for(int r=118;r>102;r-=3)circle(cx,cy-12,r,0x160d20);
    circle(cx,cy-12,96,0x7d183b);
    circle(cx,cy-12,82,0xb6224d);
    /* apple bite and leaf */
    circle(cx+83,cy-28,24,0x000509);
    line(cx-9,cy-102,cx+7,cy-124,0xeff3f7);line(cx+7,cy-124,cx+26,cy-117,0xeff3f7);
    /* dancing silhouette: bobbing head, torso, limbs swing on integer waves */
    int bob=wave((int)(t*9))*5, sway=wave((int)(t*7))*25;
    circle(cx+sway/3,cy-50+bob,13,0xf4f5f7);
    line(cx+sway/3,cy-36+bob,cx,cy+20+bob,0xf4f5f7);
    line(cx,cy-13+bob,cx-26-sway,cy+2+bob,0xf4f5f7);
    line(cx-26-sway,cy+2+bob,cx-39-sway,cy-10+bob,0xf4f5f7);
    line(cx,cy-13+bob,cx+25+sway,cy-31+bob,0xf4f5f7);
    line(cx+25+sway,cy-31+bob,cx+39+sway,cy-22+bob,0xf4f5f7);
    line(cx,cy+20+bob,cx-21+sway,cy+58,0xf4f5f7);
    line(cx-21+sway,cy+58,cx-43+sway,cy+58,0xf4f5f7);
    line(cx,cy+20+bob,cx+27-sway,cy+52,0xf4f5f7);
    line(cx+27-sway,cy+52,cx+45-sway,cy+46,0xf4f5f7);
    /* waveform ribbon and scanline motif */
    for(int x=30;x<(int)screen_w-30;x+=3){int y=(int)screen_h-82+wave((x*8+(int)t*11)%TAU)*12;pixel(x,y,0x7d183b);}
    for(int x=24;x<(int)screen_w-24;x+=24)rect(x,(int)screen_h-42,13,2,0x34404b);
    text(32,24,"BLACK APPLE",0xf4f5f7);
    text((int)screen_w-150,24,"FRAME",0xa9b6c4);
    char d[9];uint32_t n=t;for(int i=5;i>=0;i--){d[i]=(char)('0'+n%10);n/=10;}d[6]=0;text((int)screen_w-70,24,d,0xf4f5f7);
    text(32,(int)screen_h-65,"C FREESTANDING AUDIO VISUAL",0xa9b6c4);
}

typedef void (*task_fn)(void);
typedef struct { task_fn run; uint32_t wake; uint8_t ready; } task_t;
static task_t tasks[3];
static uint8_t cursor;
static void spawn(task_fn fn){for(int i=0;i<3;i++)if(!tasks[i].ready){tasks[i]=(task_t){fn,0,1};return;}}
static void yield_ticks(uint32_t n){tasks[cursor].wake=frame+n;}
static void scheduler_step(void){
    for(int k=0;k<3;k++){cursor=(uint8_t)((cursor+1)%3);if(tasks[cursor].ready&&(int32_t)(frame-tasks[cursor].wake)>=0){tasks[cursor].run();return;}}
}

static const uint16_t melody[]={440,523,659,784,659,523,440,330,440,523,587,659,784,659,523,440};
static uint32_t note_index;
static void speaker(uint16_t hz){
    if(!hz){outb(0x61,(uint8_t)(inb(0x61)&~3));return;}
    uint16_t div=(uint16_t)(1193182u/hz);outb(0x43,0xB6);outb(0x42,(uint8_t)div);outb(0x42,(uint8_t)(div>>8));outb(0x61,(uint8_t)(inb(0x61)|3));
}
static void task_music(void){speaker(melody[note_index++%16]);yield_ticks(9);}
static void task_art(void){draw_scene(frame);frame++;}
static void task_hud(void){if((frame%120)==0)log("BLACK APPLE: scheduler tick\r\n");yield_ticks(1);}

static uint32_t read_u32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int framebuffer_from_mb2(uint32_t magic,uint32_t addr){
    if(magic!=0x36d76289)return 0;
    const uint8_t *p=(const uint8_t*)(uintptr_t)(addr+8);uint32_t total=read_u32((const uint8_t*)(uintptr_t)addr);
    while((uint32_t)(p-(const uint8_t*)(uintptr_t)addr)<total){uint32_t type=read_u32(p),size=read_u32(p+4);if(!type)break;
        if(type==8){fb=(uint32_t*)(uintptr_t)read_u32(p+8);pitch=read_u32(p+16);screen_w=read_u32(p+20);screen_h=read_u32(p+24);bpp=p[28];return fb&&bpp==32;}
        p+=(size+7)&~7u;
    }return 0;
}
void kmain(uint32_t magic,uint32_t mbi){
    serial_init();log("\r\nBLACK APPLE // booting freestanding C\r\n");
    if(!framebuffer_from_mb2(magic,mbi)){log("No 32-bit framebuffer. Check GRUB mode.\r\n");for(;;)__asm__ volatile("hlt");}
    if(screen_w>W||screen_h>H){screen_w=W;screen_h=H;}
    fs_init();const file_t *f=fs_open("README.TXT");if(f&&f->size)log("RAMFS mounted: README.TXT, SCORE.TXT\r\n");
    spawn(task_art);spawn(task_music);spawn(task_hud);
    log("3 cooperative tasks online. Press Ctrl+C in emulator to exit.\r\n");
    for(;;){scheduler_step();for(volatile uint32_t d=0;d<650000;d++)__asm__ volatile("pause");}
}
