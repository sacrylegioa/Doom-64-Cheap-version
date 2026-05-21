#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <stdlib.h>

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define MAX_ENEMIES 40
#define MAX_WALLS 48
#define NUM_LEVELS 3

typedef enum { ST_PLAYING, ST_LEVELCLEAR, ST_VICTORY, ST_GAMEOVER } GameState;

typedef struct { float x, z, w, l; } WallBox;   // center x,z ; size w,l

typedef struct {
    Vector3 pos, targetPos;
    float health, maxHealth, attackCooldown, idleTimer, animTime, hurtFlash;
    int alive, type, attacking;
} Enemy;

typedef struct {
    float size;
    WallBox walls[MAX_WALLS];
    int wallCount;
    int enemyType[MAX_ENEMIES];
    Vector3 enemySpawn[MAX_ENEMIES];
    int enemyCount;
    int floorTex, ceilTex, wallTex, pillarTex;
    Vector3 playerStart;
} Level;

typedef struct {
    Camera3D camera;
    Vector3 pos;
    float health;
    int ammo, maxAmmo, kills, totalKills;
    float shootCooldown, muzzleFlash, hurtFlash, weaponBob, fireAnim;
    int moving;
    Enemy enemies[MAX_ENEMIES];
    int enemyCount;
    int levelIndex;
    GameState state;
    float stateTimer;
} Player;

// ---- Assets ----
typedef struct {
    Texture2D flats[6];   // floor/ceiling options
    Texture2D walls[4];   // wall options
    Texture2D stbar;
} Assets;
static Assets G;
static Level LEVELS[NUM_LEVELS];

