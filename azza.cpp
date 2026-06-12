#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <GL/glut.h>
#include <cstdlib>
#include <time.h>
#include <stdio.h>
#include <math.h>
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

// ============================================================
//  CONSTANTS
// ============================================================
const int WINDOW_WIDTH  = 800;
const int WINDOW_HEIGHT = 600;
const int NUM_LANES     = 5;
const float LANE_SPACING = 4.0f;
const int MAX_OBS       = 40;
const int MAX_HEARTS    = 3;

// ============================================================
//  ENUMS
// ============================================================
enum GameState   { STATE_MENU, STATE_CHAR_SELECT, STATE_PLAYING, STATE_GAMEOVER };
enum CharType    { CHAR_CAR, CHAR_DINO, CHAR_CAT };
enum PowerupType { PWR_NONE, PWR_SCORE_X2, PWR_SLOW_HALF, PWR_INVINCIBLE,
                   PWR_SHIELD_RECHARGE, PWR_SPEED_BOOST };

// ============================================================
//  GLOBALS
// ============================================================
GameState   gameState        = STATE_MENU;
CharType    currentCharacter = CHAR_CAR;

// --- Powerups ---
PowerupType activePowerup   = PWR_NONE;
bool        choosingPowerup = false;
float       powerupTimer    = 0.0f;
float       nextPowerupTime = 10.0f;

// --- Player ---
int   playerLane  = NUM_LANES / 2;
float playerX     = 0.0f;
float playerY     = 0.5f;
float playerZ     = 0.0f;
float playerSize  = 1.2f;

// --- Animation ---
float roadOffset  = 0.0f;
float animTime    = 0.0f;
float carBob      = 0.0f;
float legSwing    = 0.0f;

// --- Window ---
int currentWindowWidth  = WINDOW_WIDTH;
int currentWindowHeight = WINDOW_HEIGHT;

// --- Obstacles ---
struct Obstacle { int lane; float z; bool active; };
Obstacle obstacles[MAX_OBS];
float obstacleLength     = 2.5f;
float spawnInterval      = 1.0f;
float spawnTimer         = 0.0f;

// --- Hearts / Shields ---
struct HeartPickup { int lane; float z; bool active; };
HeartPickup heartPickup;
int   heartCount         = 0;
float nextHeartSpawnTime = 20.0f;
float lastShieldHitTime  = -100.0f;

// --- Timing / Score ---
int   lastTimeMs             = 0;
float elapsedTime            = 0.0f;
float lastScoreTime          = 0.0f;
float lastSpeedIncreaseTime  = 0.0f;
float lastSpawnIncreaseTime  = 0.0f;
int   score                  = 0;
float gameSpeed              = 10.0f;
float baseGameSpeed          = 10.0f;

// --- Mouse ---
bool  isDragging     = false;
int   lastMouseX     = 0;

// ============================================================
//  TEXT UTILS
// ============================================================
void drawString(void *font, const char *str, float x, float y) {
    glRasterPos2f(x, y);
    for (const char *c = str; *c; ++c)
        glutBitmapCharacter(font, *c);
}
int getStringWidth(void *font, const char *str) {
    int w = 0;
    for (const char *c = str; *c; ++c)
        w += glutBitmapWidth(font, *c);
    return w;
}
void drawStringCentered(void *font, const char *str, float cx, float y) {
    drawString(font, str, cx - getStringWidth(font, str) / 2.0f, y);
}

// ============================================================
//  LIGHTING SETUP
// ============================================================
void setupLighting() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);

    GLfloat amb0[]  = {0.20f, 0.20f, 0.22f, 1.0f};
    GLfloat diff0[] = {0.95f, 0.90f, 0.80f, 1.0f};
    GLfloat spec0[] = {1.00f, 1.00f, 0.90f, 1.0f};
    GLfloat pos0[]  = {4.0f, 14.0f, 10.0f, 1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT,  amb0);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  diff0);
    glLightfv(GL_LIGHT0, GL_SPECULAR, spec0);
    glLightfv(GL_LIGHT0, GL_POSITION, pos0);

    GLfloat amb1[]  = {0.05f, 0.05f, 0.12f, 1.0f};
    GLfloat diff1[] = {0.20f, 0.25f, 0.55f, 1.0f};
    GLfloat spec1[] = {0.10f, 0.10f, 0.30f, 1.0f};
    GLfloat pos1[]  = {-8.0f, 5.0f, -20.0f, 1.0f};
    glLightfv(GL_LIGHT1, GL_AMBIENT,  amb1);
    glLightfv(GL_LIGHT1, GL_DIFFUSE,  diff1);
    glLightfv(GL_LIGHT1, GL_SPECULAR, spec1);
    glLightfv(GL_LIGHT1, GL_POSITION, pos1);

    GLfloat globalAmb[] = {0.10f, 0.10f, 0.12f, 1.0f};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmb);
}

void setMaterial(float r, float g, float b,
                 float specR, float specG, float specB,
                 float shininess) {
    GLfloat diff[]  = {r,     g,     b,     1.0f};
    GLfloat spec[]  = {specR, specG, specB, 1.0f};
    GLfloat shin[]  = {shininess};
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE,   diff);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR,  spec);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SHININESS, shin);
    glColor4f(r, g, b, 1.0f);
}

// ============================================================
//  PROJECTION HELPERS
// ============================================================
void set3D() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, (double)WINDOW_WIDTH / (double)WINDOW_HEIGHT, 0.1, 500.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_DEPTH_TEST);
}

