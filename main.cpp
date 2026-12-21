// ============================================================
//  animation_iron_doom  -  v2 : chest plate falls from the sky and snaps onto the hero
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


// ---------------- v2 : the falling chest plate ----------------
static const float CH_T0 = 0.4f;     // starts falling
static const float CH_TA = 1.6f;     // end of free-fall, magnets take over
static const float CH_T1 = 2.2f;     // snaps onto the hero
static const float CH_Y  = 1.35f;    // torso height

// 0 before the lock, ramps to 1 right after the chest snaps on: the heart lights up
static float heartGlow(float t) { return smooth(clamp01((t - CH_T1) / 0.6f)); }

static void chestPose(float t, float* x, float* y, float* z, float* spin, float* tilt) {
    float p  = clamp01((t - CH_T0) / (CH_T1 - CH_T0));
    float tA = clamp01((t - CH_T0) / (CH_TA - CH_T0));
    float tB = clamp01((t - CH_TA) / (CH_T1 - CH_TA));
    float yA = 32.0f - 27.0f * tA * tA;                         // gravity: 32 -> 5
    float yB = 5.0f - (5.0f - CH_Y) * (1 - powf(1 - tB, 3.0f)); // magnet braking: 5 -> torso
    *y = (t < CH_TA) ? yA : yB;
    float amp = powf(1 - p, 1.5f);                              // drifts in on a spiral
    *x = 3.0f * amp * sinf(p * 6.0f);
    *z = 3.0f * amp * cosf(p * 6.0f);
    *spin = 540.0f * (1 - p) * (1 - p);
    *tilt = 40.0f * (1 - p);
}

static void drawChestPlate(float t) {
    glColor3f(0.90f, 0.92f, 0.96f);                              // white armor shell
    box(0, 0, 0, 0.52f, 0.54f, 0.30f);
    box(0, 0.30f, 0, 0.30f, 0.06f, 0.20f);                       // collar
    glColor3f(0.10f, 0.65f, 0.80f);                              // cyan trim
    box(0, 0.17f, 0.155f, 0.46f, 0.05f, 0.02f);
    box(0, -0.20f, 0.155f, 0.40f, 0.05f, 0.02f);
    box(-0.17f, 0, 0.155f, 0.03f, 0.40f, 0.02f);
    box( 0.17f, 0, 0.155f, 0.03f, 0.40f, 0.02f);
    glColor3f(0.90f, 0.92f, 0.96f);                              // shoulder pads
    for (int s = -1; s <= 1; s += 2) {
        glPushMatrix();
        glTranslatef(0.31f * s, 0.24f, 0);
        glScalef(0.9f, 0.7f, 1.0f);
        glutSolidSphere(0.14, 16, 12);
        glPopMatrix();
    }
    // glowing diamond core (no lighting, so it always glows)
    glDisable(GL_LIGHTING);
    float gl = heartGlow(t);
    float pulse = 1.0f;                                         // steady, no blinking
    float inten = (0.35f + 0.65f * gl) * pulse;
    glColor3f(0.5f * inten + 0.45f * gl, 0.95f * inten + 0.05f * gl, 1.0f * inten);
    glPushMatrix();
    glTranslatef(0, 0.03f, 0.17f);
    float gs = 1.0f + 0.7f * gl;
    glScalef(0.065f * gs, 0.095f * gs, 0.04f * gs);
    glutSolidOctahedron();                                       // radius 1 -> scaled below
    glPopMatrix();
    glEnable(GL_LIGHTING);
}

static void drawChest(float t) {
    float x, y, z, sp, ti;
    chestPose(t, &x, &y, &z, &sp, &ti);
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(sp, 0, 1, 0);
    glRotatef(ti, 1, 0, 0);
    drawChestPlate(t);
    glPopMatrix();
}