static Texture2D LoadTex(const char *path, int repeat) {
    Texture2D t = LoadTexture(path);
    if (repeat) SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static void LoadAssets(void) {
    G.flats[0] = LoadTex("assets/flat_FLOOR5_1.png",1);
    G.flats[1] = LoadTex("assets/flat_CEIL3_1.png",1);
    G.flats[2] = LoadTex("assets/flat_FLOOR1_1.png",1);
    G.flats[3] = LoadTex("assets/flat_FLAT1.png",1);
    G.flats[4] = LoadTex("assets/flat_RROCK01.png",1);
    G.flats[5] = LoadTex("assets/flat_FLAT5.png",1);
    G.walls[0] = LoadTex("assets/wall_BRICK1.png",1);
    G.walls[1] = LoadTex("assets/wall_MARBLE1.png",1);
    G.walls[2] = LoadTex("assets/wall_BROWN1.png",1);
    G.walls[3] = LoadTex("assets/wall_WALL00_1.png",1);

    G.stbar=LoadTex("assets/hud_STBAR.png",0);
}

// ---- Texture drawing via rlgl ----
static void TexQuad(Texture2D tex, Vector3 a,Vector3 b,Vector3 c,Vector3 d, float tile, Color t) {
    rlSetTexture(tex.id); rlBegin(RL_QUADS); rlColor4ub(t.r,t.g,t.b,t.a); rlNormal3f(0,1,0);
    rlTexCoord2f(0,0); rlVertex3f(a.x,a.y,a.z);
    rlTexCoord2f(0,tile); rlVertex3f(b.x,b.y,b.z);
    rlTexCoord2f(tile,tile); rlVertex3f(c.x,c.y,c.z);
    rlTexCoord2f(tile,0); rlVertex3f(d.x,d.y,d.z);
    rlEnd(); rlSetTexture(0);
}
static void TexBox(Texture2D tex, float cx,float cy,float cz, float w,float h,float l, float tile, Color t) {
    float wx=w/2,hy=h/2,lz=l/2,x=cx,y=cy,z=cz;
    rlSetTexture(tex.id); rlBegin(RL_QUADS); rlColor4ub(t.r,t.g,t.b,t.a);
    rlTexCoord2f(0,0);rlVertex3f(x-wx,y-hy,z+lz); rlTexCoord2f(tile,0);rlVertex3f(x+wx,y-hy,z+lz);
    rlTexCoord2f(tile,tile);rlVertex3f(x+wx,y+hy,z+lz); rlTexCoord2f(0,tile);rlVertex3f(x-wx,y+hy,z+lz);
    rlTexCoord2f(0,0);rlVertex3f(x+wx,y-hy,z-lz); rlTexCoord2f(tile,0);rlVertex3f(x-wx,y-hy,z-lz);
    rlTexCoord2f(tile,tile);rlVertex3f(x-wx,y+hy,z-lz); rlTexCoord2f(0,tile);rlVertex3f(x+wx,y+hy,z-lz);
    rlTexCoord2f(0,0);rlVertex3f(x-wx,y-hy,z-lz); rlTexCoord2f(tile,0);rlVertex3f(x-wx,y-hy,z+lz);
    rlTexCoord2f(tile,tile);rlVertex3f(x-wx,y+hy,z+lz); rlTexCoord2f(0,tile);rlVertex3f(x-wx,y+hy,z-lz);
    rlTexCoord2f(0,0);rlVertex3f(x+wx,y-hy,z+lz); rlTexCoord2f(tile,0);rlVertex3f(x+wx,y-hy,z-lz);
    rlTexCoord2f(tile,tile);rlVertex3f(x+wx,y+hy,z-lz); rlTexCoord2f(0,tile);rlVertex3f(x+wx,y+hy,z+lz);
    rlEnd(); rlSetTexture(0);
}

// ---- Level setup ----
static void AddWall(Level *L, float x, float z, float w, float l) {
    if (L->wallCount < MAX_WALLS) { L->walls[L->wallCount++] = (WallBox){x,z,w,l}; }
}
static void BuildLevels(void) {
    // Level 1: medium arena with cross walls
    Level *L = &LEVELS[0];
    *L = (Level){0};
    L->size = 36; L->floorTex=0; L->ceilTex=1; L->wallTex=0; L->pillarTex=1;
    L->playerStart=(Vector3){6,0.9f,6};
    AddWall(L,18,12,12,1.2f); AddWall(L,18,24,12,1.2f);
    AddWall(L,12,18,1.2f,8); AddWall(L,24,18,1.2f,8);
    int t0[]={0,3,0,2,1,0,3,2}; Vector3 s0[]={{10,0.9f,28},{28,0.9f,10},{28,0.9f,28},{18,0.9f,18},{6,0.9f,30},{30,0.9f,30},{14,0.9f,6},{22,0.9f,30}};
    L->enemyCount=8; for(int i=0;i<8;i++){L->enemyType[i]=t0[i];L->enemySpawn[i]=s0[i];}

    // Level 2: larger arena, more rooms
    L = &LEVELS[1];
    *L = (Level){0};
    L->size = 48; L->floorTex=2; L->ceilTex=3; L->wallTex=2; L->pillarTex=0;
    L->playerStart=(Vector3){6,0.9f,6};
    AddWall(L,16,16,1.2f,20); AddWall(L,32,32,1.2f,20);
    AddWall(L,24,10,16,1.2f); AddWall(L,24,38,16,1.2f);
    AddWall(L,40,16,12,1.2f);
    int t1[]={2,0,3,1,2,0,0,3,2,1,0,2};
    L->enemyCount=12; for(int i=0;i<12;i++){L->enemyType[i]=t1[i];
        L->enemySpawn[i]=(Vector3){8+(i*37)%38,0.9f,8+(i*53)%38};}

    // Level 3: huge arena, maze-like, many demons
    L = &LEVELS[2];
    *L = (Level){0};
    L->size = 60; L->floorTex=4; L->ceilTex=5; L->wallTex=1; L->pillarTex=2;
    L->playerStart=(Vector3){6,0.9f,6};
    AddWall(L,20,20,1.5f,28); AddWall(L,40,40,1.5f,28);
    AddWall(L,30,14,24,1.5f); AddWall(L,30,46,24,1.5f);
    AddWall(L,50,24,1.5f,20); AddWall(L,12,40,16,1.5f);
    int t2[]={2,0,1,3,2,0,1,0,2,3,1,0,2,0,1,3};
    L->enemyCount=16; for(int i=0;i<16;i++){L->enemyType[i]=t2[i];
        L->enemySpawn[i]=(Vector3){8+(i*43)%48,0.9f,8+(i*29)%48};}
}

static Level *CurLevel(Player *p){ return &LEVELS[p->levelIndex]; }

// ---- Collision ----
static int HitsWall(Level *L, float x, float z, float r) {
    if (x < r || x > L->size-r || z < r || z > L->size-r) return 1;
    for (int i=0;i<L->wallCount;i++){
        WallBox *w=&L->walls[i];
        if (x > w->x-w->w/2-r && x < w->x+w->w/2+r &&
            z > w->z-w->l/2-r && z < w->z+w->l/2+r) return 1;
    }
    return 0;
}

static void SpawnLevel(Player *p) {
    Level *L = CurLevel(p);
    p->camera.position = L->playerStart;
    p->camera.target = Vector3Add(L->playerStart,(Vector3){1,0,0});
    p->camera.up=(Vector3){0,1,0}; p->camera.fovy=80; p->camera.projection=CAMERA_PERSPECTIVE;
    p->pos=L->playerStart;
    p->enemyCount = L->enemyCount;
    for (int i=0;i<L->enemyCount;i++){
        Enemy *e=&p->enemies[i];
        e->pos=L->enemySpawn[i]; e->targetPos=e->pos;
        e->type=L->enemyType[i];
        e->health = (e->type==2)?70:(e->type==1)?60:40;
        e->maxHealth=e->health; e->alive=1;
        e->attackCooldown=1.0f; e->idleTimer=1+rand()%3;
        e->animTime=(rand()%100)/50.0f; e->attacking=0; e->hurtFlash=0;
    }
    p->kills=0;
}

static void InitGame(Player *p) {
    *p=(Player){0};
    p->health=100; p->ammo=200; p->maxAmmo=200;
    p->levelIndex=0; p->state=ST_PLAYING; p->totalKills=0;
    SpawnLevel(p);
}

// ---- Enemy ----
static Color Hurt(Color c, float hf){
    if(hf>0) return (Color){(unsigned char)((c.r+255)/2),(unsigned char)(c.g*0.4f),(unsigned char)(c.b*0.4f),255};
    return c;
}

static void UpdateEnemy(Enemy *e, Player *p, Level *L, float dt) {
    if (!e->alive) return;
    e->animTime+=dt; e->attackCooldown-=dt; e->idleTimer-=dt;
    if (e->hurtFlash>0) e->hurtFlash-=dt;

    Vector3 toP=Vector3Subtract(p->pos,e->pos); toP.y=0;
    float dist=Vector3Length(toP); if(dist<0.01f)dist=0.01f;
    Vector3 dir=Vector3Scale(toP,1.0f/dist);
    float speed=(e->type==2)?0.08f:(e->type==1)?0.05f:0.06f;

    float meleeRange = (e->type==2)?2.6f:2.2f;
    if (dist < 50.0f) {
        if (dist < meleeRange) {
            e->attacking=1;
            // attack: deal damage on cooldown
            if (e->attackCooldown<=0) {
                int dmg=(e->type==2)?14:(e->type==1)?10:8;
                p->health-=dmg; p->hurtFlash=0.4f;
                e->attackCooldown=1.0f;
                if (p->health<=0){p->health=0;p->state=ST_GAMEOVER;p->stateTimer=0;}
            }
            Vector3 right=Vector3CrossProduct(dir,(Vector3){0,1,0});
            float s=sinf(e->animTime*4.0f)*0.4f;
            dir=Vector3Normalize(Vector3Add(Vector3Scale(dir,0.4f),Vector3Scale(right,s)));
            speed*=0.4f;
        } else e->attacking=0;
        float nx=e->pos.x+dir.x*speed, nz=e->pos.z+dir.z*speed;
        if (!HitsWall(L,nx,e->pos.z,0.4f)) e->pos.x=nx;
        if (!HitsWall(L,e->pos.x,nz,0.4f)) e->pos.z=nz;
    } else {
        e->attacking=0;
        if (e->idleTimer<0){e->targetPos=(Vector3){2+rand()%((int)L->size-4),0.9f,2+rand()%((int)L->size-4)};e->idleTimer=2+rand()%4;}
        Vector3 toT=Vector3Subtract(e->targetPos,e->pos);toT.y=0;
        float td=Vector3Length(toT);
        if(td>0.5f){Vector3 d=Vector3Scale(toT,1.0f/td);
            float nx=e->pos.x+d.x*0.03f,nz=e->pos.z+d.z*0.03f;
            if(!HitsWall(L,nx,e->pos.z,0.4f))e->pos.x=nx;
            if(!HitsWall(L,e->pos.x,nz,0.4f))e->pos.z=nz;}
    }
    e->pos.y=(e->type==1)?1.5f+sinf(e->animTime*2.0f)*0.25f:0.9f;
}

// Low-poly demon models built from primitives. Drawn in local space
// (feet at y=0, facing +z) inside a translate+yaw matrix.
static void DrawImpPoly(Enemy *e){
    float hf=e->hurtFlash, t=e->animTime;
    Color skin=Hurt((Color){180,55,40,255},hf), dark=Hurt((Color){130,35,25,255},hf);
    float swing=sinf(t*6.0f)*0.25f, atk=e->attacking?0.4f:0.0f;
    // legs
    DrawCylinderEx((Vector3){-0.18f,0,0},(Vector3){-0.18f+swing*0.1f,0.7f,0},0.13f,0.11f,7,dark);
    DrawCylinderEx((Vector3){ 0.18f,0,0},(Vector3){ 0.18f-swing*0.1f,0.7f,0},0.13f,0.11f,7,dark);
    // torso
    DrawCylinderEx((Vector3){0,0.65f,0},(Vector3){0,1.25f,0},0.30f,0.24f,8,skin);
    // arms (forward when attacking)
    DrawCylinderEx((Vector3){-0.30f,1.15f,0},(Vector3){-0.34f,0.75f,0.2f+atk},0.09f,0.07f,6,skin);
    DrawCylinderEx((Vector3){ 0.30f,1.15f,0},(Vector3){ 0.34f,0.75f,0.2f+atk},0.09f,0.07f,6,skin);
    // claws
    DrawSphereEx((Vector3){-0.34f,0.75f,0.2f+atk},0.09f,5,6,dark);
    DrawSphereEx((Vector3){ 0.34f,0.75f,0.2f+atk},0.09f,5,6,dark);
    // head
    DrawSphereEx((Vector3){0,1.45f,0},0.26f,7,8,skin);
    // horns
    DrawCylinderEx((Vector3){-0.13f,1.62f,0},(Vector3){-0.22f,1.95f,-0.05f},0.06f,0.0f,5,dark);
    DrawCylinderEx((Vector3){ 0.13f,1.62f,0},(Vector3){ 0.22f,1.95f,-0.05f},0.06f,0.0f,5,dark);
    // eyes
    DrawSphereEx((Vector3){-0.1f,1.48f,0.2f},0.05f,4,5,(Color){255,230,40,255});
    DrawSphereEx((Vector3){ 0.1f,1.48f,0.2f},0.05f,4,5,(Color){255,230,40,255});
}
static void DrawCacoPoly(Enemy *e){
    float hf=e->hurtFlash, t=e->animTime;
    Color body=Hurt((Color){150,60,200,255},hf), dark=Hurt((Color){90,35,130,255},hf);
    // big floating sphere
    DrawSphereEx((Vector3){0,0.9f,0},0.6f,9,10,body);
    // spikes around
    for(int i=0;i<8;i++){float a=i*0.785f+t*0.5f;
        DrawCylinderEx((Vector3){cosf(a)*0.5f,0.9f+sinf(a)*0.3f,sinf(a)*0.5f*0},
            (Vector3){cosf(a)*0.85f,0.9f+sinf(a)*0.5f,0.0f},0.07f,0.0f,5,dark);}
    // big eye
    DrawSphereEx((Vector3){0,0.95f,0.5f},0.22f,7,8,(Color){240,240,240,255});
    DrawSphereEx((Vector3){0,0.95f,0.66f},0.1f,5,6,(Color){30,30,40,255});
    // mouth
    DrawCube((Vector3){0,0.55f,0.5f},0.4f,0.12f,0.1f,dark);
}
static void DrawPinkyPoly(Enemy *e){
    float hf=e->hurtFlash, t=e->animTime;
    Color body=Hurt((Color){200,110,110,255},hf), dark=Hurt((Color){150,75,75,255},hf);
    float gait=sinf(t*7.0f)*0.12f;
    // 4 legs
    DrawCylinderEx((Vector3){-0.3f,0,0.35f},(Vector3){-0.3f,0.5f+gait,0.35f},0.11f,0.1f,6,dark);
    DrawCylinderEx((Vector3){ 0.3f,0,0.35f},(Vector3){ 0.3f,0.5f-gait,0.35f},0.11f,0.1f,6,dark);
    DrawCylinderEx((Vector3){-0.3f,0,-0.35f},(Vector3){-0.3f,0.5f-gait,-0.35f},0.11f,0.1f,6,dark);
    DrawCylinderEx((Vector3){ 0.3f,0,-0.35f},(Vector3){ 0.3f,0.5f+gait,-0.35f},0.11f,0.1f,6,dark);
    // bulky body
    DrawSphereEx((Vector3){0,0.85f,0},0.5f,8,9,body);
    DrawCube((Vector3){0,0.8f,-0.1f},0.85f,0.6f,0.9f,body);
    // head with big jaw
    DrawSphereEx((Vector3){0,0.95f,0.55f},0.36f,8,9,body);
    float jaw=e->attacking?0.18f:0.06f;
    DrawCube((Vector3){0,0.78f-jaw,0.8f},0.5f,0.14f,0.35f,dark); // lower jaw
    DrawCube((Vector3){0,1.0f,0.8f},0.5f,0.12f,0.35f,dark);      // upper
    // teeth
    for(int i=0;i<5;i++){float x=(i-2)*0.1f;
        DrawCube((Vector3){x,0.9f,0.96f},0.05f,0.12f,0.05f,(Color){240,240,230,255});}
    // eyes
    DrawSphereEx((Vector3){-0.15f,1.05f,0.5f},0.06f,4,5,(Color){255,230,40,255});
    DrawSphereEx((Vector3){ 0.15f,1.05f,0.5f},0.06f,4,5,(Color){255,230,40,255});
}
static void DrawTrooperPoly(Enemy *e){
    float hf=e->hurtFlash, t=e->animTime;
    Color cloth=Hurt((Color){90,95,80,255},hf), skin=Hurt((Color){170,140,110,255},hf),
          metal=Hurt((Color){70,75,80,255},hf);
    float swing=sinf(t*5.0f)*0.2f;
    // legs
    DrawCylinderEx((Vector3){-0.13f,0,0},(Vector3){-0.13f,0.75f,swing*0.1f},0.1f,0.09f,6,cloth);
    DrawCylinderEx((Vector3){ 0.13f,0,0},(Vector3){ 0.13f,0.75f,-swing*0.1f},0.1f,0.09f,6,cloth);
    // torso
    DrawCube((Vector3){0,1.05f,0},0.42f,0.6f,0.26f,cloth);
    // arms holding rifle forward
    DrawCylinderEx((Vector3){-0.24f,1.2f,0},(Vector3){-0.18f,0.95f,0.35f},0.08f,0.07f,6,skin);
    DrawCylinderEx((Vector3){ 0.24f,1.2f,0},(Vector3){ 0.18f,0.95f,0.35f},0.08f,0.07f,6,skin);
    // rifle
    DrawCube((Vector3){0,0.95f,0.5f},0.1f,0.1f,0.5f,metal);
    // head + helmet
    DrawSphereEx((Vector3){0,1.5f,0},0.2f,7,8,skin);
    DrawCube((Vector3){0,1.62f,0},0.34f,0.16f,0.34f,metal);
    // eyes
    DrawSphereEx((Vector3){-0.07f,1.5f,0.17f},0.04f,4,4,(Color){255,80,40,255});
    DrawSphereEx((Vector3){ 0.07f,1.5f,0.17f},0.04f,4,4,(Color){255,80,40,255});
}
// Polygonal toxic barrel (decorative object)
static void DrawBarrel(float x, float z, float t){
    Color metal={70,90,55,255}, ring={50,65,40,255}, glow={120,200,70,255};
    DrawCylinderEx((Vector3){x,0,z},(Vector3){x,1.0f,z},0.32f,0.32f,10,metal);
    DrawCylinderEx((Vector3){x,0.25f,z},(Vector3){x,0.30f,z},0.34f,0.34f,10,ring);
    DrawCylinderEx((Vector3){x,0.70f,z},(Vector3){x,0.75f,z},0.34f,0.34f,10,ring);
    DrawCylinderEx((Vector3){x,1.0f,z},(Vector3){x,1.02f,z},0.30f,0.30f,10,
        (Color){(unsigned char)(glow.r*(0.7f+0.3f*sinf(t*3))),glow.g,glow.b,255});
}
static void DrawEnemyPoly(Player *p, Enemy *e) {
    if(!e->alive)return;
    float yaw=atan2f(p->pos.x-e->pos.x, p->pos.z-e->pos.z)*RAD2DEG;
    float baseY=(e->type==1)?e->pos.y-0.9f:0.0f; // caco floats via pos.y
    rlPushMatrix();
    rlTranslatef(e->pos.x, baseY, e->pos.z);
    rlRotatef(yaw,0,1,0);
    switch(e->type){
        case 0: DrawImpPoly(e); break;
        case 1: DrawCacoPoly(e); break;
        case 2: DrawPinkyPoly(e); break;
        default: DrawTrooperPoly(e); break;
    }
    rlPopMatrix();
}

// ---- Player update ----
static void UpdatePlayer(Player *p) {
    float dt=GetFrameTime();
    Level *L=CurLevel(p);

    if (p->hurtFlash>0) p->hurtFlash-=dt;
    if (p->muzzleFlash>0) p->muzzleFlash-=dt;
    if (p->fireAnim>0) p->fireAnim-=dt;

    if (p->state==ST_GAMEOVER){ if(IsKeyPressed(KEY_R)){InitGame(p);} return; }
    if (p->state==ST_VICTORY){ if(IsKeyPressed(KEY_R)){InitGame(p);} return; }
    if (p->state==ST_LEVELCLEAR){
        p->stateTimer+=dt;
        if (p->stateTimer>2.0f){
            p->levelIndex++;
            if (p->levelIndex>=NUM_LEVELS){p->state=ST_VICTORY;p->stateTimer=0;}
            else {p->health=fminf(100,p->health+30);p->ammo=p->maxAmmo;SpawnLevel(p);p->state=ST_PLAYING;}
        }
        return;
    }

    // Look (mouse)
    Vector2 md=GetMouseDelta();
    Vector3 f=Vector3Normalize(Vector3Subtract(p->camera.target,p->camera.position));
    Vector3 r=Vector3CrossProduct(f,p->camera.up);
    f=Vector3RotateByAxisAngle(f,p->camera.up,-md.x*0.004f);
    f=Vector3RotateByAxisAngle(f,r,-md.y*0.004f);
    if(fabsf(f.y)>0.95f)f.y=(f.y>0)?0.95f:-0.95f;
    f=Vector3Normalize(f);
    p->camera.target=Vector3Add(p->camera.position,f);

    // Move (with run on SHIFT)
    Vector3 fwd=f; fwd.y=0; fwd=Vector3Normalize(fwd);
    Vector3 right=Vector3CrossProduct(fwd,p->camera.up);
    float run=(IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT))?1.9f:1.0f;
    float spd=0.12f*run;
    Vector3 mv={0,0,0};
    if(IsKeyDown(KEY_W))mv=Vector3Add(mv,fwd);
    if(IsKeyDown(KEY_S))mv=Vector3Subtract(mv,fwd);
    if(IsKeyDown(KEY_D))mv=Vector3Add(mv,right);
    if(IsKeyDown(KEY_A))mv=Vector3Subtract(mv,right);
    p->moving=(Vector3Length(mv)>0.01f);
    if(p->moving){
        mv=Vector3Scale(Vector3Normalize(mv),spd);
        float nx=p->camera.position.x+mv.x, nz=p->camera.position.z+mv.z;
        if(!HitsWall(L,nx,p->camera.position.z,0.4f))p->camera.position.x=nx;
        if(!HitsWall(L,p->camera.position.x,nz,0.4f))p->camera.position.z=nz;
        p->weaponBob+=dt*(run>1.0f?16:10);
    }
    p->camera.position.y=0.9f;
    p->camera.target=Vector3Add(p->camera.position,f);
    p->pos=p->camera.position;

    // Shoot
    p->shootCooldown-=dt;
    if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&p->shootCooldown<=0&&p->ammo>0){
        Vector3 sd=f; int hit=-1; float bestDot=0.96f;
        for(int i=0;i<p->enemyCount;i++){
            if(!p->enemies[i].alive)continue;
            Vector3 te=Vector3Subtract(p->enemies[i].pos,p->camera.position);
            float d=Vector3Length(te); if(d<0.1f)continue;
            float dot=Vector3DotProduct(sd,Vector3Scale(te,1.0f/d));
            if(dot>bestDot&&d<70){bestDot=dot;hit=i;}
        }
        if(hit>=0){
            p->enemies[hit].health-=40; p->enemies[hit].hurtFlash=0.12f;
            if(p->enemies[hit].health<=0){p->enemies[hit].alive=0;p->kills++;p->totalKills++;}
        }
        p->muzzleFlash=0.06f; p->fireAnim=0.18f; p->ammo--; p->shootCooldown=0.14f;
    }

    for(int i=0;i<p->enemyCount;i++)UpdateEnemy(&p->enemies[i],p,L,dt);

    // Level clear?
    int alive=0; for(int i=0;i<p->enemyCount;i++) if(p->enemies[i].alive)alive++;
    if(alive==0&&p->state==ST_PLAYING){p->state=ST_LEVELCLEAR;p->stateTimer=0;}
}