void begin2DOverlay() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_WIDTH, 0, WINDOW_HEIGHT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}
void end2DOverlay() {
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

// ============================================================
//  RESET / INIT
// ============================================================
void recalcPlayerX() {
    playerX = (playerLane - (NUM_LANES - 1) / 2.0f) * LANE_SPACING;
}
void resetObstacles() {
    for (int i = 0; i < MAX_OBS; ++i) obstacles[i].active = false;
}
void resetGame() {
    resetObstacles();
    playerLane = NUM_LANES / 2;
    recalcPlayerX();
    playerY = 0.5f; playerZ = 0.0f;
    lastShieldHitTime = -100.0f;
    heartPickup.active = false; heartPickup.lane = 0; heartPickup.z = -80.0f;
    heartCount = 0;  nextHeartSpawnTime = 20.0f;
    score = 0; elapsedTime = 0.0f;
    lastScoreTime = lastSpeedIncreaseTime = lastSpawnIncreaseTime = 0.0f;
    baseGameSpeed = 10.0f; gameSpeed = 10.0f;
    spawnInterval = 1.0f;  spawnTimer = 0.0f;
    roadOffset = animTime = carBob = legSwing = 0.0f;
    activePowerup = PWR_NONE; choosingPowerup = false;
    powerupTimer = 0.0f;    nextPowerupTime = 10.0f;
}

// ============================================================
//  SPAWN
// ============================================================
void spawnObstacle() {
    for (int i = 0; i < MAX_OBS; ++i) {
        if (!obstacles[i].active) {
            obstacles[i].active = true;
            obstacles[i].lane   = rand() % NUM_LANES;
            obstacles[i].z      = -80.0f;
            break;
        }
    }
}

// ============================================================
//  COLLISION
// ============================================================
bool checkCollision(const Obstacle &o) {
    if (!o.active || o.lane != playerLane) return false;
    float hp = playerSize * 0.5f, ho = obstacleLength * 0.5f;
    return (o.z >= playerZ - hp - ho && o.z <= playerZ + hp + ho);
}

// ============================================================
//  3D RUNWAY
// ============================================================
void drawRunway() {
    setMaterial(0.13f, 0.13f, 0.16f,  0.05f,0.05f,0.05f, 5.0f);
    glNormal3f(0,1,0);
    //the road
    glBegin(GL_QUADS);
    glVertex3f(-LANE_SPACING*3, 0.0f,  20.0f);
    glVertex3f( LANE_SPACING*3, 0.0f,  20.0f);
    glVertex3f( LANE_SPACING*3, 0.0f,-200.0f);
    glVertex3f(-LANE_SPACING*3, 0.0f,-200.0f);
    glEnd();
//stripe
    glDisable(GL_LIGHTING);
    float stripeSpacing = 6.0f;
    float stripeLength  = 3.0f;
    float offset = fmod(roadOffset, stripeSpacing);
    glLineWidth(2.0f);
//lx
    for (int i = 1; i < NUM_LANES; ++i) {
        float lx = (i - NUM_LANES / 2.0f) * LANE_SPACING;
        if (i % 2 == 0) glColor3f(0.6f, 0.6f, 0.7f);
        else             glColor3f(0.4f, 0.5f, 0.8f);
        //stripe 
        glBegin(GL_LINES);
        for (float z = 20.0f + offset; z > -200.0f; z -= stripeSpacing) {
            glVertex3f(lx, 0.02f, z);
            glVertex3f(lx, 0.02f, z - stripeLength);
        }
        glEnd();
    }
    glLineWidth(1.0f);
    glEnable(GL_LIGHTING);
//red barriear
    for (int side = -1; side <= 1; side += 2) {
        float bx = side * (LANE_SPACING * 3 + 0.3f);
        setMaterial(0.8f,0.1f,0.1f, 0.9f,0.5f,0.5f, 60.0f);
        glPushMatrix();
        glTranslatef(bx, 0.4f, -90.0f);
        glScalef(0.3f, 0.8f, 220.0f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
}

// ============================================================
//  SPIKE HELPER
// ============================================================
// دالة مساعدة لرسم شوكة واحدة بارزة من الكرة
// المعاملات: radius = نصف قطر الكرة الأم, spikeLen = طول الشوكة, spikeR = نصف قطر قاعدة الشوكة

void drawSpikeForward(float radius, float spikeLen, float spikeR) {
    glPushMatrix();
    glTranslatef(0,0,radius);// الانتقال إلى سطح الكرة (على المحور Z الموجب)
    glutSolidCone(spikeR, spikeLen, 12, 2);// رسم مخروط صلب (الشوكة) - 12 قطاع طولي، 2 طبقات
    glPopMatrix();// استعادة المصفوفة (العودة للمركز الأصلي)
}

// ============================================================
//  OBSTACLES (spiked mine)
// ============================================================
//(اللغم الشوكي)
void drawObstacle(const Obstacle &o) {
    // إذا كان العائق غير نشط، لا ترسمه
    if (!o.active) return;
    float x = (o.lane - (NUM_LANES-1)/2.0f) * LANE_SPACING;
    float y = 1.2f, radius = 1.0f, spikeLen = 0.8f , spikeR = 0.25f;

    glPushMatrix();
    glTranslatef(x, y, o.z);
// النبض: قيمة تتغير بين 0.5 و 1.0 حسب الوقت (تأثير وامض)
    float pulse = 0.5f + 0.5f*sinf(elapsedTime*6.0f);
    setMaterial(0.05f+0.1f*pulse, 0.0f, 0.0f,  1.0f,0.3f,0.3f, 80.0f);
    glutSolidSphere(radius, 20, 20);// رسم الكرة المركزية (20 قطاع، 20 حلقة)

    glDisable(GL_LIGHTING);
    glColor3f(0.4f, 0.0f, 0.0f);
    glutWireSphere(radius*1.02f, 12, 12);
    glEnable(GL_LIGHTING);

    setMaterial(0.9f+0.1f*pulse, 0.2f, 0.2f,  1.0f,0.6f,0.6f, 50.0f);
 // لامبدا (دالة داخلية) لرسم شوكة باتجاه معين
    auto spike = [&](float rx, float ry, float rz, float angle) {
        glPushMatrix();
        if (angle != 0) glRotatef(angle, rx, ry, rz);
        drawSpikeForward(radius, spikeLen, spikeR);
        glPopMatrix();
    };
    spike(0,1,0,   0);
    spike(0,1,0, 180);
    spike(1,0,0, -90);
    spike(1,0,0,  90);
    spike(0,1,0, -90);
    spike(0,1,0,  90);
        // 8 شوكات على خط الاستواء (حول المحور Y كل 45 درجة)
    for (int i=0;i<8;++i) { glPushMatrix(); glRotatef(i*45.0f,0,1,0); drawSpikeForward(radius,spikeLen,spikeR); glPopMatrix(); }
        // شوكات مائلة بزاوية 25 درجة لأعلى وأسفل (6 لكل طبقة)
    for (int i=0;i<6;++i) {
        float a=i*60.0f;
        glPushMatrix(); glRotatef( 25,1,0,0); glRotatef(a,0,1,0); drawSpikeForward(radius,spikeLen,spikeR); glPopMatrix();
        glPushMatrix(); glRotatef(-25,1,0,0); glRotatef(a,0,1,0); drawSpikeForward(radius,spikeLen,spikeR); glPopMatrix();
    }
    glPopMatrix();
}
//داله رسم العوائق
void drawObstacles3D() {
    for (int i=0;i<MAX_OBS;++i) drawObstacle(obstacles[i]);
}

// ============================================================
//  SHIELD PICKUP (3D spinning shield)
// ============================================================
// دالة رسم درع القوة (الإسكود)
void drawShieldPickup3D(float x, float z) {
    glPushMatrix();
        // حركة صعود وهبوط (bobbing) 
    float bob = sinf(elapsedTime*4.0f)*0.25f;
    glTranslatef(x, 1.3f+bob, z);
    glRotatef(180, 1,0,0);
    float rot = fmodf(elapsedTime*60.0f, 360.0f);
    glRotatef(rot, 0,1,0);
    glRotatef(-20, 1,0,0);
    glScalef(1.6f,1.6f,1.6f);

    glDisable(GL_LIGHTING);
    glBegin(GL_POLYGON);
    glColor3f(0.15f,0.50f,1.0f);
    glVertex3f( 0.0f, 0.60f,0); glVertex3f( 0.45f, 0.20f,0);
    glVertex3f( 0.32f,-0.45f,0); glVertex3f(-0.32f,-0.45f,0);
    glVertex3f(-0.45f, 0.20f,0);
    glEnd();

    glBegin(GL_POLYGON);
    glColor3f(0.40f,0.75f,1.0f);
    glVertex3f( 0.0f, 0.50f,0.001f); glVertex3f( 0.30f, 0.15f,0.001f);
    glVertex3f( 0.20f,-0.30f,0.001f); glVertex3f(-0.20f,-0.30f,0.001f);
    glVertex3f(-0.30f, 0.15f,0.001f);
    glEnd();

    glLineWidth(6);
    glBegin(GL_LINE_LOOP);
    glColor3f(0.85f,0.85f,0.90f);
    glVertex3f( 0.0f, 0.60f,0); glVertex3f( 0.45f, 0.20f,0);
    glVertex3f( 0.32f,-0.45f,0); glVertex3f(-0.32f,-0.45f,0);
    glVertex3f(-0.45f, 0.20f,0);
    glEnd();
    glLineWidth(1);
    glEnable(GL_LIGHTING);
    glPopMatrix();
}

// ============================================================
//  CHARACTERS
// ============================================================
//عجلة العربية
void drawCarWheel() {
    glPushMatrix();
    glRotatef(90,0,1,0);
    setMaterial(0.08f,0.08f,0.08f, 0.5f,0.5f,0.5f, 30.0f);
    glutSolidTorus(0.10f,0.25f,12,16);
    glPopMatrix();
}
//العربيه بالكامل 
void drawCarBackModel() {
    glPushMatrix();
    glTranslatef(0,carBob,0);
    setMaterial(0.9f,0.05f,0.05f, 1.0f,0.6f,0.6f, 80.0f);
    glPushMatrix(); glScalef(1.8f,0.7f,3.0f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.85f,0.85f,0.92f, 1.0f,1.0f,1.0f, 100.0f);
    glPushMatrix(); glTranslatef(0,0.6f,-0.4f); glScalef(1.2f,0.6f,1.2f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.8f,0.02f,0.02f, 0.8f,0.4f,0.4f, 60.0f);
    glPushMatrix(); glTranslatef(0,0.25f,1.1f); glScalef(1.4f,0.4f,0.8f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.18f,0.18f,0.18f, 0.8f,0.8f,0.8f, 90.0f);
    glPushMatrix(); glTranslatef(0,-0.1f,1.6f); glScalef(1.2f,0.2f,0.3f); glutSolidCube(1.0f); glPopMatrix();
    glDisable(GL_LIGHTING);
    glColor3f(1.0f,1.0f,0.4f);
    glPushMatrix(); glTranslatef(-0.5f,0.1f,-1.52f); glScalef(0.3f,0.18f,0.05f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.5f,0.1f,-1.52f); glScalef(0.3f,0.18f,0.05f); glutSolidCube(1.0f); glPopMatrix();
    glEnable(GL_LIGHTING);
    glPushMatrix(); glTranslatef(-0.9f,-0.55f,-1.0f); drawCarWheel(); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.9f,-0.55f,-1.0f); drawCarWheel(); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.9f,-0.55f, 1.0f); drawCarWheel(); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.9f,-0.55f, 1.0f); drawCarWheel(); glPopMatrix();
    glPopMatrix();
}
//الديناصور
void drawDinoBackModel() {
    setMaterial(0.2f,0.65f,0.2f, 0.3f,0.8f,0.3f, 40.0f);
    glPushMatrix(); glScalef(1.6f,1.0f,2.4f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,-0.1f,0.9f); glScalef(1.4f,0.9f,1.0f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.18f,0.55f,0.18f, 0.2f,0.6f,0.2f, 30.0f);
    glPushMatrix(); glTranslatef(0,0.2f,1.8f); glRotatef(-30,1,0,0); glScalef(0.4f,0.4f,1.8f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.2f,0.65f,0.2f, 0.3f,0.8f,0.3f, 40.0f);
    glPushMatrix(); glTranslatef(0,0.2f,-0.9f); glScalef(1.3f,1.0f,1.0f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,0.9f,-1.1f); glScalef(0.9f,0.9f,0.9f); glutSolidCube(1.0f); glPopMatrix();
    glDisable(GL_LIGHTING);
    glColor3f(1.0f,0.95f,0.0f);
    glPushMatrix(); glTranslatef(-0.22f,1.05f,-1.56f); glutSolidSphere(0.10f,8,8); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.22f,1.05f,-1.56f); glutSolidSphere(0.10f,8,8); glPopMatrix();
    glEnable(GL_LIGHTING);
    setMaterial(0.2f,0.6f,0.2f, 0.3f,0.7f,0.3f, 30.0f);
    glPushMatrix(); glTranslatef( 0.5f,-0.7f,0.4f); glRotatef( legSwing,1,0,0); glScalef(0.4f,1.2f,0.4f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.5f,-0.7f,0.4f); glRotatef(-legSwing,1,0,0); glScalef(0.4f,1.2f,0.4f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.05f,0.35f,0.05f, 0.1f,0.5f,0.1f, 20.0f);
    for (int i=0;i<4;++i) {
        float sz=-0.7f+i*0.7f;
        glPushMatrix(); glTranslatef(0,0.7f,sz); glScalef(1.7f,0.25f,0.2f); glutSolidCube(1.0f); glPopMatrix();
    }
}
//القطه
void drawCatBackModel() {
    setMaterial(0.95f,0.65f,0.2f, 1.0f,0.8f,0.4f, 40.0f);
    glPushMatrix(); glTranslatef(0,-0.1f,0.2f); glScalef(1.5f,1.0f,1.6f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,0.7f,-0.6f); glScalef(1.1f,1.0f,1.0f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.4f,1.2f,-0.6f); glScalef(0.3f,0.6f,0.3f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.4f,1.2f,-0.6f); glScalef(0.3f,0.6f,0.3f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.85f,0.55f,0.15f, 0.9f,0.7f,0.3f, 30.0f);
    glPushMatrix(); glTranslatef(0,0.4f,1.0f); glRotatef(-60,1,0,0); glScalef(0.2f,0.2f,1.6f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.95f,0.65f,0.2f, 1.0f,0.8f,0.4f, 40.0f);
    glPushMatrix(); glTranslatef(0,0.3f,-0.4f); glScalef(1.1f,0.7f,0.8f); glutSolidCube(1.0f); glPopMatrix();
    glDisable(GL_LIGHTING);
    glColor3f(0.3f,1.0f,0.3f);
    glPushMatrix(); glTranslatef(-0.22f,0.85f,-1.11f); glutSolidSphere(0.09f,8,8); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.22f,0.85f,-1.11f); glutSolidSphere(0.09f,8,8); glPopMatrix();
    glEnable(GL_LIGHTING);
    setMaterial(0.85f,0.55f,0.15f, 0.9f,0.7f,0.3f, 30.0f);
    glPushMatrix(); glTranslatef( 0.4f,-0.7f,0.3f); glRotatef( legSwing,1,0,0); glScalef(0.35f,1.2f,0.35f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.4f,-0.7f,0.3f); glRotatef(-legSwing,1,0,0); glScalef(0.35f,1.2f,0.35f); glutSolidCube(1.0f); glPopMatrix();
    setMaterial(0.5f,0.25f,0.05f, 0.6f,0.3f,0.1f, 20.0f);
    for (int i=0;i<3;++i) {
        float sz=-0.1f+i*0.45f;
        glPushMatrix(); glTranslatef(0,0.25f,sz); glScalef(1.6f,0.25f,0.2f); glutSolidCube(1.0f); glPopMatrix();
    }
}

