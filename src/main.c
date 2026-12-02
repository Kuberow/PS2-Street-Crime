#include <tamtypes.h>
#include <kernel.h>
#include <sifrpc.h>
#include <stdio.h>
#include <math.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>

#define PI 3.14159265f
#define WORLD_LIMIT 38.0f

typedef struct { float x,y,z; } Vec3;
typedef struct { float x,y,z; u64 color; } ScreenVertex;

static GSGLOBAL *gs;
static Vec3 player = {0.0f,0.0f,4.0f};
static float heading = 0.0f;
static Vec3 car = {0.0f,0.0f,-5.0f};
static float carHeading = 0.0f, carSpeed = 0.0f;
static int driving = 0;
static int missionStarted = 0, missionDone = 0;
static int wanted = 0;
static u32 frameNo = 0;
static char padBuf[256] __attribute__((aligned(64)));
static struct padButtonStatus buttons;
static int padReady = 0;

static u64 rgb(int r,int g,int b) {
    return GS_SETREG_RGBAQ(r,g,b,0x80,0);
}
static float clampf(float v,float lo,float hi) { return v<lo?lo:(v>hi?hi:v); }
static float dist2(float x1,float z1,float x2,float z2) {
    float x=x1-x2,z=z1-z2; return x*x+z*z;
}
static void pad_init(void) {
    SifInitRpc(0);
    padInit(0);
    if(padPortOpen(0,0,padBuf)==0) return;
    for(int i=0;i<30;i++) {
        int s=padGetState(0,0);
        if(s==PAD_STATE_STABLE || s==PAD_STATE_FINDCTP1) break;
        for(volatile int wait=0; wait<50000; ++wait) { }
    }
    padReady=1;
}
static int pressed(u16 mask) { return padReady && ((buttons.btns & mask)==0); }