// ---- World ----
static void DrawWorld(Player *p) {
    Level *L=CurLevel(p);
    float S=L->size;
    BeginMode3D(p->camera);
    float tile=S/4.0f;
    TexQuad(G.flats[L->floorTex],(Vector3){0,0,0},(Vector3){0,0,S},(Vector3){S,0,S},(Vector3){S,0,0},tile,WHITE);
    TexQuad(G.flats[L->ceilTex],(Vector3){0,3.2f,S},(Vector3){0,3.2f,0},(Vector3){S,3.2f,0},(Vector3){S,3.2f,S},tile,(Color){170,170,180,255});
    // Perimeter
    Color wt={210,210,220,255};
    TexBox(G.walls[L->wallTex],S/2,1.6f,0, S,3.2f,0.4f, S/4,wt);
    TexBox(G.walls[L->wallTex],S/2,1.6f,S, S,3.2f,0.4f, S/4,wt);
    TexBox(G.walls[L->wallTex],0,1.6f,S/2, 0.4f,3.2f,S, S/4,wt);
    TexBox(G.walls[L->wallTex],S,1.6f,S/2, 0.4f,3.2f,S, S/4,wt);
    // Internal walls
    for(int i=0;i<L->wallCount;i++){
        WallBox *w=&L->walls[i];
        TexBox(G.walls[L->pillarTex],w->x,1.6f,w->z, w->w,3.2f,w->l, (w->w>w->l?w->w:w->l)/4,WHITE);
    }
    // Decorative barrels (polygonal objects)
    float bt=GetTime();
    float bx[]={4,S-4,4,S-4,S/2,4,S-4,S/2};
    float bz[]={4,4,S-4,S-4,4,S/2,S/2,S-4};
    for(int i=0;i<8;i++) DrawBarrel(bx[i],bz[i],bt+i);

    // Enemies sorted back-to-front
    int order[MAX_ENEMIES]; for(int i=0;i<p->enemyCount;i++)order[i]=i;
    for(int i=0;i<p->enemyCount-1;i++)for(int j=i+1;j<p->enemyCount;j++){
        float di=Vector3DistanceSqr(p->enemies[order[i]].pos,p->camera.position);
        float dj=Vector3DistanceSqr(p->enemies[order[j]].pos,p->camera.position);
        if(dj>di){int t=order[i];order[i]=order[j];order[j]=t;}}
    for(int i=0;i<p->enemyCount;i++)DrawEnemyPoly(p,&p->enemies[order[i]]);
    EndMode3D();
}