// ============================================================
//  SHIELD AURA
// ============================================================
//الهاله الي بتحمي اللاعب 
void drawShieldAuraAroundPlayer() {
    if (heartCount <= 0 && activePowerup != PWR_INVINCIBLE) return;
    glDisable(GL_LIGHTING);
    int rings = (activePowerup == PWR_INVINCIBLE) ? MAX_HEARTS : heartCount;
    if (rings > MAX_HEARTS) rings = MAX_HEARTS;
    for (int i=0;i<rings;++i) {
        float baseR = 1.6f + i*0.3f;
        float pulse = 0.08f*sinf(elapsedTime*5.0f + i*1.5f);
        float r2 = baseR + pulse;
        if (activePowerup == PWR_INVINCIBLE)
            glColor4f(1.0f, 1.0f, 0.0f, 0.85f);
        else {
            float g=0.8f+0.05f*i; float b=0.6f+0.1f*i;
            if(g>1)g=1; if(b>1)b=1;
            glColor4f(0.0f, g, b, 0.75f);
        }
        float angle = fmodf(elapsedTime*(60.0f+i*20.0f), 360.0f);
        glPushMatrix();
        glRotatef(angle, 0,1,0);
        glPushMatrix(); glScalef(r2,r2,r2); glutWireSphere(1.0f,14,14); glPopMatrix();
        glPopMatrix();
    }
    glEnable(GL_LIGHTING);
}
//رسم اللاعب بالكامل 
void drawPlayer3D() {
    glPushMatrix();
    glTranslatef(playerX, playerY+1.0f, playerZ);
    switch(currentCharacter) {
        case CHAR_CAR:  drawCarBackModel();  break;
        case CHAR_DINO: drawDinoBackModel(); break;
        case CHAR_CAT:  drawCatBackModel();  break;
    }
    drawShieldAuraAroundPlayer();
    glPopMatrix();
}

