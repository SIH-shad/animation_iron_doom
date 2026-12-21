// ============================================================
//  animation_iron_doom  -  v3 : full armor (chest, legs, arms, back, helmet) falls and locks onto the hero
//  Plain fixed-function OpenGL + GLUT (works in Code::Blocks / freeglut)
//
//  Controls:  SPACE pause/play   R restart   LEFT/RIGHT scrub 0.5s   ESC quit
// ============================================================
#include <GL/glut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// ---------------- global clock (the "timeline") ----------------
static float gTime = 0.0f;        // seconds since the animation started
static bool  gPaused = false;
static int   gLastMs = 0;
static int   gW = 1280, gH = 720;

// headless screenshot mode:  main --shot <seconds> <file.ppm>
static bool  gShot = false;
static char  gShotFile[256] = "";

// ---------------- small helpers ----------------
static float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// tiny deterministic random so rubble is the same every frame
static unsigned gSeed = 1;
static float rnd() {
    gSeed = gSeed * 1664525u + 1013904223u;
    return (gSeed >> 8) / 16777216.0f;          // 0..1
}

// ---------------- ground height (ruined, cratered) ----------------
static float hash2(int x, int z) {
    unsigned h = (unsigned)(x * 374761393 + z * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
static float smooth(float t) { return t * t * (3 - 2 * t); }
static float valueNoise(float x, float z) {
    int xi = (int)floorf(x), zi = (int)floorf(z);
    float fx = smooth(x - xi), fz = smooth(z - zi);
    float a = hash2(xi, zi),     b = hash2(xi + 1, zi);
    float c = hash2(xi, zi + 1), d = hash2(xi + 1, zi + 1);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fz);
}
static float groundH(float x, float z) {
    float r = sqrtf(x * x + z * z);
    float flat = clamp01((r - 2.5f) / 3.0f);               // flat platform under the hero
    float h = (valueNoise(x * 0.35f, z * 0.35f) - 0.5f) * 0.9f
            + (valueNoise(x * 1.3f,  z * 1.3f)  - 0.5f) * 0.25f;
    // two big craters
    float c1 = sqrtf((x - 9) * (x - 9) + (z + 6) * (z + 6));
    float c2 = sqrtf((x + 11) * (x + 11) + (z - 8) * (z - 8));
    if (c1 < 4.5f) h -= (1 - c1 / 4.5f) * 1.2f;
    if (c2 < 5.5f) h -= (1 - c2 / 5.5f) * 1.5f;
    return h * flat;
}

// ---------------- scene pieces ----------------
static void drawGround() {
    const float S = 90.0f, step = 1.5f;
    glColor3f(0.30f, 0.25f, 0.21f);
    for (float z = -S; z < S; z += step) {
        glBegin(GL_TRIANGLE_STRIP);
        for (float x = -S; x <= S; x += step) {
            for (int k = 0; k < 2; k++) {
                float zz = z + k * step;
                float hC = groundH(x, zz);
                float dx = groundH(x + 0.3f, zz) - groundH(x - 0.3f, zz);
                float dz = groundH(x, zz + 0.3f) - groundH(x, zz - 0.3f);
                glNormal3f(-dx, 0.6f, -dz);
                float shade = 0.85f + 0.3f * valueNoise(x * 0.8f, zz * 0.8f);
                glColor3f(0.30f * shade, 0.25f * shade, 0.21f * shade);
                glVertex3f(x, hC, zz);
            }
        }
        glEnd();
    }
}

static void drawRubble() {
    gSeed = 12345;
    for (int i = 0; i < 140; i++) {
        float ang = rnd() * 6.2831f;
        float rad = 4.0f + rnd() * 40.0f;
        float x = cosf(ang) * rad, z = sinf(ang) * rad;
        float s = 0.15f + rnd() * rnd() * 0.9f;             // mostly small, a few big chunks
        float g = 0.25f + rnd() * 0.2f;
        glPushMatrix();
        glTranslatef(x, groundH(x, z) + s * 0.3f, z);
        glRotatef(rnd() * 360, 0, 1, 0);
        glRotatef(rnd() * 40 - 20, 1, 0, 0);
        glScalef(s * (1 + rnd()), s * (0.5f + rnd()), s * (1 + rnd()));
        glColor3f(g, g * 0.95f, g * 0.9f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
    // a few broken building pillars in the distance
    for (int i = 0; i < 9; i++) {
        float ang = rnd() * 6.2831f;
        float rad = 22.0f + rnd() * 25.0f;
        float x = cosf(ang) * rad, z = sinf(ang) * rad;
        float h = 4.0f + rnd() * 9.0f;
        glPushMatrix();
        glTranslatef(x, groundH(x, z) + h * 0.5f - 0.3f, z);
        glRotatef(rnd() * 15 - 7, 1, 0, 1);
        glScalef(1.6f + rnd() * 2, h, 1.6f + rnd() * 2);
        glColor3f(0.22f, 0.21f, 0.22f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
}

// one limb / body block, centred on (x,y,z)
static void box(float x, float y, float z, float w, float h, float d) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(w, h, d);
    glutSolidCube(1.0);
    glPopMatrix();
}

// The bare dummy human (no armor yet). Feet on y=0, about 1.8 tall.
static void drawDummy(float t) {
    float bob = 0.012f * sinf(t * 2.0f);                    // breathing
    glPushMatrix();
    glTranslatef(0, bob, 0);
    glColor3f(0.62f, 0.65f, 0.72f);                          // light grey dummy (armor will go over it)
    box(-0.12f, 0.45f, 0, 0.16f, 0.90f, 0.18f);              // left leg
    box( 0.12f, 0.45f, 0, 0.16f, 0.90f, 0.18f);              // right leg
    box(0, 1.00f, 0, 0.40f, 0.20f, 0.22f);                   // hips
    box(0, 1.35f, 0, 0.44f, 0.50f, 0.24f);                   // torso
    box(-0.30f, 1.35f, 0, 0.12f, 0.55f, 0.14f);              // left arm
    box( 0.30f, 1.35f, 0, 0.12f, 0.55f, 0.14f);              // right arm
    glPushMatrix();                                          // head
    glTranslatef(0, 1.72f, 0);
    glutSolidSphere(0.12, 20, 14);
    glPopMatrix();
    glPopMatrix();
}


// ---------------- v3 : the armor pieces (chest, legs, arms, back, helmet) ----------------
enum { P_CHEST, P_LEG, P_ARM, P_BACK, P_HELM };
struct Piece {
    int   kind;  float side;          // side: -1 left, +1 right, 0 centre
    float ax, ay, az;                 // where it ends up on the hero
    float t0, ta, t1;                 // starts falling, free-fall ends, locks on
    float yStart, amp, phase, rad;    // sky height, spiral size, spiral phase, glow size
    int   group;                      // pieces of one group fall together
};
static const Piece PIECES[] = {
    {P_CHEST,  0,  0.00f, 1.35f,  0.00f,   0.4f, 1.6f, 2.2f,  32, 3.0f, 0.0f, 1.0f, 0},
    {P_LEG,   -1, -0.12f, 0.45f,  0.00f,   2.7f, 3.4f, 3.9f,  16, 2.5f, 0.0f, 0.8f, 1},
    {P_LEG,    1,  0.12f, 0.45f,  0.00f,   2.7f, 3.4f, 3.9f,  16, 2.5f, 3.1f, 0.8f, 1},
    {P_ARM,   -1, -0.30f, 1.35f,  0.00f,   4.2f, 4.8f, 5.2f,  14, 2.5f, 1.0f, 0.7f, 2},
    {P_ARM,    1,  0.30f, 1.35f,  0.00f,   4.2f, 4.8f, 5.2f,  14, 2.5f, 4.1f, 0.7f, 2},
    {P_BACK,   0,  0.00f, 1.38f, -0.17f,   5.5f, 6.0f, 6.4f,  12, 3.0f, 2.0f, 0.8f, 3},
    {P_HELM,   0,  0.00f, 1.72f,  0.00f,   6.7f, 7.2f, 7.7f,  12, 2.5f, 0.5f, 0.7f, 4},
};
static const int NPIECES = sizeof(PIECES) / sizeof(PIECES[0]);
static const int NGROUPS = 5;
static const float CH_Y  = 1.35f;                                // torso height

// the heart lights up when the chest locks; the visor when the helmet locks
static float heartGlow(float t) { return smooth(clamp01((t - PIECES[0].t1) / 0.6f)); }
static float visorGlow(float t) { return smooth(clamp01((t - PIECES[6].t1) / 0.6f)); }

static void piecePose(const Piece& P, float t, float* x, float* y, float* z, float* spin, float* tilt) {
    float p  = clamp01((t - P.t0) / (P.t1 - P.t0));
    float tA = clamp01((t - P.t0) / (P.ta - P.t0));
    float tB = clamp01((t - P.ta) / (P.t1 - P.ta));
    float yMid = P.ay + 3.65f;
    float yA = P.yStart - (P.yStart - yMid) * tA * tA;           // gravity
    float yB = yMid - (yMid - P.ay) * (1 - powf(1 - tB, 3.0f));  // magnet braking
    *y = (t < P.ta) ? yA : yB;
    float amp = P.amp * powf(1 - p, 1.5f);                       // drifts in on a spiral
    *x = P.ax + amp * sinf(p * 6.0f + P.phase);
    *z = P.az + amp * cosf(p * 6.0f + P.phase);
    *spin = 540.0f * (1 - p) * (1 - p) * (P.side == 0 ? 1.0f : P.side);
    *tilt = 40.0f * (1 - p);
}

static void setWhite() { glColor3f(0.90f, 0.92f, 0.96f); }
static void setCyan()  { glColor3f(0.10f, 0.65f, 0.80f); }

static void drawChestPlate(float t) {
    setWhite();
    box(0, 0, 0, 0.52f, 0.54f, 0.30f);
    box(0, 0.30f, 0, 0.30f, 0.06f, 0.20f);                       // collar
    setCyan();
    box(0, 0.17f, 0.155f, 0.46f, 0.05f, 0.02f);
    box(0, -0.20f, 0.155f, 0.40f, 0.05f, 0.02f);
    box(-0.17f, 0, 0.155f, 0.03f, 0.40f, 0.02f);
    box( 0.17f, 0, 0.155f, 0.03f, 0.40f, 0.02f);
    setWhite();                                                  // shoulder pads
    for (int s = -1; s <= 1; s += 2) {
        glPushMatrix();
        glTranslatef(0.31f * s, 0.24f, 0);
        glScalef(0.9f, 0.7f, 1.0f);
        glutSolidSphere(0.14, 16, 12);
        glPopMatrix();
    }
    // glowing diamond heart: dim while falling, bright and steady after the lock
    glColor3f(0.12f, 0.14f, 0.18f);                              // dark recess behind the heart
    box(0, 0.03f, 0.157f, 0.19f, 0.24f, 0.015f);
    glDisable(GL_LIGHTING);
    float gl = heartGlow(t);
    float inten = 0.35f + 0.65f * gl;
    glColor3f(0.10f * inten, 0.85f * inten, 1.0f * inten);
    glPushMatrix();
    glTranslatef(0, 0.03f, 0.18f);
    float gs = 1.0f + 0.5f * gl;
    glScalef(0.065f * gs, 0.095f * gs, 0.04f * gs);
    glutSolidOctahedron();
    glPopMatrix();
    glEnable(GL_LIGHTING);
}

static void drawLegPlate() {                                     // origin = middle of the leg
    setWhite();
    box(0,  0.22f, 0,     0.21f, 0.42f, 0.23f);                  // thigh
    box(0, -0.18f, 0,     0.19f, 0.38f, 0.21f);                  // shin
    box(0, -0.39f, 0.04f, 0.22f, 0.14f, 0.30f);                  // boot
    setCyan();
    box(0,  0.00f, 0,      0.25f, 0.05f, 0.25f);                 // knee ring
    box(0,  0.22f, 0.12f,  0.04f, 0.34f, 0.02f);                 // thigh stripe
    box(0, -0.43f, 0.04f,  0.23f, 0.04f, 0.31f);                 // boot trim
}
static void drawArmPlate() {                                     // origin = middle of the arm
    setWhite();
    box(0,  0.14f, 0, 0.16f, 0.25f, 0.18f);                      // upper arm
    box(0, -0.11f, 0, 0.15f, 0.22f, 0.17f);                      // forearm
    setCyan();
    box(0,  0.00f, 0, 0.17f, 0.04f, 0.19f);                      // elbow ring
    box(0, -0.25f, 0, 0.14f, 0.11f, 0.16f);                      // hand gauntlet
    box(0,  0.14f, 0.095f, 0.03f, 0.20f, 0.015f);                // stripe
}
static void drawBackPlate() {                                    // origin = middle of the back
    setWhite();
    box(0, 0, 0, 0.46f, 0.52f, 0.10f);
    setCyan();
    box(0, 0, -0.055f, 0.06f, 0.46f, 0.02f);
    box(-0.12f, -0.27f, -0.06f, 0.08f, 0.12f, 0.08f);            // thruster nubs
    box( 0.12f, -0.27f, -0.06f, 0.08f, 0.12f, 0.08f);
}
static void drawHelmet(float t) {                                // origin = middle of the head
    setWhite();
    glPushMatrix(); glScalef(1.0f, 1.12f, 1.05f); glutSolidSphere(0.145, 20, 14); glPopMatrix();
    box(0, -0.085f, 0.03f, 0.17f, 0.08f, 0.14f);                 // jaw
    setCyan();
    box(0, 0.14f, -0.01f, 0.035f, 0.07f, 0.16f);                 // crest
    box(-0.145f, 0, 0, 0.03f, 0.07f, 0.08f);                     // ear plates
    box( 0.145f, 0, 0, 0.03f, 0.07f, 0.08f);
    glDisable(GL_LIGHTING);                                      // visor: dim, then steady glow
    float g = 0.25f + 0.75f * visorGlow(t);
    glColor3f(0.5f * g, 0.95f * g, 1.0f * g);
    box(0, 0.02f, 0.128f, 0.19f, 0.045f, 0.03f);
    glEnable(GL_LIGHTING);
}

static void drawPieces(float t) {
    for (int i = 0; i < NPIECES; i++) {
        const Piece& P = PIECES[i];
        if (t < P.t0) continue;
        float x, y, z, sp, ti;
        piecePose(P, t, &x, &y, &z, &sp, &ti);
        glPushMatrix();
        glTranslatef(x, y, z);
        glRotatef(sp, 0, 1, 0);
        glRotatef(ti, 1, 0, 0);
        switch (P.kind) {
            case P_CHEST: drawChestPlate(t); break;
            case P_LEG:   drawLegPlate();    break;
            case P_ARM:   drawArmPlate();    break;
            case P_BACK:  drawBackPlate();   break;
            case P_HELM:  drawHelmet(t);     break;
        }
        glPopMatrix();
    }
}

// glow, trails, lock-on flashes, heart and visor halos (additive, drawn last)
static void drawPiecesFX(float t) {
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    for (int i = 0; i < NPIECES; i++) {
        const Piece& P = PIECES[i];
        float x, y, z, sp, ti;
        piecePose(P, t, &x, &y, &z, &sp, &ti);
        if (t > P.t0 && t < P.t1) {                              // falling: halo + trail
            for (int k = 1; k <= 3; k++) {
                glColor4f(0.3f, 0.8f, 1.0f, 0.10f);
                glPushMatrix(); glTranslatef(x, y, z);
                glutSolidSphere((0.35 + 0.22 * k) * P.rad, 16, 12);
                glPopMatrix();
            }
            glLineWidth(4);
            glBegin(GL_LINE_STRIP);
            for (int k = 0; k <= 30; k++) {
                float tt = t - k * 0.025f;
                if (tt < P.t0) break;
                float a, b, c, d, e; piecePose(P, tt, &a, &b, &c, &d, &e);
                glColor4f(0.4f, 0.9f, 1.0f, 0.9f * (1 - k / 30.0f));
                glVertex3f(a, b, c);
            }
            glEnd();
        }
        if (t >= P.t1 && t < P.t1 + 0.7f) {                      // lock-on flash + ring
            float k = 1 - (t - P.t1) / 0.7f;
            float big = (P.kind == P_HELM) ? 1.5f : 1.0f;
            glColor4f(0.7f, 0.95f, 1.0f, 0.55f * k);
            glPushMatrix(); glTranslatef(P.ax, P.ay, P.az);
            glutSolidSphere((0.3 + (1 - k) * 1.4) * P.rad * big, 20, 14);
            glPopMatrix();
            glColor4f(0.5f, 0.9f, 1.0f, 0.9f * k);
            glPushMatrix(); glTranslatef(P.ax, P.ay, P.az); glRotatef(90, 1, 0, 0);
            glutSolidTorus(0.02, (0.3 + (1 - k) * 3.0) * P.rad * big, 8, 48);
            glPopMatrix();
        }
    }
    float gl = heartGlow(t);                                     // steady heart halo
    if (gl > 0) {
        for (int i = 1; i <= 4; i++) {
            glColor4f(0.35f, 0.9f, 1.0f, 0.12f * gl / i);
            glPushMatrix(); glTranslatef(0, CH_Y + 0.03f, 0.20f);
            glutSolidSphere(0.05 + 0.035 * i, 16, 12);
            glPopMatrix();
        }
    }
    float gv = visorGlow(t);                                     // steady visor halo
    if (gv > 0) {
        for (int i = 1; i <= 3; i++) {
            glColor4f(0.35f, 0.9f, 1.0f, 0.20f * gv / i);
            glPushMatrix(); glTranslatef(0, 1.74f, 0.15f);
            glutSolidSphere(0.04 + 0.04 * i, 14, 10);
            glPopMatrix();
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING); glEnable(GL_FOG);
}

// ---------------- cinematic camera (Catmull-Rom through key poses) ----------------
struct CamKey { float e[3], t[3], fov; };
static const CamKey KEYS[] = {
    {{-6.0f, 0.7f, 9.0f}, { 0.0f, 9.0f, 0.0f}, 62},   // 0: low, staring up at the sky (chest falls)
    {{-4.5f, 1.0f, 8.0f}, { 0.0f, 7.0f, 0.0f}, 56},   // 1: slow crane
    {{-3.0f, 1.2f, 6.5f}, { 0.0f, 1.0f, 0.0f}, 50},   // 2: low, legs drop in
    {{ 3.2f, 1.0f, 5.5f}, { 0.0f, 1.2f, 0.0f}, 46},   // 3: swing right, arms drop in
    {{ 4.5f, 1.5f,-2.5f}, { 0.0f, 1.3f, 0.0f}, 42},   // 4: behind him, back plate
    {{ 3.0f, 1.7f, 3.5f}, { 0.0f, 1.55f,0.0f}, 36},   // 5: close, helmet drops on
    {{ 0.0f, 1.2f, 6.5f}, { 0.0f, 1.1f, 0.0f}, 40},   // 6: final hero shot
};
static const int   NKEYS = sizeof(KEYS) / sizeof(KEYS[0]);
static const float SEG   = 1.5f;                         // seconds between keys

static float catmull(float p0, float p1, float p2, float p3, float u) {
    return 0.5f * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u
                   + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u);
}
static void cameraAt(float t, float e[3], float tg[3], float* fov) {
    float f = t / SEG;
    if (f < 0) f = 0;
    if (f > NKEYS - 1.001f) f = NKEYS - 1.001f;
    int i = (int)f;
    float u = f - i;
    int i0 = i > 0 ? i - 1 : 0, i1 = i, i2 = i + 1, i3 = (i + 2 < NKEYS) ? i + 2 : NKEYS - 1;
    for (int k = 0; k < 3; k++) {
        e[k]  = catmull(KEYS[i0].e[k], KEYS[i1].e[k], KEYS[i2].e[k], KEYS[i3].e[k], u);
        tg[k] = catmull(KEYS[i0].t[k], KEYS[i1].t[k], KEYS[i2].t[k], KEYS[i3].t[k], u);
    }
    *fov = catmull(KEYS[i0].fov, KEYS[i1].fov, KEYS[i2].fov, KEYS[i3].fov, u);
}

// ---------------- sky + overlay ----------------
static void drawSky() {
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
    glBegin(GL_QUADS);
    glColor3f(0.10f, 0.12f, 0.22f); glVertex2f(-1,  1); glVertex2f(1,  1);   // top: dark blue
    glColor3f(0.85f, 0.45f, 0.25f); glVertex2f( 1, -1); glVertex2f(-1, -1);  // bottom: fire orange
    glEnd();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING); glEnable(GL_FOG);
}

static void drawOverlay(float t) {
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, gW, 0, gH);
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();

    float bar = (gH - gW / 2.39f) * 0.5f;                    // cinema 2.39:1 letterbox
    if (bar > 0) {
        glColor3f(0, 0, 0);
        glRectf(0, 0, gW, bar);
        glRectf(0, gH - bar, gW, gH);
    }
    char buf[96];
    snprintf(buf, sizeof buf, "v3   t = %.1fs   %s", t, gPaused ? "[paused]" : "");
    glColor3f(1, 1, 1);
    glRasterPos2f(14, 12);
    for (char* c = buf; *c; c++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *c);

    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING); glEnable(GL_FOG);
}

// ---------------- GLUT callbacks ----------------
static void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawSky();

    float e[3], tg[3], fov;
    cameraAt(gTime, e, tg, &fov);
    for (int g = 0; g < NGROUPS; g++) {   // while a group falls, the camera looks at it
        float cx = 0, cy = 0, cz = 0, t0 = 0, t1 = 0; int n = 0;
        for (int i = 0; i < NPIECES; i++) if (PIECES[i].group == g) {
            float x, y, z, sp, ti;
            piecePose(PIECES[i], gTime, &x, &y, &z, &sp, &ti);
            cx += x; cy += y; cz += z; n++; t0 = PIECES[i].t0; t1 = PIECES[i].t1;
        }
        cx /= n; cy /= n; cz /= n;
        float w = smooth(clamp01((gTime - (t0 - 0.4f)) / 0.5f)) * (1 - smooth(clamp01((gTime - t1) / 0.5f)));
        tg[0] = lerpf(tg[0], cx, w); tg[1] = lerpf(tg[1], cy, w); tg[2] = lerpf(tg[2], cz, w);
    }
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(fov, (double)gW / gH, 0.1, 400.0);
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    gluLookAt(e[0], e[1], e[2], tg[0], tg[1], tg[2], 0, 1, 0);

    GLfloat lightPos[] = { -0.6f, 0.5f, 0.7f, 0.0f };        // low warm sun
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    {   // cyan point light: rides the falling piece, then becomes the heart's steady light
        int act = -1;
        for (int i = 0; i < NPIECES; i++)
            if (gTime >= PIECES[i].t0 && gTime < PIECES[i].t1 + 0.7f) act = i;
        GLfloat lp[] = { 0, CH_Y + 0.05f, 1.4f, 1.0f }, ld[] = { 0, 0, 0, 1 };
        if (act >= 0) {
            float x, y, z, sp, ti;
            piecePose(PIECES[act], gTime, &x, &y, &z, &sp, &ti);
            lp[0] = x; lp[1] = y; lp[2] = z;
            ld[0] = 0.3f; ld[1] = 1.0f; ld[2] = 1.3f;
        } else {
            float hg = heartGlow(gTime);
            ld[0] = 0.10f * hg; ld[1] = 0.32f * hg; ld[2] = 0.42f * hg;
        }
        glLightfv(GL_LIGHT1, GL_POSITION, lp);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, ld);
        glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.01f);
        glEnable(GL_LIGHT1);
    }

    drawGround();
    drawRubble();
    drawDummy(gTime);
    drawPieces(gTime);
    drawPiecesFX(gTime);
    drawOverlay(gTime);

    if (gShot) {                                             // headless screenshot
        unsigned char* px = (unsigned char*)malloc(gW * gH * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, gW, gH, GL_RGB, GL_UNSIGNED_BYTE, px);
        FILE* f = fopen(gShotFile, "wb");
        fprintf(f, "P6\n%d %d\n255\n", gW, gH);
        for (int y = gH - 1; y >= 0; y--) fwrite(px + y * gW * 3, 1, gW * 3, f);
        fclose(f); free(px);
        exit(0);
    }
    glutSwapBuffers();
}