// ---- Weapon: polygonal 3D pistol viewmodel (own camera pass) ----
static void DrawWeapon3D(Player *p) {
    Camera3D gc={0};
    gc.position=(Vector3){0,0,0}; gc.target=(Vector3){0,0,-1}; gc.up=(Vector3){0,1,0};
    gc.fovy=55; gc.projection=CAMERA_PERSPECTIVE;

    float bobX=sinf(p->weaponBob)*0.012f*(p->moving?1:0);
    float bobY=fabsf(cosf(p->weaponBob))*0.010f*(p->moving?1:0);
    float recoil=(p->fireAnim>0)?(p->fireAnim/0.18f):0.0f;

    float gx=0.16f+bobX, gy=-0.20f+bobY-recoil*0.03f, gz=-0.55f+recoil*0.06f;
    Color metal={60,62,68,255}, dark={38,40,46,255}, skin={170,138,108,255};

    BeginMode3D(gc);
    rlDisableDepthTest();
    // barrel (farthest)
    DrawCube((Vector3){gx,gy+0.02f,gz-0.18f},0.05f,0.05f,0.22f,dark);
    // slide/body
    DrawCube((Vector3){gx,gy+0.04f,gz},0.07f,0.09f,0.26f,metal);
    DrawCube((Vector3){gx,gy+0.10f,gz-0.02f},0.06f,0.04f,0.22f,dark);
    // grip
    DrawCube((Vector3){gx,gy-0.10f,gz+0.10f},0.07f,0.18f,0.10f,dark);
    // hand (nearest)
    DrawCube((Vector3){gx,gy-0.06f,gz+0.10f},0.10f,0.12f,0.13f,skin);
    DrawCube((Vector3){gx,gy+0.0f,gz+0.04f},0.11f,0.07f,0.10f,skin);
    // muzzle flash
    if(p->muzzleFlash>0){
        float s=0.06f+0.05f*(p->muzzleFlash/0.06f);
        DrawSphereEx((Vector3){gx,gy+0.02f,gz-0.30f},s,5,6,(Color){255,220,90,255});
        DrawSphereEx((Vector3){gx,gy+0.02f,gz-0.30f},s*0.6f,5,6,(Color){255,255,200,255});
    }
    rlEnableDepthTest();
    EndMode3D();
}