// ============================================================
//  SKYBOX (gradient sky + ground plane) – FIXED (no srand every frame)
// ============================================================
void drawSkyAndGround() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
//sky
    glBegin(GL_QUADS);
    glColor3f(0.02f, 0.04f, 0.12f); glVertex3f(-500, -10, -500);
    glColor3f(0.02f, 0.04f, 0.12f); glVertex3f( 500, -10, -500);
    glColor3f(0.05f, 0.10f, 0.28f); glVertex3f( 500,  80, -500);
    glColor3f(0.05f, 0.10f, 0.28f); glVertex3f(-500,  80, -500);
    glEnd();
//stars
    glPointSize(2.0f);
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 200; ++i) {
        // random but consitent
        float sx = ((i * 131071) % 1000) - 500.0f;
        float sy = 10.0f + ((i * 524287) % 60);
        float sz = -200.0f - ((i * 2999) % 100);
        glVertex3f(sx, sy, sz);
    }
    glEnd();
    glPointSize(1.0f);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
//green ground on the side of the road
    setMaterial(0.05f, 0.12f, 0.05f, 0.05f, 0.1f, 0.05f, 5.0f);
    glNormal3f(0, 1, 0);
    glBegin(GL_QUADS);
    glVertex3f(-500, 0.0f,  20);
    glVertex3f( 500, 0.0f,  20);
    glVertex3f( 500, 0.0f, -500);
    glVertex3f(-500, 0.0f, -500);
    glEnd();
}

// ============================================================
//  POWERUP HUD (2D overlay)
// ============================================================
struct PowerupInfo {
    PowerupType type;
    const char* key;
    const char* label;
    float r,g,b;
};

PowerupInfo pwrList[5] = {
    {PWR_SCORE_X2,         "E","x2 SCORE",      0.1f,0.40f,0.1f},
    {PWR_SLOW_HALF,        "R","1/2 SPEED",      0.1f,0.10f,0.40f},
    {PWR_INVINCIBLE,       "T","INVINCIBLE",     0.40f,0.10f,0.10f},
    {PWR_SHIELD_RECHARGE,  "Y","+1 SHIELD",      0.10f,0.30f,0.40f},
    {PWR_SPEED_BOOST,      "U","SPEED BOOST",    0.35f,0.25f,0.05f},
};