static void idle() {
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - gLastMs) / 1000.0f;
    gLastMs = now;
    if (!gPaused) gTime += dt;
    glutPostRedisplay();
}

static void reshape(int w, int h) { gW = w; gH = h > 0 ? h : 1; glViewport(0, 0, gW, gH); }

static void keyboard(unsigned char k, int, int) {
    if (k == 27) exit(0);
    if (k == ' ') gPaused = !gPaused;
    if (k == 'r' || k == 'R') gTime = 0;
}
static void special(int k, int, int) {
    if (k == GLUT_KEY_RIGHT) gTime += 0.5f;
    if (k == GLUT_KEY_LEFT)  { gTime -= 0.5f; if (gTime < 0) gTime = 0; }
}

static void initGL() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    GLfloat amb[] = { 0.28f, 0.26f, 0.30f, 1 }, dif[] = { 1.0f, 0.78f, 0.55f, 1 };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glEnable(GL_FOG);                                        // dusty haze toward the horizon
    GLfloat fog[] = { 0.60f, 0.38f, 0.28f, 1 };
    glFogfv(GL_FOG_COLOR, fog);
    glFogi(GL_FOG_MODE, GL_EXP2);
    glFogf(GL_FOG_DENSITY, 0.018f);
    glClearColor(0.1f, 0.1f, 0.15f, 1);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--shot") && i + 2 < argc) {
            gShot = true; gTime = (float)atof(argv[i + 1]);
            strncpy(gShotFile, argv[i + 2], sizeof gShotFile - 1);
        }
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(gW, gH);
    glutCreateWindow("Animation - v3");
    initGL();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(special);
    glutIdleFunc(idle);
    gLastMs = glutGet(GLUT_ELAPSED_TIME);
    glutMainLoop();
    return 0;
}