// ---- HUD ----
static void DrawHUD(Player *p) {
    int cx=SCREEN_WIDTH/2, cy=SCREEN_HEIGHT/2;

    // hurt overlay
    if(p->hurtFlash>0){
        DrawRectangle(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,(Color){180,0,0,(int)(120*p->hurtFlash)});
    }

    // crosshair
    DrawLine(cx-12,cy,cx+12,cy,(Color){220,40,40,220});
    DrawLine(cx,cy-12,cx,cy+12,(Color){220,40,40,220});

    // top banner with "Sacry regna"
    DrawRectangle(0,0,SCREEN_WIDTH,52,(Color){12,8,14,255});
    DrawLine(0,52,SCREEN_WIDTH,52,(Color){140,40,40,255});
    DrawText("DOOM 64",20,10,32,(Color){230,50,50,255});
    const char *banner="SACRY REGNA";
    int bw=MeasureText(banner,30);
    DrawText(banner,cx-bw/2,12,30,(Color){255,200,60,255});
    DrawText(TextFormat("LIVELLO %d/%d",p->levelIndex+1,NUM_LEVELS),SCREEN_WIDTH-230,16,22,(Color){200,200,210,255});

    // bottom STBAR texture stretched
    float bh=104;
    DrawTexturePro(G.stbar,(Rectangle){0,0,G.stbar.width,G.stbar.height},
        (Rectangle){0,SCREEN_HEIGHT-bh,SCREEN_WIDTH,bh},(Vector2){0,0},0,(Color){180,180,190,255});
    DrawRectangle(0,SCREEN_HEIGHT-bh,SCREEN_WIDTH,bh,(Color){15,10,18,140});
    DrawLine(0,SCREEN_HEIGHT-(int)bh,SCREEN_WIDTH,SCREEN_HEIGHT-(int)bh,(Color){140,40,40,255});

    Color hc=(p->health>60)?(Color){70,225,70,255}:(p->health>30)?(Color){255,210,60,255}:(Color){255,60,60,255};
    DrawText(TextFormat("HEALTH %d",(int)p->health),26,SCREEN_HEIGHT-86,26,hc);
    DrawRectangle(26,SCREEN_HEIGHT-50,240,24,(Color){35,30,42,220});
    DrawRectangle(28,SCREEN_HEIGHT-48,(int)(236*p->health/100.0f),20,hc);

    int alive=0;for(int i=0;i<p->enemyCount;i++)if(p->enemies[i].alive)alive++;
    DrawText(TextFormat("DEMONS %d/%d",alive,p->enemyCount),cx-120,SCREEN_HEIGHT-86,26,
        alive>6?(Color){220,60,60,255}:(Color){120,220,120,255});
    Color ac=(p->ammo>60)?(Color){255,210,70,255}:(Color){255,120,60,255};
    DrawText(TextFormat("AMMO %d/%d",p->ammo,p->maxAmmo),SCREEN_WIDTH-340,SCREEN_HEIGHT-86,26,ac);
    DrawText(TextFormat("KILLS %d",p->totalKills),SCREEN_WIDTH-340,SCREEN_HEIGHT-50,20,(Color){200,200,210,255});

    // State overlays
    if(p->state==ST_LEVELCLEAR){
        DrawRectangle(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,(Color){0,0,0,150});
        const char*m="LIVELLO COMPLETATO";int w=MeasureText(m,50);
        DrawText(m,cx-w/2,cy-40,50,(Color){90,230,90,255});
    } else if(p->state==ST_GAMEOVER){
        DrawRectangle(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,(Color){40,0,0,180});
        const char*m="SEI MORTO";int w=MeasureText(m,70);
        DrawText(m,cx-w/2,cy-60,70,(Color){230,40,40,255});
        const char*r="Premi R per ricominciare";int w2=MeasureText(r,26);
        DrawText(r,cx-w2/2,cy+30,26,(Color){220,220,220,255});
    } else if(p->state==ST_VICTORY){
        DrawRectangle(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,(Color){0,10,0,190});
        const char*m="HAI VINTO!";int w=MeasureText(m,80);
        DrawText(m,cx-w/2,cy-90,80,(Color){90,240,90,255});
        const char*s="SACRY REGNA";int w2=MeasureText(s,60);
        DrawText(s,cx-w2/2,cy+10,60,(Color){255,210,60,255});
        const char*k=TextFormat("Demoni uccisi: %d",p->totalKills);int w3=MeasureText(k,28);
        DrawText(k,cx-w3/2,cy+90,28,(Color){220,220,220,255});
        const char*r="Premi R per rigiocare";int w4=MeasureText(r,24);
        DrawText(r,cx-w4/2,cy+130,24,(Color){200,200,200,255});
    }
}

int main(void){
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(SCREEN_WIDTH,SCREEN_HEIGHT,"DOOM 64 - SACRY REGNA");
    SetTargetFPS(60);
    LoadAssets();
    BuildLevels();
    Player player; InitGame(&player);
    DisableCursor();
    while(!WindowShouldClose()){
        if(IsKeyPressed(KEY_ESCAPE))break;
        UpdatePlayer(&player);
        BeginDrawing();
        ClearBackground((Color){6,4,10,255});
        DrawWorld(&player);
        DrawWeapon3D(&player);
        DrawHUD(&player);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