void drawPowerupsHUD() {
    float iconW=100.0f, iconH=32.0f, spacing=5.0f, margin=8.0f;
    float baseX = WINDOW_WIDTH - margin - iconW;
    float baseY = margin;

    glColor3f(1,1,1);
    drawStringCentered(GLUT_BITMAP_HELVETICA_12,"POWERUPS",
                       baseX+iconW/2.0f,
                       baseY + 5*(iconH+spacing)+14.0f);

    bool highlight = (choosingPowerup && activePowerup==PWR_NONE);

    for(int i=0;i<5;++i){
        float iy = baseY + i*(iconH+spacing);
        PowerupInfo &pi = pwrList[i];
        glColor3f(pi.r,pi.g,pi.b);
        glBegin(GL_QUADS);
        //background box
        glVertex2f(baseX,iy); glVertex2f(baseX+iconW,iy);
        glVertex2f(baseX+iconW,iy+iconH); glVertex2f(baseX,iy+iconH);
        glEnd();
        if      (highlight)                 glColor3f(1.0f,1.0f,0.0f);
        else if (activePowerup==pi.type)    glColor3f(0.0f,1.0f,0.0f);
        else                                glColor3f(0.9f,0.9f,0.9f);
        glBegin(GL_LINE_LOOP);
        // border outline 
        glVertex2f(baseX,iy); glVertex2f(baseX+iconW,iy);
        glVertex2f(baseX+iconW,iy+iconH); glVertex2f(baseX,iy+iconH);
        glEnd();
        glColor3f(1,1,1);
        char buf[32];
        if(highlight) sprintf(buf,"[%s] %s", pi.key, pi.label);
        else          sprintf(buf,"%s",       pi.label);
        drawStringCentered(GLUT_BITMAP_HELVETICA_12,buf,baseX+iconW/2.0f,iy+iconH/2.0f-4.0f);

        if(activePowerup==pi.type){
            float frac = 1.0f - powerupTimer/5.0f;
            glColor3f(0,0.9f,0.2f);
            glBegin(GL_QUADS);
            glVertex2f(baseX,iy); glVertex2f(baseX+iconW*frac,iy);
            glVertex2f(baseX+iconW*frac,iy+3); glVertex2f(baseX,iy+3);
            glEnd();
        }
    }

    if(highlight){
        glColor3f(1,1,0);
        drawStringCentered(GLUT_BITMAP_HELVETICA_12,"Choose a powerup!",
                           baseX+iconW/2.0f,
                           baseY+5*(iconH+spacing)+28.0f);
    }
}

void drawShieldIconsHUD() {
    for(int i=0;i<MAX_HEARTS;++i){
        float cx=40.0f+i*26.0f, cy=WINDOW_HEIGHT-120.0f, r=10.0f;
        if(i<heartCount) glColor3f(0.0f,1.0f,0.7f);
        else             glColor3f(0.3f,0.3f,0.3f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx,cy);
        for(int j=0;j<=32;++j){
            float a=j*(2*3.14159f/32);
            glVertex2f(cx+cosf(a)*r, cy+sinf(a)*r);
        }
        glEnd();
    }
}