static Vec3 rotate_y(Vec3 p,float a) {
    Vec3 r;
    float c=cosf(a),s=sinf(a);
    r.x=p.x*c-p.z*s; r.y=p.y; r.z=p.x*s+p.z*c;
    return r;
}
static int project(Vec3 p, ScreenVertex *o, u64 color) {
    float dx=p.x-player.x, dz=p.z-player.z;
    float c=cosf(heading),s=sinf(heading);
    float cx=dx*c-dz*s, cz=dx*s+dz*c;
    float cy=p.y-1.25f;
    if(cz<0.45f || cz>90.0f) return 0;
    o->x=320.0f+(cx*235.0f/cz);
    o->y=220.0f-(cy*235.0f/cz)+(1.25f*235.0f/cz);
    o->z=clampf(100000.0f/cz,1.0f,0xFFFFFF);
    o->color=color;
    return (o->x>-200 && o->x<840 && o->y>-200 && o->y<680);
}
static void tri(Vec3 a,Vec3 b,Vec3 c,u64 color) {
    ScreenVertex p,q,r;
    if(!project(a,&p,color)||!project(b,&q,color)||!project(c,&r,color)) return;
    gsKit_prim_triangle_gouraud_3d(gs,p.x,p.y,(int)p.z,q.x,q.y,(int)q.z,r.x,r.y,(int)r.z,color,color,color);
}
static void quad(Vec3 a,Vec3 b,Vec3 c,Vec3 d,u64 color) {
    tri(a,b,c,color); tri(a,c,d,color);
}
static void box3d(Vec3 pos,float sx,float sy,float sz,u64 sides,u64 roof) {
    float x=pos.x,z=pos.z,y=pos.y;
    Vec3 p[8]={
        {x-sx/2,y,z-sz/2},{x+sx/2,y,z-sz/2},
        {x+sx/2,y,z+sz/2},{x-sx/2,y,z+sz/2},
        {x-sx/2,y+sy,z-sz/2},{x+sx/2,y+sy,z-sz/2},
        {x+sx/2,y+sy,z+sz/2},{x-sx/2,y+sy,z+sz/2}
    };
    quad(p[0],p[1],p[5],p[4],sides);
    quad(p[1],p[2],p[6],p[5],rgb(65,70,78));
    quad(p[2],p[3],p[7],p[6],sides);
    quad(p[3],p[0],p[4],p[7],rgb(85,89,96));
    quad(p[4],p[5],p[6],p[7],roof);
}
static void draw_city(void) {
    /* Asphalt grid, sidewalks and painted lane markings. */
    for(int z=-42;z<=42;z+=8) {
        quad((Vec3){-42,-0.05f,(float)z},(Vec3){42,-0.05f,(float)z},
             (Vec3){42,-0.05f,z+8},(Vec3){-42,-0.05f,z+8},rgb(48,52,57));
    }
    quad((Vec3){-3.5f,0.01f,-45},(Vec3){3.5f,0.01f,-45},(Vec3){3.5f,0.01f,45},(Vec3){-3.5f,0.01f,45},rgb(54,58,62));
    quad((Vec3){-0.09f,0.02f,-45},(Vec3){0.09f,0.02f,-45},(Vec3){0.09f,0.02f,45},(Vec3){-0.09f,0.02f,45},rgb(220,190,105));
    for(int side=-1;side<=1;side+=2) {
        float x=side*5.0f;
        quad((Vec3){x,0.03f,-44},(Vec3){x+side*2,0.03f,-44},(Vec3){x+side*2,0.03f,44},(Vec3){x,0.03f,44},rgb(105,103,96));
    }
    /* A compact, authored blockout district. */
    for(int z=-32;z<=32;z+=12) for(int side=-1;side<=1;side+=2) {
        float x=side*(11.0f+(float)((z+48)%3)*1.3f);
        float h=5.0f+(float)((z* z+side*17+200)%13);
        u64 wall=(z%2)?rgb(133,111,91):rgb(104,119,128);
        box3d((Vec3){x,0,(float)z},7.0f,h,8.0f,wall,rgb(75,77,79));
        /* bright shopfront bands give the street a readable scale */
        box3d((Vec3){x,0.02f,z+4.05f},5.5f,1.4f,0.12f,rgb(64,85,91),rgb(75,85,89));
    }
    for(int z=-28;z<=28;z+=14) {
        box3d((Vec3){-23,0,(float)z},8,9,8,rgb(91,105,116),rgb(77,81,87));
        box3d((Vec3){23,0,(float)z},8,12,8,rgb(123,94,77),rgb(77,81,87));
    }
}
static void draw_car(Vec3 p,float angle) {
    Vec3 body[8]={
        {-1.0f,0.35f,-2.0f},{1.0f,0.35f,-2.0f},{1.0f,0.35f,2.0f},{-1.0f,0.35f,2.0f},
        {-0.82f,1.05f,-0.95f},{0.82f,1.05f,-0.95f},{0.82f,1.05f,0.75f},{-0.82f,1.05f,0.75f}
    };
    for(int i=0;i<8;i++){ Vec3 r=rotate_y(body[i],angle); body[i].x=r.x+p.x; body[i].y+=p.y; body[i].z=r.z+p.z; }
    u64 red=rgb(157,43,39), glass=rgb(65,105,119), dark=rgb(30,32,34);
    quad(body[0],body[1],body[2],body[3],red);
    quad(body[0],body[1],body[5],body[4],red);
    quad(body[1],body[2],body[6],body[5],red);
    quad(body[2],body[3],body[7],body[6],rgb(122,35,34));
    quad(body[3],body[0],body[4],body[7],red);
    quad(body[4],body[5],body[6],body[7],glass);
    /* four chunky wheels */
    for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2) {
        Vec3 w={p.x+i*0.94f,0.25f,p.z+j*1.35f};
        Vec3 q=rotate_y(w,angle); q.x=p.x+(w.x-p.x)*cosf(angle)-(w.z-p.z)*sinf(angle); q.z=p.z+(w.x-p.x)*sinf(angle)+(w.z-p.z)*cosf(angle);
        box3d(q,0.32f,0.48f,0.62f,dark,dark);
    }
}
static void draw_player(void) {
    Vec3 p=player; p.y=0.0f;
    box3d((Vec3){p.x,0,p.z},0.58f,1.0f,0.42f,rgb(48,65,91),rgb(42,48,59));
    box3d((Vec3){p.x,1.0f,p.z},0.42f,0.42f,0.42f,rgb(176,132,100),rgb(176,132,100));
}
static void draw_hud(void) {
    gsKit_prim_sprite(gs,18,16,302,20,1,rgb(12,15,20));
    gsKit_prim_sprite(gs,20,18,20+(float)(wanted*18),22,1,rgb(210,55,43));
    gsKit_prim_sprite(gs,18,432,622,448,1,rgb(12,15,20));
    gsKit_prim_sprite(gs,22,436,driving?240:150,444,1,rgb(55,145,112));
    /* minimalist objective marker */
    if(!missionStarted) gsKit_prim_sprite(gs,304,70,336,74,1,rgb(238,192,76));
    else if(!missionDone) gsKit_prim_sprite(gs,304,70,336,74,1,rgb(238,192,76));
    else gsKit_prim_sprite(gs,304,70,336,74,1,rgb(75,200,125));
}
static void update_game(void) {
    padRead(0,0,&buttons);
    float turn=0,move=0;
    if(pressed(PAD_LEFT)) turn=-0.055f;
    if(pressed(PAD_RIGHT)) turn=0.055f;
    if(driving) {
        carHeading+=turn;
        if(pressed(PAD_UP)) carSpeed+=0.012f;
        if(pressed(PAD_DOWN)) carSpeed-=0.018f;
        carSpeed*=0.985f; carSpeed=clampf(carSpeed,-0.16f,0.34f);
        car.x+=sinf(carHeading)*carSpeed; car.z+=cosf(carHeading)*carSpeed;
        car.x=clampf(car.x,-3.0f,3.0f); car.z=clampf(car.z,-38.0f,38.0f);
        player.x=car.x; player.z=car.z;
        if(pressed(PAD_CIRCLE)) { driving=0; player.x+=1.5f; carSpeed=0; }
    } else {
        heading+=turn;
        if(pressed(PAD_UP)) move=0.16f;
        if(pressed(PAD_DOWN)) move=-0.12f;
        player.x+=sinf(heading)*move; player.z+=cosf(heading)*move;
        player.x=clampf(player.x,-4.0f,4.0f); player.z=clampf(player.z,-40.0f,40.0f);
        if(pressed(PAD_CROSS) && dist2(player.x,player.z,car.x,car.z)<16.0f) driving=1;
    }
    if(pressed(PAD_START)) { if(!missionStarted) missionStarted=1; }
    if(missionStarted && !missionDone && dist2(player.x,player.z,0,-30)<16.0f) { missionDone=1; wanted=1; }
    if(missionDone && (frameNo%600)==0) wanted=0;
    frameNo++;
}
int main(int argc,char *argv[]) {
    (void)argc;(void)argv;
    gs=gsKit_init_global();
    if(!gs) return 1;
    /* gsKit requires the GIF DMA channel to be initialized before
       submitting any drawing commands. Without this, the game boots to black. */
    gs->Mode=gsKit_check_rom();
    gs->Interlace=GS_INTERLACED;
    gs->DoubleBuffering=GS_SETTING_ON;
    gs->PrimAlphaEnable=GS_SETTING_ON;
    gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0,1,0,1,0), 0);
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_set_clamp(gs, GS_CMODE_REPEAT);
    gsKit_vram_clear(gs);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    pad_init();
    while(1) {
        update_game();
        gsKit_clear(gs,rgb(91,139,166));
        draw_city();
        draw_car(car,carHeading);
        if(!driving) draw_player();
        draw_hud();
        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