// glow, trail and impact flash (additive, drawn last)
static void drawChestFX(float t) {
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    float x, y, z, sp, ti;
    chestPose(t, &x, &y, &z, &sp, &ti);

    if (t > CH_T0 && t < CH_T1) {                                // falling: halo + trail
        for (int i = 1; i <= 3; i++) {
            glColor4f(0.3f, 0.8f, 1.0f, 0.10f);
            glPushMatrix(); glTranslatef(x, y, z);
            glutSolidSphere(0.35 + 0.22 * i, 16, 12);
            glPopMatrix();
        }
        glLineWidth(5);
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 30; i++) {
            float tt = t - i * 0.025f;
            if (tt < CH_T0) break;
            float a, b, c, d, e; chestPose(tt, &a, &b, &c, &d, &e);
            glColor4f(0.4f, 0.9f, 1.0f, 0.9f * (1 - i / 30.0f));
            glVertex3f(a, b, c);
        }
        glEnd();
    }
    if (t >= CH_T1 && t < CH_T1 + 0.7f) {                        // snap flash + shockwave ring
        float k = 1 - (t - CH_T1) / 0.7f;
        glColor4f(0.7f, 0.95f, 1.0f, 0.55f * k);
        glPushMatrix(); glTranslatef(0, CH_Y, 0);
        glutSolidSphere(0.35 + (1 - k) * 1.6, 20, 14);
        glPopMatrix();
        glColor4f(0.5f, 0.9f, 1.0f, 0.9f * k);
        glPushMatrix(); glTranslatef(0, CH_Y, 0); glRotatef(90, 1, 0, 0);
        glutSolidTorus(0.02, 0.3 + (1 - k) * 3.5, 8, 48);
        glPopMatrix();
    }
    float gl = heartGlow(t);
    if (gl > 0) {                                                // glowing heart
        float pulse = 1.0f;
        float bx = 0, by = CH_Y + 0.03f, bz = 0.20f;
        for (int i = 1; i <= 4; i++) {
            glColor4f(0.35f, 0.9f, 1.0f, 0.22f * gl * pulse / i);
            glPushMatrix(); glTranslatef(bx, by, bz);
            glutSolidSphere(0.06 + 0.07 * i * (0.8 + 0.5 * gl), 16, 12);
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
    {{-6.0f, 0.7f, 9.0f}, { 0.0f, 9.0f, 0.0f}, 62},   // 0: low, staring up at the sky
    {{-4.5f, 1.0f, 8.0f}, { 0.0f, 7.0f, 0.0f}, 56},   // 1: slow crane
    {{-3.0f, 1.8f, 6.0f}, { 0.0f, 2.6f, 0.0f}, 50},   // 2: tilt down to the hero
    {{ 3.0f, 1.5f, 5.0f}, { 0.0f, 1.3f, 0.0f}, 45},   // 3: swing around
    {{ 4.6f, 1.5f, 4.6f}, { 0.0f, 1.0f, 0.0f}, 42},   // 4: push in
    {{ 2.8f, 1.2f, 4.8f}, { 0.0f, 1.1f, 0.0f}, 40},   // 5: settle
};
static const int   NKEYS = sizeof(KEYS) / sizeof(KEYS[0]);
static const float SEG   = 1.4f;                         // seconds between keys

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
    snprintf(buf, sizeof buf, "v2   t = %.1fs   %s", t, gPaused ? "[paused]" : "");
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
    {   // while the chest falls, the camera looks at it, then hands back to the path
        float cx, cy, cz, sp, ti;
        chestPose(gTime, &cx, &cy, &cz, &sp, &ti);
        float rise = smooth(clamp01(gTime / 0.5f));
        float fall = 1 - smooth(clamp01((gTime - CH_T1) / 0.8f));
        float w = rise * fall;
        tg[0] = lerpf(tg[0], cx, w); tg[1] = lerpf(tg[1], cy, w); tg[2] = lerpf(tg[2], cz, w);
    }

    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(fov, (double)gW / gH, 0.1, 400.0);
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    gluLookAt(e[0], e[1], e[2], tg[0], tg[1], tg[2], 0, 1, 0);

    GLfloat lightPos[] = { -0.6f, 0.5f, 0.7f, 0.0f };        // low warm sun
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    {   // cyan point light that travels with the chest and lights the ground below it
        float cx, cy, cz, sp, ti;
        chestPose(gTime, &cx, &cy, &cz, &sp, &ti);
        float k = (gTime < CH_T1 + 0.7f) ? 1.0f : 0.0f;
        GLfloat lp[] = { cx, cy, cz, 1.0f }, ld[] = { 0.3f * k, 1.0f * k, 1.3f * k, 1 };
        float hg = heartGlow(gTime);
        if (gTime >= CH_T1 + 0.7f) {                              // heart light on the armor
            lp[0] = 0; lp[1] = CH_Y + 0.05f; lp[2] = 1.4f;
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
    drawChest(gTime);
    drawChestFX(gTime);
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
    glutCreateWindow("Animation - v2");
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