void drawHUD() {
    begin2DOverlay();
    char buf[64];

    glColor4f(0,0,0,0.45f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    //draw grid for score
    glVertex2f(0,WINDOW_HEIGHT-100); glVertex2f(200,WINDOW_HEIGHT-100);
    glVertex2f(200,WINDOW_HEIGHT);   glVertex2f(0,WINDOW_HEIGHT);
    glEnd();
    glDisable(GL_BLEND);

    glColor3f(1,1,1);
    sprintf(buf,"Score: %d", score);
    drawString(GLUT_BITMAP_HELVETICA_18, buf, 10, WINDOW_HEIGHT-28);
    sprintf(buf,"Time:  %.0f s", elapsedTime);
    drawString(GLUT_BITMAP_HELVETICA_18, buf, 10, WINDOW_HEIGHT-52);
    sprintf(buf,"Speed: %.1f",   gameSpeed);
    drawString(GLUT_BITMAP_HELVETICA_18, buf, 10, WINDOW_HEIGHT-76);

    drawShieldIconsHUD();
    drawPowerupsHUD();

    glColor3f(0.6f,0.6f,1.0f);
    sprintf(buf,"Lane %d / %d", playerLane+1, NUM_LANES);
    drawStringCentered(GLUT_BITMAP_HELVETICA_12, buf, WINDOW_WIDTH/2.0f, 12);

    end2DOverlay();
}

// ============================================================
//  3D MENU SCENE
// ============================================================
void drawMenuScene3D() {//scene 1
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set3D();
    setupLighting();
    gluLookAt(0,6,18, 0,1,0, 0,1,0);

    drawSkyAndGround();
    drawRunway();
// 3 characters
    float t = elapsedTime;
    float positions[3][2] = {{-6.0f, -30.0f},{0.0f,-30.0f},{6.0f,-30.0f}};
    float travel = fmodf(t * 8.0f, 60.0f);
// choose
    for(int i=0;i<3;++i){
        glPushMatrix();
        glTranslatef(positions[i][0], 1.5f, positions[i][1] + travel);
        legSwing = 40.0f*sinf(t*10.0f);
        carBob   = 0.12f*sinf(t*12.0f);
        switch(i){
            case 0: drawCarBackModel();  break;
            case 1: drawDinoBackModel(); break;
            case 2: drawCatBackModel();  break;
        }
        glPopMatrix();
    }

    begin2DOverlay();
// panel
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float px=220,py=160,pw=360,ph=260;
    glColor4f(0.02f,0.04f,0.15f,0.88f);
    glBegin(GL_QUADS);
    glVertex2f(px,py); glVertex2f(px+pw,py);
    glVertex2f(px+pw,py+ph); glVertex2f(px,py+ph);
    glEnd();
    // title
    glDisable(GL_BLEND);
    glColor3f(0.5f,0.6f,1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(px,py); glVertex2f(px+pw,py);
    glVertex2f(px+pw,py+ph); glVertex2f(px,py+ph);
    glEnd();
    float cx = WINDOW_WIDTH/2.0f;
    glColor3f(1,1,1);
    drawStringCentered(GLUT_BITMAP_HELVETICA_18,"AVOID THE OBSTACLES", cx, py+ph-40);
    drawStringCentered(GLUT_BITMAP_HELVETICA_18,"3D RUNNER",           cx, py+ph-65);
// start button
    float bw=200,bh=46,bx=cx-bw/2.0f,startY=py+ph*0.52f;
    glColor3f(0.0f,0.50f,0.90f);
    glBegin(GL_QUADS); glVertex2f(bx,startY); glVertex2f(bx+bw,startY);
    glVertex2f(bx+bw,startY+bh); glVertex2f(bx,startY+bh); glEnd();
    glColor3f(1,1,1); drawStringCentered(GLUT_BITMAP_HELVETICA_18,"START",cx,startY+16);
//exit button
    float exitY=startY-60;
    glColor3f(0.80f,0.15f,0.15f);
    glBegin(GL_QUADS); glVertex2f(bx,exitY); glVertex2f(bx+bw,exitY);
    glVertex2f(bx+bw,exitY+bh); glVertex2f(bx,exitY+bh); glEnd();
    glColor3f(1,1,1); drawStringCentered(GLUT_BITMAP_HELVETICA_18,"EXIT",cx,exitY+16);

    end2DOverlay();
    glutSwapBuffers();
}

// ============================================================
//  3D CHARACTER SELECT SCENE
// ============================================================
void drawCharSelectScene3D() {
    //Clear, set up 3D, lighting, camera, and environment.
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set3D();
    setupLighting();

    float t = elapsedTime;
    legSwing = 40.0f*sinf(t*10.0f);
    carBob   = 0.12f*sinf(t*12.0f);

    gluLookAt(0, 5, 14, 0, 1, 0, 0, 1, 0);
    drawSkyAndGround();
    drawRunway();
// panel 3 characters
    for(int i=0;i<3;++i){
        float px=(i-1)*8.0f;
        setMaterial(0.15f,0.15f,0.20f, 0.5f,0.5f,0.6f, 60.0f);
        glPushMatrix();
        glTranslatef(px, 0.3f, -2.0f);
        glScalef(2.5f, 0.6f, 2.5f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
// arrow
    struct { float x; CharType c; } chars[3]={{-8.0f,CHAR_CAR},{0.0f,CHAR_DINO},{8.0f,CHAR_CAT}};
    //each character
    for(int i=0;i<3;++i){
        glPushMatrix();
        glTranslatef(chars[i].x, 1.6f, -2.0f);
        switch(chars[i].c){
            case CHAR_CAR:  drawCarBackModel();  break;
            case CHAR_DINO: drawDinoBackModel(); break;
            case CHAR_CAT:  drawCatBackModel();  break;
        }
        // selected
        if(chars[i].c == currentCharacter){
            glDisable(GL_LIGHTING);
            float ring=1.8f + 0.1f*sinf(t*6.0f);
            glColor3f(1.0f,1.0f,0.0f);
            glPushMatrix();
            glTranslatef(0,-1.5f,0);
            glScalef(ring,0.1f,ring);
            glutWireSphere(1.0f,16,2);
            glPopMatrix();
            glEnable(GL_LIGHTING);
        }
        glPopMatrix();
    }
// string
    begin2DOverlay();
    glColor3f(1,1,1);
    drawStringCentered(GLUT_BITMAP_HELVETICA_18,"CHOOSE YOUR CHARACTER",
                       WINDOW_WIDTH/2.0f, WINDOW_HEIGHT-50);
    drawStringCentered(GLUT_BITMAP_HELVETICA_12,"Use LEFT/RIGHT arrow keys or click to select  |  ENTER to confirm",
                       WINDOW_WIDTH/2.0f, WINDOW_HEIGHT-72);
//card
    float cx=WINDOW_WIDTH/2.0f;
    float cardW=160,cardH=48,cardY=30;
    float card1X=(cx-cardW/2.0f)-220;
    float card2X=(cx-cardW/2.0f);
    float card3X=(cx-cardW/2.0f)+220;
    const char* names[]={"CAR","DINOSAUR","CAT"};
    float cardXs[]={card1X,card2X,card3X};
    for(int i=0;i<3;++i){
        bool sel=(currentCharacter==(CharType)i);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        if(sel) glColor4f(0.3f,0.5f,1.0f,0.9f);
        else    glColor4f(0.05f,0.05f,0.15f,0.7f);
        glBegin(GL_QUADS);
        glVertex2f(cardXs[i],cardY); glVertex2f(cardXs[i]+cardW,cardY);
        glVertex2f(cardXs[i]+cardW,cardY+cardH); glVertex2f(cardXs[i],cardY+cardH);
        glEnd();
        glDisable(GL_BLEND);
        if(sel) glColor3f(1.0f,1.0f,0.0f);
        else    glColor3f(0.8f,0.8f,0.9f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(cardXs[i],cardY); glVertex2f(cardXs[i]+cardW,cardY);
        glVertex2f(cardXs[i]+cardW,cardY+cardH); glVertex2f(cardXs[i],cardY+cardH);
        glEnd();
        glColor3f(1,1,1);
        drawStringCentered(GLUT_BITMAP_HELVETICA_18,names[i],cardXs[i]+cardW/2.0f,cardY+16);
    }
    end2DOverlay();
    glutSwapBuffers();
}

// ============================================================
//  GAME OVER SCENE
// ============================================================
void drawGameOverScene3D() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set3D();
    setupLighting();
    gluLookAt(0,4,12, 0,1,0, 0,1,0);
    drawSkyAndGround();
    drawRunway();
//red wireframe sphere
    glDisable(GL_LIGHTING);
    float flash = 0.5f+0.5f*sinf(elapsedTime*6.0f);
    glColor3f(flash,0,0);
    glPushMatrix(); glTranslatef(playerX,2.5f,playerZ);
    glutWireSphere(2.0f,12,12);
    glPopMatrix();
    glEnable(GL_LIGHTING);
// character flip
    glPushMatrix();
    glTranslatef(playerX, 0.4f, playerZ);
    glRotatef(90.0f,0,0,1);
    switch(currentCharacter){
        case CHAR_CAR:  drawCarBackModel();  break;
        case CHAR_DINO: drawDinoBackModel(); break;
        case CHAR_CAT:  drawCatBackModel();  break;
    }
    glPopMatrix();

    begin2DOverlay();
    //panel
    float cx=WINDOW_WIDTH/2.0f, cy=WINDOW_HEIGHT/2.0f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f,0.0f,0.0f,0.70f);
    glBegin(GL_QUADS);
    glVertex2f(cx-220,cy-100); glVertex2f(cx+220,cy-100);
    glVertex2f(cx+220,cy+130); glVertex2f(cx-220,cy+130);
    glEnd();
    glDisable(GL_BLEND);

    glColor3f(1.0f,0.2f,0.2f);
    drawStringCentered(GLUT_BITMAP_HELVETICA_18,"GAME OVER!", cx, cy+100);
    glColor3f(1,1,1);
    char buf[64];
    sprintf(buf,"Final Score: %d",score);
    drawStringCentered(GLUT_BITMAP_HELVETICA_18,buf,cx,cy+70);
    sprintf(buf,"Time Alive:  %.0f s",elapsedTime);
    drawStringCentered(GLUT_BITMAP_HELVETICA_18,buf,cx,cy+44);

    glColor3f(0.8f,0.8f,0.8f);
    drawStringCentered(GLUT_BITMAP_HELVETICA_12,
                       "SPACE = Play Again   |   ESC = Quit",
                       cx, cy-70);

    end2DOverlay();
    glutSwapBuffers();
}

// ============================================================
//  DISPLAY
// ============================================================
void display() {
    //scene switch
    switch(gameState){
        case STATE_MENU:        drawMenuScene3D();     return;
        case STATE_CHAR_SELECT: drawCharSelectScene3D(); return;
        case STATE_GAMEOVER:    drawGameOverScene3D(); return;
        default: break;
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    set3D();
    setupLighting();
 //speed effect
    float fovPush = (gameSpeed - 10.0f) * 0.04f;
    gluLookAt(0.0, 6.0+fovPush*0.5, 18.0,
              0.0, 1.0, 0.0,
              0.0, 1.0, 0.0);

    drawSkyAndGround();
    drawRunway();
    drawObstacles3D();
    if(heartPickup.active){
        float x=(heartPickup.lane-(NUM_LANES-1)/2.0f)*LANE_SPACING;
        drawShieldPickup3D(x, heartPickup.z);
    }
    drawPlayer3D();
    drawHUD();
    glutSwapBuffers();
}

// ============================================================
//  UPDATE (FIXED – no infinite loop, safe intervals)
// ============================================================
void update(int value) {
    (void)value;
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastTimeMs) / 1000.0f;
    if (dt < 0) dt = 0;
    if (dt > 0.1f) dt = 0.1f;   // safety cap
    lastTimeMs = now;

    animTime    += dt;
    elapsedTime += (gameState == STATE_PLAYING) ? dt : 0;

    if (gameState == STATE_PLAYING) {
        // Heart spawn
        if (!heartPickup.active && elapsedTime >= nextHeartSpawnTime) {
            heartPickup.active = true;
            heartPickup.lane = rand() % NUM_LANES;
            heartPickup.z = -80.0f;
            nextHeartSpawnTime = elapsedTime + 20.0f + (float)(rand() % 21);
        }

        // Powerup availability
        if (!choosingPowerup && activePowerup == PWR_NONE && elapsedTime >= nextPowerupTime)
            choosingPowerup = true;

        // Powerup timer
        if (activePowerup != PWR_NONE) {
            powerupTimer += dt;
            if (powerupTimer >= 5.0f) {
                activePowerup = PWR_NONE;
                powerupTimer = 0;
                nextPowerupTime = elapsedTime + 10.0f;
            }
        }

        // Animations
        carBob   = 0.12f * sinf(animTime * 12.0f);
        legSwing = 40.0f * sinf(animTime * 10.0f);

        // Road scroll
        roadOffset += gameSpeed * dt;
        if (roadOffset > 6.0f) roadOffset = fmodf(roadOffset, 6.0f);

        // ---------- FIXED SCORE UPDATE (no infinite loop) ----------
        int level = (int)(elapsedTime / 30.0f);
        if (level < 0) level = 0;
        float si = 1.0f;
        for (int i = 0; i < level && i < 20; ++i) si *= 0.5f;   // limit halvings
        if (si < 0.05f) si = 0.05f;   // never go to zero

        int increments = (int)((elapsedTime - lastScoreTime) / si);
        if (increments > 50) increments = 50;   // safety cap
        for (int i = 0; i < increments; ++i) {
            score += (activePowerup == PWR_SCORE_X2) ? 2 : 1;
            lastScoreTime += si;
        }
        // -----------------------------------------------------------

        // Speed ramp (bounded loop)
        int speedSteps = 0;
        while (elapsedTime - lastSpeedIncreaseTime >= 15.0f && speedSteps < 10) {
            baseGameSpeed += 2.0f;
            lastSpeedIncreaseTime += 15.0f;
            speedSteps++;
        }

        float sm = 1.0f;
        if (activePowerup == PWR_SLOW_HALF)       sm = 0.5f;
        else if (activePowerup == PWR_SPEED_BOOST) sm = 1.6f;
        gameSpeed = baseGameSpeed * sm;

        // Spawn rate (bounded loop)
        int spawnSteps = 0;
        while (elapsedTime - lastSpawnIncreaseTime >= 30.0f && spawnSteps < 10) {
            spawnInterval /= 1.5f;
            if (spawnInterval < 0.1f) spawnInterval = 0.1f;
            lastSpawnIncreaseTime += 30.0f;
            spawnSteps++;
        }

        // Move obstacles
        for (int i = 0; i < MAX_OBS; ++i) {
            if (!obstacles[i].active) continue;
            obstacles[i].z += gameSpeed * dt;
            if (obstacles[i].z > 25.0f) obstacles[i].active = false;
        }

        // Move heart pickup
        if (heartPickup.active) {
            heartPickup.z += gameSpeed * dt;
            if (heartPickup.z > 25.0f) heartPickup.active = false;
        }

        // Spawn new obstacle
        spawnTimer -= dt;
        if (spawnTimer <= 0.0f) {
            spawnObstacle();
            spawnTimer = spawnInterval;
        }

        // Heart pickup collision
        if (heartPickup.active && heartPickup.lane == playerLane) {
            float hp = playerSize * 0.5f, pp = 0.75f;
            if (heartPickup.z >= playerZ - hp - pp && heartPickup.z <= playerZ + hp + pp) {
                if (heartCount < MAX_HEARTS) heartCount++;
                heartPickup.active = false;
            }
        }

        // Obstacle collision
        if (activePowerup != PWR_INVINCIBLE) {
            bool recent = (elapsedTime - lastShieldHitTime < 0.4f);
            if (!recent) {
                for (int i = 0; i < MAX_OBS; ++i) {
                    if (!checkCollision(obstacles[i])) continue;
                    if (heartCount > 0) {
                        heartCount--;
                        lastShieldHitTime = elapsedTime;
                        obstacles[i].active = false;
                    } else {
                        gameState = STATE_GAMEOVER;
                    }
                    break;
                }
            }
        }
    }

    glutPostRedisplay();
    glutTimerFunc(16, update, 0);
}

// ============================================================
//  KEYBOARD
// ============================================================
void keyboard(unsigned char key, int x, int y){
    (void)x;(void)y;
    if(key==27){ ExitProcess(0); }

    if(gameState==STATE_GAMEOVER && key==' '){
        gameState=STATE_CHAR_SELECT; return;
    }
    if(gameState==STATE_CHAR_SELECT && (key==13||key=='\r')){
        resetGame(); gameState=STATE_PLAYING; return;
    }

    if(gameState==STATE_PLAYING && choosingPowerup && activePowerup==PWR_NONE){
        PowerupType chosen=PWR_NONE;
        if(key=='e'||key=='E') chosen=PWR_SCORE_X2;
        else if(key=='r'||key=='R') chosen=PWR_SLOW_HALF;
        else if(key=='t'||key=='T') chosen=PWR_INVINCIBLE;
        else if(key=='y'||key=='Y') chosen=PWR_SHIELD_RECHARGE;
        else if(key=='u'||key=='U') chosen=PWR_SPEED_BOOST;
        if(chosen!=PWR_NONE){
            activePowerup=chosen; choosingPowerup=false; powerupTimer=0;
            if(chosen==PWR_SHIELD_RECHARGE){
                heartCount = (heartCount<MAX_HEARTS)?heartCount+1:MAX_HEARTS;
            }
        }
    }
}

void specialKeyboard(int key, int x, int y){
    (void)x;(void)y;
    if(gameState==STATE_CHAR_SELECT){
        if(key==GLUT_KEY_LEFT)  currentCharacter=(CharType)(((int)currentCharacter+2)%3);
        if(key==GLUT_KEY_RIGHT) currentCharacter=(CharType)(((int)currentCharacter+1)%3);
        return;
    }
    if(gameState!=STATE_PLAYING) return;
    if(key==GLUT_KEY_LEFT  && playerLane>0)           { playerLane--; recalcPlayerX(); }
    if(key==GLUT_KEY_RIGHT && playerLane<NUM_LANES-1) { playerLane++; recalcPlayerX(); }
}

// ============================================================
//  MOUSE (FIXED – menu coordinates now match drawing)
// ============================================================
static void toGame(int rx, int ry, int &gx, int &gy){
    gx = (int)((float)rx * WINDOW_WIDTH  / currentWindowWidth);
    gy = (int)(WINDOW_HEIGHT - (float)ry * WINDOW_HEIGHT / currentWindowHeight);
}

void mouse(int button, int state, int x, int y){
    int mx, my;
    toGame(x, y, mx, my);

    if (gameState == STATE_PLAYING) {
        if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
            if (choosingPowerup && activePowerup == PWR_NONE) {
                float iconW = 100, iconH = 32, spacing = 5, margin = 8;
                float baseX = WINDOW_WIDTH - margin - iconW, baseY = margin;
                if (mx >= baseX && mx <= baseX + iconW) {
                    for (int i = 0; i < 5; ++i) {
                        float iy = baseY + i * (iconH + spacing);
                        if (my >= iy && my <= iy + iconH) {
                            activePowerup = pwrList[i].type;
                            choosingPowerup = false;
                            powerupTimer = 0;
                            if (activePowerup == PWR_SHIELD_RECHARGE)
                                heartCount = (heartCount < MAX_HEARTS) ? heartCount + 1 : MAX_HEARTS;
                            return;
                        }
                    }
                }
            }
            isDragging = true;
            lastMouseX = mx;
        }
        if (button == GLUT_LEFT_BUTTON && state == GLUT_UP)
            isDragging = false;
        return;
    }

    if (button != GLUT_LEFT_BUTTON || state != GLUT_DOWN) return;

    // ---------- MENU (fixed coordinates) ----------
    if (gameState == STATE_MENU) {
        float cx = WINDOW_WIDTH / 2.0f;
        float panelX = 220, panelY = 160, panelW = 360, panelH = 260; // must match drawing
        float bw = 200, bh = 46, bx = cx - bw / 2.0f;
        float startY = panelY + panelH * 0.52f;   // 295.2
        float exitY = startY - 60;                // 235.2

        if (mx >= bx && mx <= bx + bw && my >= startY && my <= startY + bh) {
            gameState = STATE_CHAR_SELECT;
            return;
        }
        if (mx >= bx && mx <= bx + bw && my >= exitY && my <= exitY + bh) {
            ExitProcess(0);
        }
        return;
    }

    // ---------- CHARACTER SELECT (cards) ----------
    if (gameState == STATE_CHAR_SELECT) {
        float cx = WINDOW_WIDTH / 2.0f;
        float cardW = 160, cardH = 48, cardY = 30;
        float xs[3] = { cx - cardW / 2.0f - 220, cx - cardW / 2.0f, cx - cardW / 2.0f + 220 };
        for (int i = 0; i < 3; ++i) {
            if (mx >= xs[i] && mx <= xs[i] + cardW && my >= cardY && my <= cardY + cardH) {
                currentCharacter = (CharType)i;
                resetGame();
                gameState = STATE_PLAYING;
                return;
            }
        }
        return;
    }

    // ---------- GAME OVER ----------
    if (gameState == STATE_GAMEOVER) {
        if (my >= WINDOW_HEIGHT / 2.0f - 100 && my <= WINDOW_HEIGHT / 2.0f + 130 &&
            mx >= WINDOW_WIDTH / 2.0f - 220 && mx <= WINDOW_WIDTH / 2.0f + 220) {
            gameState = STATE_CHAR_SELECT;
        }
    }
}

void mouseMotion(int x, int y){
    (void)y;
    if(!isDragging || gameState!=STATE_PLAYING) return;
    int mx,my; toGame(x,y,mx,my);

    int delta = mx - lastMouseX;
    lastMouseX = mx;

    float threshold = (float)WINDOW_WIDTH / (float)(NUM_LANES * 2);
    static float accum = 0;
    accum += delta;
    if(accum >  threshold){ playerLane++; if(playerLane>=NUM_LANES)playerLane=NUM_LANES-1; recalcPlayerX(); accum=0; }
    if(accum < -threshold){ playerLane--; if(playerLane<0)playerLane=0; recalcPlayerX(); accum=0; }
}

void mousePassive(int x, int y){
    (void)x;(void)y; 
}

// ============================================================
//  RESHAPE
// ============================================================
void reshape(int w, int h){
    if(h==0)h=1;
    currentWindowWidth=w; currentWindowHeight=h;
    glViewport(0,0,w,h);
}

// ============================================================
//  MAIN
// ============================================================
int main(int argc, char **argv){
    srand((unsigned)time(NULL));
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA|GLUT_DEPTH);
    glutInitWindowSize(WINDOW_WIDTH,WINDOW_HEIGHT);
    glutCreateWindow("Avoid the Obstacles - 3D Runner");

    glClearColor(0.01f,0.01f,0.05f,1.0f);
    glEnable(GL_DEPTH_TEST);

    resetGame();
    lastTimeMs=glutGet(GLUT_ELAPSED_TIME);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeyboard);
    glutMouseFunc(mouse);
    glutMotionFunc(mouseMotion);
    glutPassiveMotionFunc(mousePassive);
    glutTimerFunc(16,update,0);
    glutMainLoop();
    return 0;
}