// nfs_style_racer_fixed.cpp
// Complete working version with all compilation errors fixed
// Compile: g++ nfs_style_racer_fixed.cpp -o racer -lGL -lGLU -lglut -lm -O2

#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cstdlib>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// 
//project STRUCTURES
// ============================================================================

struct Vec3 {
    float x, y, z;
    Vec3() : x(0), y(0), z(0) {}
    Vec3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
    Vec3 operator+(const Vec3& o) const { return Vec3(x + o.x, y + o.y, z + o.z); }
    Vec3 operator-(const Vec3& o) const { return Vec3(x - o.x, y - o.y, z - o.z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }
};

struct Car {
    Vec3 pos;
    float yaw;
    float speed;
    float steer;
    int curWp;
    int laps;
    float lapStartClock;
    float wheelRotation;
    bool isPlayer;
    bool crossedStart;
    float aiSpeedMultiplier;
    float aiAggressiveness;
    Car() : pos(), yaw(0), speed(0), steer(0), curWp(0), laps(0),
            lapStartClock(0), wheelRotation(0), isPlayer(false), crossedStart(false),
            aiSpeedMultiplier(1.0f), aiAggressiveness(1.0f) {}
};

struct Prop {
    Vec3 pos;
    int type;
    float rotation;
    float radius;
};

struct Cloud {
    Vec3 pos;
    float r;
    float scaleX, scaleY, scaleZ;
    float offsetX, offsetZ;
};

enum GameState { MENU, RACING, PAUSED, FINISHED };

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================

const int WINDOW_W = 1280, WINDOW_H = 720;
const int TOTAL_LAPS = 3;
std::vector<Vec3> track;
float trackWidth = 16.0f;
Car player;
std::vector<Car> opponents;
int camMode = 0;
float camDist = 18.0f, camHeight = 6.0f;
int lastT = 0;
bool keyState[256];
bool leftA = false, rightA = false, upA = false, downA = false;
std::vector<Prop> props;
std::vector<Cloud> clouds;
float bladeRotation = 0.0f;
bool raceStarted = false;
float countdownTimer = 3.0f;
GameState gameState = MENU;
int menuSelection = 0;
Vec3 sunPos(-400, 300, 400);
float finalTime = 0.0f;
int finalPosition = 0;
std::vector<Vec3> centerLine;
std::vector<Vec3> leftLine;
std::vector<Vec3> rightLine;

const float MAX_SPEED = 180.0f;
const float ACCELERATION = 90.0f;
const float BRAKE = 200.0f;
const float FRICTION = 12.0f;
const float STEER_ANGLE = 50.0f;

// ============================================================================
// FUNCTION DECLARATIONS
//all functions are decleared in this section

// ============================================================================

float len(const Vec3& v);
Vec3 norm(const Vec3& v);
float deg2rad(float d);
float rad2deg(float r);
int nearestWaypointIdx(const Vec3& p);
float terrainHeight(float x, float z);
void makeTrack(int n, float radius);
void spawnProps();
void initClouds();
void drawSun();
void drawSky();
void drawClouds();
void drawTerrain();
void drawGuardRails();
void drawStartLine();
void drawRoad();
void drawTree(const Vec3& pos);
void drawWindmill(const Vec3& pos, float rot);
void drawGrandstand(const Vec3& pos, float rot);
void drawSign(const Vec3& pos);
void drawProps();
void drawWheel(float steeringAngle, float wheelRotation);
void drawCar(const Car& c);
bool checkCollision(const Vec3& pos, const Vec3& propPos, float propRadius);
void applyCarPhysics(Car& c, float dt);
void checkLapCompletion(Car& c);
void playerInput(float dt);
void aiStep(Car& ai, float dt);
void drawText2D(float x, float y, const char* s);
void drawLargeText(float x, float y, const char* s);
void drawMenu();
void drawPauseMenu();
void drawFinishScreen();
void drawHUD();
void display();
void update();
void resetRace();
void keyDown(unsigned char key, int x, int y);
void keyUp(unsigned char key, int x, int y);
void specialDown(int k, int x, int y);
void specialUp(int k, int x, int y);
void initGame();

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

float len(const Vec3& v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

Vec3 norm(const Vec3& v) {
    float L = len(v);
    return (L < 1e-6f) ? Vec3(0, 0, 0) : v * (1.0f / L);
}

float deg2rad(float d) { return d * M_PI / 180.0f; }
float rad2deg(float r) { return r * 180.0f / M_PI; }

int nearestWaypointIdx(const Vec3& p) {
    if (track.empty()) return 0;
    int best = 0;
    float bd = 1e9f;
    for (int i = 0; i < (int)track.size(); ++i) {
        float dx = p.x - track[i].x, dz = p.z - track[i].z;
        float d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

float terrainHeight(float x, float z) {
    float base = 3.0f * (sinf(0.006f * x) * 0.6f + cosf(0.007f * z) * 0.5f);
    float hills = 5.0f * sinf(0.002f * x) * cosf(0.002f * z);
    float detail = 1.0f * sinf(0.004f * (x + z));
    return base + hills + detail;
}

void makeTrack(int n = 48, float radius = 240.0f) {
    track.clear();
    for (int i = 0; i < n; i++) {
        float a = (float)i / n * 2.0f * M_PI;
        float r = radius * (1.0f + 0.25f * sinf(3.0f * a) + 0.1f * cosf(5.0f * a));
        float x = r * cosf(a);
        float z = r * sinf(a);
        track.emplace_back(x, 0, z);
    }
}

void spawnProps() {
    props.clear();
    if (track.empty()) return;

    // Trees along the track
    for (int i = 5; i < (int)track.size(); i += 3) {
        Vec3 p = track[i];
        Vec3 next = track[(i + 1) % track.size()];
        Vec3 dir = norm(next - p);
        Vec3 perp = Vec3(-dir.z, 0, dir.x);

        for (int side = -1; side <= 1; side += 2) {
            Prop tree;
            tree.pos = p + perp * (float)(side * (28 + rand() % 15));
            tree.pos.y = terrainHeight(tree.pos.x, tree.pos.z);
            tree.type = 3;
            tree.rotation = rand() % 360;
            tree.radius = 3.0f;
            props.push_back(tree);
        }
    }

    // Grandstands near start
    Vec3 startP = track[0];
    Vec3 next = track[1];
    Vec3 dir = norm(next - startP);
    Vec3 perp = Vec3(-dir.z, 0, dir.x);

    Prop standL;
    standL.pos = startP + perp * 35.0f - dir * 5.0f;
    standL.pos.y = terrainHeight(standL.pos.x, standL.pos.z);
    standL.type = 2;
    standL.rotation = rad2deg(atan2f(dir.x, dir.z)) + 90;
    standL.radius = 20.0f;
    props.push_back(standL);

    Prop standR;
    standR.pos = startP - perp * 35.0f - dir * 5.0f;
    standR.pos.y = terrainHeight(standR.pos.x, standR.pos.z);
    standR.type = 2;
    standR.rotation = rad2deg(atan2f(dir.x, dir.z)) - 90;
    standR.radius = 20.0f;
    props.push_back(standR);

    // Windmills
    for (int i = 10; i < (int)track.size(); i += 20) {
        Vec3 p = track[i];
        Vec3 next = track[(i + 1) % track.size()];
        Vec3 dir = norm(next - p);
        Vec3 perp = Vec3(-dir.z, 0, dir.x);

        Prop wm;
        wm.pos = p + perp * 60.0f;
        wm.pos.y = terrainHeight(wm.pos.x, wm.pos.z);
        wm.type = 0;
        wm.rotation = rand() % 360;
        wm.radius = 3.0f;
        props.push_back(wm);
    }

    // Signs
    for (int i = 8; i < (int)track.size(); i += 12) {
        Vec3 p = track[i];
        Vec3 next = track[(i + 1) % track.size()];
        Vec3 dir = norm(next - p);
        Vec3 perp = Vec3(-dir.z, 0, dir.x);

        Prop sign;
        sign.pos = p + perp * 24.0f;
        sign.pos.y = terrainHeight(sign.pos.x, sign.pos.z);
        sign.type = 1;
        sign.rotation = rand() % 360;
        sign.radius = 2.0f;
        props.push_back(sign);
    }
}

void initClouds() {
    clouds.clear();
    for (int i = 0; i < 30; i++) {
        Cloud c;
        c.pos.x = (rand() % 2000) - 1000;
        c.pos.z = (rand() % 2000) - 1000;
        c.pos.y = 100.0f + (rand() % 80);
        c.r = 10.0f + rand() % 8;
        c.scaleX = 0.9f + (rand() % 100) / 100.0f;
        c.scaleY = 0.5f + (rand() % 100) / 200.0f;
        c.scaleZ = 0.8f + (rand() % 100) / 100.0f;
        c.offsetX = -2.0f + (rand() % 100) / 25.0f;
        c.offsetZ = -1.5f + (rand() % 100) / 33.0f;
        clouds.push_back(c);
    }
}

// ============================================================================
// DRAWING FUNCTIONS
// ============================================================================

void drawSun() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);   // <-- make it always visible
    glDepthMask(GL_FALSE);

    glPushMatrix();
    glTranslatef(sunPos.x, sunPos.y, sunPos.z);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Outer glow
    glColor4f(1.0f, 0.85f, 0.2f, 0.20f);
    glutSolidSphere(140, 24, 20);

    // Middle glow
    glColor4f(1.0f, 0.90f, 0.30f, 0.40f);
    glutSolidSphere(90, 24, 20);

    // Bright core
    glColor4f(1.0f, 1.0f, 0.65f, 1.0f);
    glutSolidSphere(55, 24, 20);

    glDisable(GL_BLEND);
    glPopMatrix();

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}


void drawSky() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glBegin(GL_QUADS);
    glColor3f(0.70f, 0.85f, 0.95f);
    glVertex2f(-1, -0.3f);
    glColor3f(0.50f, 0.70f, 0.95f);
    glVertex2f(-1, 0.3f);
    glColor3f(0.35f, 0.60f, 0.90f);
    glVertex2f(1, 0.3f);
    glColor3f(0.70f, 0.85f, 0.95f);
    glVertex2f(1, -0.3f);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.50f, 0.70f, 0.95f);
    glVertex2f(-1, 0.3f);
    glColor3f(0.25f, 0.50f, 0.90f);
    glVertex2f(-1, 1);
    glVertex2f(1, 1);
    glColor3f(0.35f, 0.60f, 0.92f);
    glVertex2f(1, 0.3f);
    glEnd();

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

void drawClouds() {
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (auto& c : clouds) {
        glPushMatrix();
        glTranslatef(c.pos.x, c.pos.y, c.pos.z);

        glPushMatrix();
        glScalef(c.scaleX * 3.0f, c.scaleY * 1.2f, c.scaleZ * 2.2f);
        glColor4f(0.95f, 0.95f, 0.98f, 0.85f);
        glutSolidSphere(c.r, 12, 10);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(c.r * c.offsetX * 1.2f, c.r * 0.3f, c.r * c.offsetZ * 0.8f);
        glScalef(c.scaleX * 2.0f, c.scaleY * 1.3f, c.scaleZ * 1.6f);
        glColor4f(0.98f, 0.98f, 1.0f, 0.82f);
        glutSolidSphere(c.r * 0.9f, 12, 10);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(-c.r * c.offsetX * 0.9f, c.r * 0.2f, -c.r * c.offsetZ * 0.6f);
        glScalef(c.scaleX * 1.6f, c.scaleY, c.scaleZ * 1.4f);
        glColor4f(0.97f, 0.97f, 0.99f, 0.80f);
        glutSolidSphere(c.r * 0.75f, 12, 10);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(c.r * 0.4f, c.r * 0.6f, 0);
        glScalef(c.scaleX * 1.4f, c.scaleY * 1.5f, c.scaleZ * 1.2f);
        glColor4f(1.0f, 1.0f, 1.0f, 0.88f);
        glutSolidSphere(c.r * 0.65f, 12, 10);
        glPopMatrix();

        glPopMatrix();
    }

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawTerrain() {
    const float area = 1500.0f;
    const int grid = 120;
    const float step = area / grid;

    glDisable(GL_LIGHTING);  // Disable lighting if you want flat colors
    glShadeModel(GL_SMOOTH);

    for (int x = -grid/2; x < grid/2; x++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int z = -grid/2; z <= grid/2; z++) {

            float x0 = x * step;
            float x1 = (x + 1) * step;
            float zz = z * step;

            float y0 = terrainHeight(x0, zz) + 0.0f;
            float y1 = terrainHeight(x1, zz) + 0.0f;


             // Compute normal
            Vec3 p0(x0, y0, zz);
            Vec3 p1(x1, y1, zz);
            Vec3 p2(x0, terrainHeight(x0, zz+step), zz+step);
            Vec3 n = norm(Vec3(
                (p1.y - p0.y) * (p2.z - p0.z) - (p1.z - p0.z) * (p2.y - p0.y),
                (p1.z - p0.z) * (p2.x - p0.x) - (p1.x - p0.x) * (p2.z - p0.z),
                (p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x)
            ));

            glNormal3f(n.x, n.y, n.z);

            // Set uniform green color
            glColor3f(0.0f, 0.8f, 0.0f);


            glVertex3f(x0, y0, zz);
            glVertex3f(x1, y1, zz);
        }
        glEnd();

    }
        glEnable(GL_LIGHTING);
}


void drawGuardRails() {
    if (track.empty()) return;
    glDisable(GL_LIGHTING);

    for (size_t i = 0; i < track.size(); i++) {
        Vec3 p = track[i];
        Vec3 next = track[(i + 1) % track.size()];
        Vec3 dir = norm(next - p);
        Vec3 perp(-dir.z, 0, dir.x);

        for (int side = -1; side <= 1; side += 2) {
            Vec3 railPos  = p    + perp * (trackWidth * 0.55f * side);
            Vec3 railNext = next + perp * (trackWidth * 0.55f * side);

            railPos.y  = terrainHeight(railPos.x, railPos.z) + 0.8f;
            railNext.y = terrainHeight(railNext.x, railNext.z) + 0.8f;

            // Draw horizontal rail
            glColor3f(0.72f, 0.75f, 0.78f);

            glPushMatrix();
            Vec3 mid = (railPos + railNext) * 0.5f;
            glTranslatef(mid.x, mid.y, mid.z);
            float angle = rad2deg(atan2f(dir.x, dir.z));
            glRotatef(angle, 0, 1, 0);
            float dist = len(railNext - railPos);
            glScalef(0.22f, 0.18f, dist * 0.98f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Draw vertical posts every 3 segments
            if (i % 3 == 0) {
                glColor3f(0.50f, 0.52f, 0.55f);
                Vec3 base = railPos;
                base.y = terrainHeight(base.x, base.z);

                glPushMatrix();
                glTranslatef(base.x, base.y + 0.4f, base.z);
                glScalef(0.18f, 1.0f, 0.18f);
                glutSolidCube(1.0f);
                glPopMatrix();
            }
        }
    }
}


void drawStartLine() {
    if (track.empty()) return;

    Vec3 p = track[0];
    Vec3 next = track[1];
    Vec3 dir = norm(next - p);
    Vec3 perp(-dir.z, 0, dir.x);

    glDisable(GL_LIGHTING);

    int squares = 16;
    float sqWidth = trackWidth / squares;

    for (int i = 0; i < squares; i++) {
        Vec3 left = p + perp * (trackWidth * 0.5f - i * sqWidth);
        Vec3 right = p + perp * (trackWidth * 0.5f - (i + 1) * sqWidth);

        left.y  = terrainHeight(left.x, left.z) + 0.02f;
        right.y = terrainHeight(right.x, right.z) + 0.02f;

        Vec3 leftBack = left + dir * 3.0f;
        Vec3 rightBack = right + dir * 3.0f;
        leftBack.y  = terrainHeight(leftBack.x, leftBack.z) + 0.10f;
        rightBack.y = terrainHeight(rightBack.x, rightBack.z) + 0.10f;

        if (i % 2 == 0) {
            glColor3f(1.0f, 1.0f, 1.0f);
        } else {
            glColor3f(0.05f, 0.05f, 0.05f);
        }

        glBegin(GL_QUADS);
        glVertex3f(left.x, left.y, left.z);
        glVertex3f(right.x, right.y, right.z);
        glVertex3f(rightBack.x, rightBack.y, rightBack.z);
        glVertex3f(leftBack.x, leftBack.y, leftBack.z);
        glEnd();
    }

    glEnable(GL_LIGHTING);
}

void drawRoad() {
    if (track.empty()) return;

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    GLfloat roadColor[] = {0.28f, 0.28f, 0.30f, 1.0f};
    GLfloat roadSpec[]  = {0.2f,  0.2f,  0.2f,  1.0f};

    glMaterialfv(GL_FRONT, GL_AMBIENT_AND_DIFFUSE, roadColor);
    glMaterialfv(GL_FRONT, GL_SPECULAR, roadSpec);
    glMaterialf(GL_FRONT, GL_SHININESS, 15.0f);

    glBegin(GL_TRIANGLE_STRIP);
    for (size_t i = 0; i <= track.size(); i++) {
        size_t idx = i % track.size();
        Vec3 p = track[idx];
        Vec3 next = track[(idx + 1) % track.size()];
        Vec3 dir = norm(next - p);
        Vec3 perp(-dir.z, 0, dir.x);

        Vec3 left  = p + perp * (trackWidth * 0.5f);
        Vec3 right = p - perp * (trackWidth * 0.5f);
        left.y  = terrainHeight(left.x,  left.z)  + 0.02f;
        right.y = terrainHeight(right.x, right.z) + 0.02f;

        glNormal3f(0, 1, 0);
        glVertex3f(left.x, left.y, left.z);
        glVertex3f(right.x, right.y, right.z);
    }
    glEnd();

    drawStartLine();

    // Paint markings without lighting
    glDisable(GL_LIGHTING);

    glLineWidth(3.0f);
    glColor3f(0.95f, 0.95f, 0.3f);

    for (int edge = 0; edge < 2; edge++) {
        glBegin(GL_LINE_STRIP);
        for (size_t i = 0; i <= track.size(); i++) {
            size_t idx = i % track.size();
            Vec3 p = track[idx];
            Vec3 next = track[(idx + 1) % track.size()];
            Vec3 dir = norm(next - p);
            Vec3 perp(-dir.z, 0, dir.x);
            Vec3 pt = p + perp * (trackWidth * (edge == 0 ? 0.48f : -0.48f));
            pt.y = terrainHeight(pt.x, pt.z) + 0.15f;
            glVertex3f(pt.x, pt.y, pt.z);
        }
        glEnd();
    }

    // center line
    glColor3f(1.0f, 1.0f, 0.9f);
    glBegin(GL_LINE_STRIP);
    for (size_t i = 0; i < track.size(); i++) {
        Vec3 p = track[i];
        p.y = terrainHeight(p.x, p.z) + 0.15f;
        glVertex3f(p.x, p.y, p.z);
    }
    glEnd();

    glEnable(GL_LIGHTING);
}


void drawTree(const Vec3& pos) {
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glDisable(GL_LIGHTING);

    // Trunk
    glColor3f(0.45f, 0.28f, 0.18f);
    glPushMatrix();
    glTranslatef(0, 2.5f, 0);
    glScalef(0.6f, 5.0f, 0.6f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Leaves - three cone layers
    glColor3f(0.15f, 0.65f, 0.20f);

    glPushMatrix();
    glTranslatef(0, 5.0f, 0);
    glRotatef(-90, 1, 0, 0);
    glutSolidCone(2.5f, 4.0f, 10, 8);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0, 6.5f, 0);
    glRotatef(-90, 1, 0, 0);
    glutSolidCone(2.0f, 3.0f, 10, 8);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0, 7.8f, 0);
    glRotatef(-90, 1, 0, 0);
    glutSolidCone(1.5f, 2.5f, 10, 8);
    glPopMatrix();

    glPopMatrix();
}

void drawWindmill(const Vec3& pos, float rot) {
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glDisable(GL_LIGHTING);

    // Tower
    glColor3f(0.92f, 0.88f, 0.85f);
    glPushMatrix();
    glScalef(2.0f, 12.0f, 2.0f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glTranslatef(0, 6.0f, 2.0f);
    glRotatef(rot, 0, 0, 1);

    // Blades
    glColor3f(0.95f, 0.95f, 0.92f);

    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glRotatef(i * 120, 0, 0, 1);
        glTranslatef(0, 6.0f, 0);
        glScalef(0.4f, 10.0f, 1.8f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glPopMatrix();
}

void drawGrandstand(const Vec3& pos, float rot) {
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glRotatef(rot, 0, 1, 0);
    glDisable(GL_LIGHTING);

    // Structure
    glColor3f(0.65f, 0.65f, 0.68f);
    glPushMatrix();
    glTranslatef(0, 3.0f, 0);
    glScalef(20.0f, 6.0f, 4.0f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Seats - 4 rows with different colors
    float seatColors[][3] = {
        {0.95f, 0.25f, 0.25f},
        {0.25f, 0.35f, 0.95f},
        {0.95f, 0.85f, 0.25f},
        {0.25f, 0.90f, 0.35f}
    };

    for (int row = 0; row < 4; row++) {
        glColor3f(seatColors[row][0], seatColors[row][1], seatColors[row][2]);
        glPushMatrix();
        glTranslatef(0, 1.0f + row * 1.3f, 1.8f);
        glScalef(18.0f, 0.7f, 1.0f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    // Roof
    glColor3f(0.85f, 0.15f, 0.15f);
    glPushMatrix();
    glTranslatef(0, 7.0f, 0);
    glScalef(22.0f, 0.4f, 5.0f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix();
}

void drawSign(const Vec3& pos) {
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glDisable(GL_LIGHTING);

    // Post
    glColor3f(0.35f, 0.22f, 0.18f);
    glPushMatrix();
    glScalef(0.35f, 4.0f, 0.35f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Sign board
    glColor3f(0.15f, 0.75f, 0.25f);
    glTranslatef(0, 2.5f, 0);
    glScalef(3.5f, 2.0f, 0.25f);
    glutSolidCube(1.0f);

    glPopMatrix();
}

void drawProps() {
    for (auto& p : props) {
        if (p.type == 0) drawWindmill(p.pos, bladeRotation + p.rotation);
        else if (p.type == 1) drawSign(p.pos);
        else if (p.type == 2) drawGrandstand(p.pos, p.rotation);
        else if (p.type == 3) drawTree(p.pos);
    }
}

void drawWheel(float steeringAngle, float wheelRotation) {
    glPushMatrix();
    glRotatef(steeringAngle, 0, 1, 0);    // Steer left/right
    glDisable(GL_LIGHTING);

    // Tire (black rubber)
    glColor3f(0.12f, 0.12f, 0.12f);
    glPushMatrix();
    glRotatef(90, 0, 1, 0);  // Orient torus to face sideways
    glRotatef(wheelRotation, 0, 0, 1);  // Roll the tire
    glutSolidTorus(0.15, 0.4, 12, 20);
    glPopMatrix();

    // Rim (silver center disk) - circular to fit tire
    glColor3f(0.70f, 0.70f, 0.72f);
    glPushMatrix();
    glRotatef(90, 0, 1, 0);  // Face sideways same as tire
    glRotatef(wheelRotation, 0, 0, 1);  // Rotate with tire

    // Main rim disk - fits inside tire perfectly
    GLUquadric* quad = gluNewQuadric();
    gluDisk(quad, 0.0, 0.35, 20, 1);  // Radius 0.35 fits inside tire
    gluDeleteQuadric(quad);

    // Center hub cap
    glColor3f(0.85f, 0.85f, 0.87f);
    glutSolidSphere(0.12, 10, 10);

    // Rim spokes (5 spokes)
    glColor3f(0.60f, 0.60f, 0.62f);
    for (int i = 0; i < 5; i++) {
        glPushMatrix();
        glRotatef(i * 72, 0, 0, 1);  // Distribute evenly
        glTranslatef(0, 0.17, 0);
        glScalef(0.05, 0.3, 0.08);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    glPopMatrix();

    glPopMatrix();
}
void drawCar(const Car& c) {
    glPushMatrix();
    glTranslatef(c.pos.x, c.pos.y + 0.5f, c.pos.z);
    glRotatef(c.yaw, 0, 1, 0);
    glDisable(GL_LIGHTING);

    float bodyLen = 4.0f, bodyWidth = 2.0f, bodyHeight = 0.9f;
    float cabinLen = 1.8f, cabinWidth = 1.8f, cabinHeight = 0.8f;
    float wheelX = 1.1f, wheelZ = 1.5f;
    float steerAngle = c.steer * 30.0f;

    // Main body color
    if (c.isPlayer) {
        glColor3f(0.15f, 0.40f, 0.95f);
    } else {
        glColor3f(0.95f, 0.20f, 0.20f);
    }

    // Main body
    glPushMatrix();
    glTranslatef(0, 0, 0);
    glScalef(bodyWidth, bodyHeight, bodyLen);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Hood
    glPushMatrix();
    glTranslatef(0, bodyHeight * 0.3f, bodyLen * 0.4f);
    glRotatef(-12, 1, 0, 0);
    glScalef(bodyWidth, bodyHeight * 0.5f, 1.0f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Cabin (same color as body)
    glPushMatrix();
    glTranslatef(0, bodyHeight/2 + cabinHeight/2, -0.3f);
    glScalef(cabinWidth, cabinHeight, cabinLen);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Spoiler - black
    glColor3f(0.10f, 0.10f, 0.12f);

    // Spoiler support posts (attach from cabin top)
    glPushMatrix();
    glTranslatef(-bodyWidth/2 - 0.1f, bodyHeight/2 + cabinHeight * 0.65f, -bodyLen/2 + 0.1f);
    glScalef(0.12f, cabinHeight * 0.5f, 0.12f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(bodyWidth/2 + 0.1f, bodyHeight/2 + cabinHeight * 0.65f, -bodyLen/2 + 0.1f);
    glScalef(0.12f, cabinHeight * 0.5f, 0.12f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Main spoiler wing (on top of posts)
    glPushMatrix();
    glTranslatef(0, bodyHeight/2 + cabinHeight * 0.9f, -bodyLen/2 + 0.1f);
    glScalef(bodyWidth * 1.3f, 0.12f, 0.7f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Windows - semi-transparent dark blue
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.12f, 0.20f, 0.30f, 0.75f);

    // Front windshield
    glPushMatrix();
    glTranslatef(0, bodyHeight/2 + cabinHeight/2, -0.3f + cabinLen/2);
    glScalef(cabinWidth * 0.9f, cabinHeight * 0.85f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Back windshield
    glPushMatrix();
    glTranslatef(0, bodyHeight/2 + cabinHeight/2, -0.3f - cabinLen/2);
    glScalef(cabinWidth * 0.9f, cabinHeight * 0.85f, 0.08f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Side windows
    glPushMatrix();
    glTranslatef(-cabinWidth/2, bodyHeight/2 + cabinHeight/2, -0.3f);
    glScalef(0.08f, cabinHeight * 0.85f, cabinLen * 0.85f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(cabinWidth/2, bodyHeight/2 + cabinHeight/2, -0.3f);
    glScalef(0.08f, cabinHeight * 0.85f, cabinLen * 0.85f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glDisable(GL_BLEND);

    // Headlights - white/yellow at front
    glColor3f(1.0f, 1.0f, 0.90f);

    glPushMatrix();
    glTranslatef(-bodyWidth/2 + 0.25f, -bodyHeight/2 + 0.3f, bodyLen/2);
    glScalef(0.4f, 0.25f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(bodyWidth/2 - 0.25f, -bodyHeight/2 + 0.3f, bodyLen/2);
    glScalef(0.4f, 0.25f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Tail lights - red at back (brighter when braking)
    float brakeGlow = (c.speed < 0) ? 1.0f : 0.5f;
    glColor3f(brakeGlow, 0.0f, 0.0f);

    glPushMatrix();
    glTranslatef(-bodyWidth/2 + 0.2f, -bodyHeight/2 + 0.3f, -bodyLen/2);
    glScalef(0.35f, 0.25f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(bodyWidth/2 - 0.2f, -bodyHeight/2 + 0.3f, -bodyLen/2);
    glScalef(0.35f, 0.25f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    // Exhaust flames when moving fast
    if (c.speed > 15) {
        glEnable(GL_BLEND);
        glColor4f(1.0f, 0.65f, 0.25f, 0.6f);

        glPushMatrix();
        glTranslatef(-0.5f, -bodyHeight/2 - 0.1f, -bodyLen/2 - 0.4f);
        glutSolidSphere(0.20f, 10, 10);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(0.5f, -bodyHeight/2 - 0.1f, -bodyLen/2 - 0.4f);
        glutSolidSphere(0.20f, 10, 10);
        glPopMatrix();

        glDisable(GL_BLEND);
    }

    // Wheels - positioned to be ON the road, not IN it
    float wheelY = -bodyHeight/2 + 0.35f;  // Changed to positive to lift wheels up

    // Front left wheel
    glPushMatrix();
    glTranslatef(-wheelX, wheelY, wheelZ);
    drawWheel(steerAngle, c.wheelRotation);
    glPopMatrix();

    // Front right wheel
    glPushMatrix();
    glTranslatef(wheelX, wheelY, wheelZ);
    glRotatef(180, 0, 1, 0);
    drawWheel(steerAngle, c.wheelRotation);
    glPopMatrix();

    // Back left wheel
    glPushMatrix();
    glTranslatef(-wheelX, wheelY, -wheelZ);
    drawWheel(0, c.wheelRotation);
    glPopMatrix();

    // Back right wheel
    glPushMatrix();
    glTranslatef(wheelX, wheelY, -wheelZ);
    glRotatef(180, 0, 1, 0);
    drawWheel(0, c.wheelRotation);
    glPopMatrix();

    glPopMatrix();
}


// ============================================================================
// PHYSICS AND GAME LOGIC
// ============================================================================

bool checkCollision(const Vec3& pos, const Vec3& propPos, float propRadius)
{
    float dx = pos.x - propPos.x;
    float dz = pos.z - propPos.z;
    float dist = sqrtf(dx * dx + dz * dz);
    return dist < (propRadius + 1.5f);
}

bool checkCollision(Car& car, const Vec3& railPos, float railRadius)
{
    float dx = car.pos.x - railPos.x;
    float dz = car.pos.z - railPos.z;
    float dist = sqrtf(dx * dx + dz * dz);
    float minDist = railRadius + 1.0f; // tighter than before

    if (dist < minDist)
    {
        // Normalized push-out vector
        float nx = dx / (dist + 0.0001f);
        float nz = dz / (dist + 0.0001f);

        // Push car away from the rail
        float pushStrength = (minDist - dist) * 0.6f;
        car.pos.x += nx * pushStrength;
        car.pos.z += nz * pushStrength;

        // Reduce speed but do not STOP
        car.speed *= 0.65f;

        // Add a bit of lateral slide so car escapes
        car.yaw += (nx * 3.0f);

        return true;
    }

    return false;
}


void applyCarPhysics(Car& c, float dt) {
    float rad = deg2rad(c.yaw);
    Vec3 fwd(sinf(rad), 0, cosf(rad));

    float steerEffect = c.steer * STEER_ANGLE;
    float speedFactor = fminf(fabsf(c.speed) / 50.0f, 1.0f);
    c.yaw += steerEffect * speedFactor * dt;

    c.pos = c.pos + fwd * (c.speed * dt);

    for (auto& p : props) {
        if (checkCollision(c.pos, p.pos, p.radius)) {
            c.pos = c.pos - fwd * (c.speed * dt);
            c.speed *= 0.3f;
            break;
        }
    }


    if (c.speed > 0) {
        c.speed -= FRICTION * dt;
        if (c.speed < 0) c.speed = 0;
    } else if (c.speed < 0) {
        c.speed += FRICTION * dt;
        if (c.speed > 0) c.speed = 0;
    }

    c.pos.y = terrainHeight(c.pos.x, c.pos.z);
    c.wheelRotation += c.speed * dt * 15.0f;
}

void checkLapCompletion(Car& c) {
    if (track.empty()) return;

    float distToStart = len(c.pos - track[0]);

    if (distToStart < trackWidth * 1.5f) {
        if (c.curWp > track.size() / 2 && !c.crossedStart) {
            c.laps++;
            c.crossedStart = true;
            if (c.isPlayer) {
                c.lapStartClock = (float)clock();
                printf("Lap %d completed!\n", c.laps);

                if (c.laps >= TOTAL_LAPS) {
                    gameState = FINISHED;
                    finalTime = (float)(clock() - c.lapStartClock) / CLOCKS_PER_SEC;

                    finalPosition = 1;
                    for (auto& opp : opponents) {
                        if (opp.laps > c.laps || (opp.laps == c.laps && opp.curWp > c.curWp)) {
                            finalPosition++;
                        }
                    }
                }
            }
        }
    } else {
        c.crossedStart = false;
    }
}

void playerInput(float dt) {
    if (!raceStarted) return;

    bool accel = keyState['w'] || keyState['W'] || upA;
    bool brake = keyState['s'] || keyState['S'] || downA;
    bool left = keyState['a'] || keyState['A'] || leftA;
    bool right = keyState['d'] || keyState['D'] || rightA;

    player.steer = 0;
    if (left) player.steer = 1.0f;
    if (right) player.steer = -1.0f;

    if (accel) {
        player.speed += ACCELERATION * dt;
        if (player.speed > MAX_SPEED) player.speed = MAX_SPEED;
    }
    if (brake) {
        player.speed -= BRAKE * dt;
        if (player.speed < -MAX_SPEED * 0.3f) player.speed = -MAX_SPEED * 0.3f;
    }

    applyCarPhysics(player, dt);
    player.curWp = nearestWaypointIdx(player.pos);
    checkLapCompletion(player);
}

void aiStep(Car& ai, float dt)
{
    int wp = ai.curWp;
    int wp1 = (wp + 1) % track.size();
    int wp2 = (wp + 2) % track.size();

    // Forward vectors for curvature calculation
    Vec3 d0 = norm(track[wp1] - track[wp]);
    Vec3 d1 = norm(track[wp2] - track[wp1]);

    // Sign determines left or right turn
    float curve = d0.x * d1.z - d0.z * d1.x;
    float sharp = fabsf(curve);

    Vec3 target;

    // ---- LANE SELECTION ----
    if (sharp < 0.03f) {
        // Straight → center line
        target = centerLine[wp1];
    }
    else {
        if (curve > 0)
            target = leftLine[wp1];     // Turning left → use left invisible line
        else
            target = rightLine[wp1];    // Turning right → use right invisible line
    }
    // -------------------------

    // Steering toward chosen lane
    Vec3 diff = target - ai.pos;
    float desiredYaw = rad2deg(atan2f(diff.x, diff.z));
    float yawDiff = desiredYaw - ai.yaw;

    while (yawDiff > 180) yawDiff -= 360;
    while (yawDiff < -180) yawDiff += 360;

    ai.steer = std::clamp(yawDiff / 28.0f, -1.0f, 1.0f);

    // Speed control
    float baseSpeed = 70.0f;
    float turnSlow = 1.0f - std::min(sharp * 1.8f, 0.6f);
    float targetSpeed = baseSpeed * turnSlow;

    ai.speed += (targetSpeed - ai.speed) * 3.0f * dt;

    // Waypoint switching
    if (len(ai.pos - track[wp1]) < 14.0f)
        ai.curWp = wp1;

    applyCarPhysics(ai, dt);
    checkLapCompletion(ai);
}




// ============================================================================
// TEXT AND UI DRAWING
// ============================================================================

void drawText2D(float x, float y, const char* s) {
    glRasterPos2f(x, y);
    for (size_t i = 0; i < strlen(s); ++i) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, s[i]);
    }
}

void drawLargeText(float x, float y, const char* s) {
    glRasterPos2f(x, y);
    for (size_t i = 0; i < strlen(s); ++i) {
        glutBitmapCharacter(GLUT_BITMAP_TIMES_ROMAN_24, s[i]);
    }
}

void drawMenu() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBegin(GL_QUADS);
    glColor4f(0.02f, 0.05f, 0.12f, 1.0f);
    glVertex2f(0, 0);
    glVertex2f(WINDOW_W, 0);
    glColor4f(0.08f, 0.12f, 0.22f, 1.0f);
    glVertex2f(WINDOW_W, WINDOW_H);
    glVertex2f(0, WINDOW_H);
    glEnd();

    glColor4f(1.0f, 0.75f, 0.0f, 0.3f);
    for (int i = 0; i < 3; i++) {
        glBegin(GL_QUADS);
        glVertex2f(50 + i * 400, 0);
        glVertex2f(200 + i * 400, 0);
        glVertex2f(150 + i * 400, WINDOW_H);
        glVertex2f(0 + i * 400, WINDOW_H);
        glEnd();
    }

    glColor4f(1.0f, 0.85f, 0.0f, 0.15f);
    glBegin(GL_QUADS);
    glVertex2f(WINDOW_W/2 - 350, WINDOW_H - 180);
    glVertex2f(WINDOW_W/2 + 350, WINDOW_H - 180);
    glVertex2f(WINDOW_W/2 + 300, WINDOW_H - 80);
    glVertex2f(WINDOW_W/2 - 300, WINDOW_H - 80);
    glEnd();

    glColor3f(1.0f, 0.90f, 0.10f);
    drawLargeText(WINDOW_W/2 - 180, WINDOW_H - 110, "STREET RACING CHAMPIONSHIP");

    glColor3f(0.7f, 0.7f, 0.7f);
    drawText2D(WINDOW_W/2 - 80, WINDOW_H - 150, "Complete 3 Laps To Win");

    const char* options[] = {"START RACE", "QUIT GAME"};
    for (int i = 0; i < 2; i++) {
        if (i == menuSelection) {
            glColor4f(1.0f, 0.85f, 0.0f, 0.85f);
            glBegin(GL_QUADS);
            glVertex2f(WINDOW_W/2 - 140, WINDOW_H/2 - 45 - i * 90);
            glVertex2f(WINDOW_W/2 + 140, WINDOW_H/2 - 45 - i * 90);
            glVertex2f(WINDOW_W/2 + 140, WINDOW_H/2 - 5 - i * 90);
            glVertex2f(WINDOW_W/2 - 140, WINDOW_H/2 - 5 - i * 90);
            glEnd();
            glColor3f(0.0f, 0.0f, 0.0f);
        } else {
            glColor3f(0.85f, 0.85f, 0.85f);
        }
        drawText2D(WINDOW_W/2 - 75, WINDOW_H/2 - 33 - i * 90, options[i]);
    }

    glColor3f(0.6f, 0.6f, 0.6f);
    drawText2D(WINDOW_W/2 - 190, 100, "Use UP/DOWN arrows, ENTER to select");
}

void drawHUD() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    if (!raceStarted && countdownTimer > 0) {
        char buf[32];
        if (countdownTimer > 1.0f) {
            sprintf(buf, "%d", (int)ceilf(countdownTimer));
        } else {
            sprintf(buf, "GO!");
        }

        glColor3f(0.0f, 0.0f, 0.0f);
        drawLargeText(WINDOW_W/2 - 28, WINDOW_H/2 - 2, buf);
        glColor3f(1.0f, 0.85f, 0.15f);
        drawLargeText(WINDOW_W/2 - 30, WINDOW_H/2, buf);

        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glEnable(GL_DEPTH_TEST);
        return;
    }

    char buf[128];
    int displaySpeed = (int)fabsf(player.speed);

    int panelW = 190, panelH = 110;
    int panelX = 20, panelY = WINDOW_H - panelH - 20;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.7f);
    glBegin(GL_QUADS);
    glVertex2f(panelX, panelY);
    glVertex2f(panelX + panelW, panelY);
    glVertex2f(panelX + panelW, panelY + panelH);
    glVertex2f(panelX, panelY + panelH);
    glEnd();

    float speedPercent = fabsf(player.speed) / MAX_SPEED;
    int barW = (int)(160 * speedPercent);

    float r = speedPercent < 0.5f ? 0.25f : 0.25f + (speedPercent - 0.5f) * 1.5f;
    float g = speedPercent < 0.5f ? 0.85f : 0.85f - (speedPercent - 0.5f) * 1.4f;

    glColor4f(r, g, 0.15f, 0.85f);
    glBegin(GL_QUADS);
    glVertex2f(panelX + 15, panelY + 18);
    glVertex2f(panelX + 15 + barW, panelY + 18);
    glVertex2f(panelX + 15 + barW, panelY + 40);
    glVertex2f(panelX + 15, panelY + 40);
    glEnd();
    glDisable(GL_BLEND);

    sprintf(buf, "%d", displaySpeed);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawLargeText(panelX + 25, panelY + 60, buf);
    glColor3f(0.85f, 0.85f, 0.85f);
    drawText2D(panelX + 85, panelY + 60, "km/h");

    sprintf(buf, "LAP %d/%d", player.laps + 1, TOTAL_LAPS);
    glColor3f(1.0f, 0.95f, 0.45f);
    drawText2D(WINDOW_W/2 - 55, WINDOW_H - 45, buf);

    float lapTime = (float)(clock() - player.lapStartClock) / CLOCKS_PER_SEC;
    sprintf(buf, "TIME: %.2f", lapTime);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(WINDOW_W/2 - 65, WINDOW_H - 75, buf);

    int position = 1;
    for (auto& opp : opponents) {
        if (opp.laps > player.laps || (opp.laps == player.laps && opp.curWp > player.curWp)) {
            position++;
        }
    }

    sprintf(buf, "POSITION: %d/%d", position, (int)opponents.size() + 1);
    glColor3f(0.35f, 1.0f, 0.35f);
    drawText2D(WINDOW_W - 230, WINDOW_H - 45, buf);

    int mmW = 210, mmH = 210;
    int mx = WINDOW_W - mmW - 20, my = 20;

    glEnable(GL_BLEND);
    glColor4f(0.0f, 0.0f, 0.0f, 0.75f);
    glBegin(GL_QUADS);
    glVertex2f(mx, my);
    glVertex2f(mx + mmW, my);
    glVertex2f(mx + mmW, my + mmH);
    glVertex2f(mx, my + mmH);
    glEnd();

    glColor4f(1.0f, 0.95f, 0.3f, 0.85f);
    glLineWidth(2.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(mx, my);
    glVertex2f(mx + mmW, my);
    glVertex2f(mx + mmW, my + mmH);
    glVertex2f(mx, my + mmH);
    glEnd();
    glDisable(GL_BLEND);

    float minx = 1e9f, minz = 1e9f, maxx = -1e9f, maxz = -1e9f;
    for (auto& p : track) {
        minx = fminf(minx, p.x);
        maxx = fmaxf(maxx, p.x);
        minz = fminf(minz, p.z);
        maxz = fmaxf(maxz, p.z);
    }

    float sx = (maxx - minx) > 0 ? (mmW - 25) / (maxx - minx) : 1.0f;
    float sz = (maxz - minz) > 0 ? (mmH - 25) / (maxz - minz) : 1.0f;
    float smin = fminf(sx, sz);

    glColor3f(0.75f, 0.75f, 0.75f);
    glLineWidth(3.5f);
    glBegin(GL_LINE_LOOP);
    for (auto& p : track) {
        float tx = mx + 12 + (p.x - minx) * smin;
        float tz = my + 12 + (p.z - minz) * smin;
        glVertex2f(tx, tz);
    }
    glEnd();

    auto drawDot = [&](const Vec3& pt, float r, float R, float G, float B) {
        float tx = mx + 12 + (pt.x - minx) * smin;
        float tz = my + 12 + (pt.z - minz) * smin;
        glColor3f(R, G, B);
        glBegin(GL_POLYGON);
        for (int i = 0; i < 10; i++) {
            float angle = i * 2.0f * M_PI / 10.0f;
            glVertex2f(tx + r * cosf(angle), tz + r * sinf(angle));
        }
        glEnd();
    };

    drawDot(player.pos, 6, 0.25f, 0.95f, 0.25f);
    for (auto& a : opponents) {
        drawDot(a.pos, 5, 0.95f, 0.25f, 0.25f);
    }

    glColor3f(0.65f, 0.65f, 0.65f);
    drawText2D(22, 45, "WASD/Arrows: Drive | C: Camera | P: Pause | R: Reset");

    glEnable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_LIGHTING);
};

// ============================================================================
// MAIN DISPLAY AND UPDATE
// ============================================================================

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (gameState == MENU) {
        drawMenu();
        glutSwapBuffers();
        return;
    }

    if (gameState == FINISHED) {
        drawFinishScreen();
        glutSwapBuffers();
        return;
    }

    glEnable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(70.0, (double)WINDOW_W / WINDOW_H, 0.1, 2500.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    Vec3 center = player.pos + Vec3(0, 1.2f, 0);
    float rad = deg2rad(player.yaw);
    Vec3 cam;

    if (camMode == 0) {
        Vec3 behind(sinf(rad), 0, cosf(rad));
        cam = player.pos + Vec3(0, camHeight, 0) - behind * camDist;
    } else if (camMode == 1) {
        Vec3 right(-cosf(rad), 0, sinf(rad));
        cam = player.pos + Vec3(0, 4.0f, 0) + right * 12.0f;
    } else if (camMode == 2) {
        Vec3 left(cosf(rad), 0, -sinf(rad));
        cam = player.pos + Vec3(0, 4.0f, 0) + left * 12.0f;
    } else if (camMode == 3) {
        Vec3 fwd(sinf(rad), 0, cosf(rad));
        cam = player.pos + Vec3(0, 1.8f, 0) + fwd * 0.5f;
        center = player.pos + fwd * 12.0f + Vec3(0, 1.8f, 0);
    } else {
        Vec3 fwd(sinf(rad), 0, cosf(rad));
        cam = player.pos + Vec3(0, 2.5f, 0) + fwd * 2.5f;
        center = player.pos - fwd * 25.0f + Vec3(0, 1.2f, 0);
    }

    float groundY = terrainHeight(cam.x, cam.z);
    if (cam.y < groundY + 2.5f) cam.y = groundY + 2.5f;

    gluLookAt(cam.x, cam.y, cam.z, center.x, center.y, center.z, 0, 1, 0);

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    GLfloat lp[] = {sunPos.x, sunPos.y, sunPos.z, 1.0f};
    GLfloat ld[] = {1.0f, 0.98f, 0.90f, 1.0f};
    GLfloat la[] = {0.45f, 0.45f, 0.50f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lp);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, ld);
    glLightfv(GL_LIGHT0, GL_AMBIENT, la);

    drawSky();
    drawSun();
    drawTerrain();
    drawClouds();
    drawRoad();
    drawGuardRails();
    drawProps();

    for (auto& a : opponents) {
        drawCar(a);
    }
    drawCar(player);

    if (gameState == PAUSED) {
        drawPauseMenu();
    } else {
        drawHUD();
    }

    glutSwapBuffers();
}

void update() {
    if (gameState == MENU || gameState == FINISHED) {
        glutPostRedisplay();
        return;
    }

    if (gameState != RACING) {
        glutPostRedisplay();
        return;
    }

    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastT) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;
    lastT = now;

    if (countdownTimer > 0) {
        countdownTimer -= dt;
        if (countdownTimer <= 0) {
            raceStarted = true;
        }
    }

    playerInput(dt);

    if (raceStarted) {
        for (size_t i = 0; i < opponents.size(); ++i) {
            aiStep(opponents[i], dt);
        }
    }

    for (auto& c : clouds) {
        c.pos.x += 2.5f * dt;
        if (c.pos.x > 1200) c.pos.x = -1200;
    }

    bladeRotation += 45.0f * dt;
    if (bladeRotation > 360.0f) bladeRotation -= 360.0f;

    glutPostRedisplay();
}

// ============================================================================
// INPUT HANDLERS
// ============================================================================

void resetRace() {
    if (!track.empty()) {
        Vec3 startPos = track[0];
        Vec3 nextPos = track[1];
        Vec3 dir = norm(nextPos - startPos);

        player.pos = startPos - dir * 3.0f;
        player.pos.y = terrainHeight(player.pos.x, player.pos.z);
        player.yaw = rad2deg(atan2f(dir.x, dir.z));
        player.speed = 0;
        player.laps = 0;
        player.curWp = 0;
        player.wheelRotation = 0;
        player.lapStartClock = (float)clock();
        player.crossedStart = false;

        raceStarted = false;
        countdownTimer = 3.0f;

        for (size_t i = 0; i < opponents.size(); ++i) {
            int row = (i / 2) + 1;
            int col = i % 2;
            Vec3 perp(-dir.z, 0, dir.x);

            opponents[i].pos = startPos - dir * (3.0f + row * 5.0f) + perp * (col == 0 ? -3.0f : 3.0f);
            opponents[i].pos.y = terrainHeight(opponents[i].pos.x, opponents[i].pos.z);
            opponents[i].yaw = player.yaw;
            opponents[i].speed = 0;
            opponents[i].curWp = 0;
            opponents[i].laps = 0;
            opponents[i].wheelRotation = 0;
            opponents[i].crossedStart = false;
        }
    }
}

void keyDown(unsigned char key, int x, int y) {
    if (gameState == MENU) {
        if (key == 13 || key == '\r') {
            if (menuSelection == 0) {
                gameState = RACING;
                resetRace();
                lastT = glutGet(GLUT_ELAPSED_TIME);
            } else {
                exit(0);
            }
        }
        return;
    }

    if (gameState == FINISHED) {
        if (key == 13 || key == '\r') {
            if (menuSelection == 0) {
                gameState = RACING;
                resetRace();
                menuSelection = 0;
                lastT = glutGet(GLUT_ELAPSED_TIME);
            } else {
                gameState = MENU;
                menuSelection = 0;
            }
        }
        return;
    }

    if (gameState == PAUSED) {
        if (key == 13 || key == '\r') {
            if (menuSelection == 0) {
                gameState = RACING;
                menuSelection = 0;
                lastT = glutGet(GLUT_ELAPSED_TIME);
            } else if (menuSelection == 1) {
                gameState = RACING;
                resetRace();
                menuSelection = 0;
                lastT = glutGet(GLUT_ELAPSED_TIME);
            } else {
                gameState = MENU;
                menuSelection = 0;
            }
        }
        return;
    }

    keyState[(unsigned char)key] = true;

    if (key == 27) exit(0);

    if (key == 'p' || key == 'P') {
        gameState = PAUSED;
        menuSelection = 0;
    }

    if (key == 'r' || key == 'R') {
        resetRace();
    }

    if (key == 'c' || key == 'C') {
        camMode = (camMode + 1) % 5;
    }
}

void keyUp(unsigned char key, int x, int y) {
    keyState[(unsigned char)key] = false;
}

void specialDown(int k, int x, int y) {
    if (gameState == MENU || gameState == PAUSED) {
        if (k == GLUT_KEY_UP) {
            menuSelection--;
            if (menuSelection < 0) {
                menuSelection = (gameState == MENU) ? 1 : 2;
            }
        }
        if (k == GLUT_KEY_DOWN) {
            menuSelection++;
            if (menuSelection > ((gameState == MENU) ? 1 : 2)) {
                menuSelection = 0;
            }
        }
        return;
    }

    if (gameState == FINISHED) {
        if (k == GLUT_KEY_UP) {
            menuSelection--;
            if (menuSelection < 0) menuSelection = 1;
        }
        if (k == GLUT_KEY_DOWN) {
            menuSelection++;
            if (menuSelection > 1) menuSelection = 0;
        }
        return;
    }

    if (k == GLUT_KEY_LEFT) leftA = true;
    if (k == GLUT_KEY_RIGHT) rightA = true;
    if (k == GLUT_KEY_UP) upA = true;
    if (k == GLUT_KEY_DOWN) downA = true;
}

void specialUp(int k, int x, int y) {
    if (k == GLUT_KEY_LEFT) leftA = false;
    if (k == GLUT_KEY_RIGHT) rightA = false;
    if (k == GLUT_KEY_UP) upA = false;
    if (k == GLUT_KEY_DOWN) downA = false;
}

// ============================================================================
// INITIALIZATION AND MAIN
// ============================================================================



void initGame() {
    srand((unsigned int)time(NULL));
    memset(keyState, 0, sizeof(keyState));

    makeTrack(60, 260.0f);
    centerLine.clear();
leftLine.clear();
rightLine.clear();

for (int i = 0; i < track.size(); i++) {
    Vec3 p0 = track[i];
    Vec3 p1 = track[(i + 1) % track.size()];
    Vec3 dir = norm(p1 - p0);
    Vec3 perp(-dir.z, 0, dir.x);

    centerLine.push_back(p0);
    leftLine.push_back(p0 + perp * (trackWidth * 0.15f));   // closer
    rightLine.push_back(p0 - perp * (trackWidth * 0.15f));  // closer
}



    if (track.empty()) return;

    Vec3 startPos = track[0];
    Vec3 nextPos = track[1];
    Vec3 dir = norm(nextPos - startPos);

    player.pos = startPos - dir * 3.0f;
    player.pos.y = terrainHeight(player.pos.x, player.pos.z);
    player.yaw = rad2deg(atan2f(dir.x, dir.z));
    player.speed = 0;
    player.isPlayer = true;
    player.lapStartClock = (float)clock();
    player.wheelRotation = 0;
    player.crossedStart = false;

    opponents.clear();
    for (int i = 0; i < 1; i++) {
        Car a;
        int row = (i / 2) + 1;
        int col = i % 2;
        Vec3 perp(-dir.z, 0, dir.x);

        a.pos = startPos - dir * (3.0f + row * 5.0f) + perp * (col == 0 ? -3.0f : 3.0f);
        a.pos.y = terrainHeight(a.pos.x, a.pos.z);
        a.yaw = player.yaw;
        a.speed = 0;
        a.curWp = 0;
        a.isPlayer = false;
        a.wheelRotation = 0;
        a.crossedStart = false;
        a.aiSpeedMultiplier = 0.7f + (rand() % 60) / 100.0f;
        a.aiAggressiveness = 0.8f + (rand() % 40) / 100.0f;
        opponents.push_back(a);
    }

    spawnProps();
    initClouds();

    lastT = glutGet(GLUT_ELAPSED_TIME);

    printf("\n========================================\n");
    printf("   STREET RACING CHAMPIONSHIP\n");
    printf("========================================\n");
    printf("\nCONTROLS:\n");
    printf("  MENU:\n");
    printf("    Up/Down - Navigate\n");
    printf("    Enter   - Select\n");
    printf("\n  RACING:\n");
    printf("    W/Up    - Accelerate\n");
    printf("    S/Down  - Brake/Reverse\n");
    printf("    A/Left  - Turn Left\n");
    printf("    D/Right - Turn Right\n");
    printf("    C       - Cycle Camera (5 views)\n");
    printf("    P       - Pause\n");
    printf("    R       - Reset Race\n");
    printf("    ESC     - Quit\n");
    printf("\nOBJECTIVE: Complete 3 laps and win!\n");
    printf("========================================\n\n");
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutCreateWindow("Street Racing Championship");

    glutDisplayFunc(display);
    glutIdleFunc(update);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutSpecialFunc(specialDown);
    glutSpecialUpFunc(specialUp);

    glClearColor(0.55f, 0.75f, 0.92f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
   // glEnable(GL_NORMALIZE);
   // glEnable(GL_COLOR_MATERIAL);
    //glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glDisable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    initGame();
    glutMainLoop();
    return 0;
}

void drawPauseMenu() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    glColor4f(0.0f, 0.0f, 0.0f, 0.75f);
    glVertex2f(0, 0);
    glVertex2f(WINDOW_W, 0);
    glVertex2f(WINDOW_W, WINDOW_H);
    glVertex2f(0, WINDOW_H);
    glEnd();

    glColor3f(1.0f, 0.75f, 0.20f);
    drawLargeText(WINDOW_W/2 - 75, WINDOW_H - 140, "PAUSED");

    const char* options[] = {"RESUME", "RESTART", "MAIN MENU"};
    for (int i = 0; i < 3; i++) {
        if (i == menuSelection) {
            glColor4f(1.0f, 0.90f, 0.0f, 0.8f);
            glBegin(GL_QUADS);
            glVertex2f(WINDOW_W/2 - 120, WINDOW_H/2 + 45 - i * 70);
            glVertex2f(WINDOW_W/2 + 120, WINDOW_H/2 + 45 - i * 70);
            glVertex2f(WINDOW_W/2 + 120, WINDOW_H/2 + 85 - i * 70);
            glVertex2f(WINDOW_W/2 - 120, WINDOW_H/2 + 85 - i * 70);
            glEnd();
            glColor3f(0.0f, 0.0f, 0.0f);
        } else {
            glColor3f(0.85f, 0.85f, 0.85f);
        }
        drawText2D(WINDOW_W/2 - 75, WINDOW_H/2 + 58 - i * 70, options[i]);
    }

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void drawFinishScreen() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    glColor4f(0.0f, 0.0f, 0.0f, 0.85f);
    glVertex2f(0, 0);
    glVertex2f(WINDOW_W, 0);
    glVertex2f(WINDOW_W, WINDOW_H);
    glVertex2f(0, WINDOW_H);
    glEnd();

    if (finalPosition == 1) {
        glColor3f(1.0f, 0.85f, 0.0f);
        drawLargeText(WINDOW_W/2 - 120, WINDOW_H - 120, "RACE WON!");
    } else {
        glColor3f(0.85f, 0.35f, 0.25f);
        drawLargeText(WINDOW_W/2 - 140, WINDOW_H - 120, "RACE FINISHED");
    }

    char buf[128];
    sprintf(buf, "Final Position: %d / %d", finalPosition, (int)opponents.size() + 1);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText2D(WINDOW_W/2 - 130, WINDOW_H/2 + 80, buf);

    sprintf(buf, "Final Time: %.2f seconds", finalTime);
    drawText2D(WINDOW_W/2 - 130, WINDOW_H/2 + 40, buf);

    const char* options[] = {"RESTART RACE", "MAIN MENU"};
    for (int i = 0; i < 2; i++) {
        if (i == menuSelection) {
            glColor4f(1.0f, 0.90f, 0.0f, 0.8f);
            glBegin(GL_QUADS);
            glVertex2f(WINDOW_W/2 - 120, WINDOW_H/2 - 30 - i * 70);
            glVertex2f(WINDOW_W/2 + 120, WINDOW_H/2 - 30 - i * 70);
            glVertex2f(WINDOW_W/2 + 120, WINDOW_H/2 + 10 - i * 70);
            glVertex2f(WINDOW_W/2 - 120, WINDOW_H/2 + 10 - i * 70);
            glEnd();
            glColor3f(0.0f, 0.0f, 0.0f);
        } else {
            glColor3f(0.85f, 0.85f, 0.85f);
        }
        drawText2D(WINDOW_W/2 - 95, WINDOW_H/2 - 17 - i * 70, options[i]);
    }

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}
