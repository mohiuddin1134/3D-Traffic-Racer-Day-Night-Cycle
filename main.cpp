#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>

// ================= GLOBALS & CONSTANTS =================
static constexpr float PI = 3.14159265358979323846f;
const int WINDOW_WIDTH = 1000;
const int WINDOW_HEIGHT = 800;

int score = 0;
float gameSpeed = 1.0f; 
bool isGameOver = false;

// 3D Game State
float timeOfDay = 90.0f; // Angle in degrees (90 = noon, 270 = midnight)
float roadOffsetZ = 0.0f; // For the scrolling road illusion
float dayNightTimer = 0.0f; // 0-60 sec loop (0 = day start)
float pedestrianAnim = 0.0f;
float lampSpawnTimer = 0.0f;
bool lampSpawnLeft = true;

// Input
bool keyW = false, keyA = false, keyS = false, keyD = false;
float wheelSpin = 0.0f;
float playerYaw = 0.0f;
float playerRoll = 0.0f;

// ================= LEGACY 2D ALGORITHMS (For Minimap) =================
static inline void plotPoint(int x, int y) { glVertex2i(x, y); }

//DDA funtion
void drawLineDDA(int x1, int y1, int x2, int y2) {
    int dx = x2 - x1; int dy = y2 - y1;
    int steps = (std::abs(dx) > std::abs(dy)) ? std::abs(dx) : std::abs(dy);
    if (steps == 0) steps = 1;
    float xInc = dx / static_cast<float>(steps); float yInc = dy / static_cast<float>(steps);
    float x = static_cast<float>(x1); float y = static_cast<float>(y1);
    glBegin(GL_POINTS);
    for (int i = 0; i <= steps; i++) {
        plotPoint(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
        x += xInc; y += yInc;
    }
    glEnd();
}

// Bresenham's line algorithm (all octants) for crisp pixel lines
void drawLineBresenham(int x1, int y1, int x2, int y2) {
    int dx = std::abs(x2 - x1);
    int dy = std::abs(y2 - y1);
    int sx = (x1 < x2) ? 1 : -1;
    int sy = (y1 < y2) ? 1 : -1;

    int err = dx - dy;

    glBegin(GL_POINTS);
    while (true) {
        plotPoint(x1, y1);
        if (x1 == x2 && y1 == y2) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x1 += sx; }
        if (e2 <  dx) { err += dx; y1 += sy; }
    }
    glEnd();
}

static inline void plotCircleOctants(int xc, int yc, int x, int y) {
    plotPoint(xc + x, yc + y);
    plotPoint(xc - x, yc + y);
    plotPoint(xc + x, yc - y);
    plotPoint(xc - x, yc - y);
    plotPoint(xc + y, yc + x);
    plotPoint(xc - y, yc + x);
    plotPoint(xc + y, yc - x);
    plotPoint(xc - y, yc - x);
}

// Midpoint circle algorithm (integer, 8-way symmetry)
void drawCircleMidpoint(int xc, int yc, int r) {
    int x = 0;
    int y = r;
    int d = 1 - r;

    glBegin(GL_POINTS);
    plotCircleOctants(xc, yc, x, y);
    while (x < y) {
        ++x;
        if (d < 0) {
            d += 2 * x + 1;
        } else {
            --y;
            d += 2 * (x - y) + 1;
        }
        plotCircleOctants(xc, yc, x, y);
    }
    glEnd();
}

// ================= 3D MATH & UTILS =================
struct Rect3D {
    float x, z, w, l; // 3D bounding box (ignoring Y for simple car crashes)
    bool intersects(const Rect3D& other) const {
        return (x < other.x + other.w && x + w > other.x &&
                z < other.z + other.l && z + l > other.z);
    }
};

void drawText(float x, float y, const std::string& text, void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (char c : text) glutBitmapCharacter(font, c);
}

// ================= GAME OBJECTS =================

class Car3D {
public:
    float x, z;
    float w, h, l; // Width, Height, Length
    float r, g, b;
    bool oncoming;

    Car3D(float startX, float startZ, float red, float green, float blue, bool isOncoming = false) 
        : x(startX), z(startZ), w(3.0f), h(2.0f), l(6.0f), r(red), g(green), b(blue), oncoming(isOncoming) {}

    Rect3D getBounds() const { return {x - w/2 + 0.2f, z - l/2 + 0.2f, w - 0.4f, l - 0.4f}; }

    void draw(bool usePlayerTilt = false) {
        glPushMatrix();
        glTranslatef(x, h / 2.0f, z); // Position car on road
        if (usePlayerTilt) {
            glRotatef(playerYaw, 0.0f, 1.0f, 0.0f);
            glRotatef(playerRoll, 0.0f, 0.0f, 1.0f);
        }

        // Main Body
        glColor3f(r, g, b);
        glPushMatrix();
        glScalef(w, h * 0.5f, l);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Cabin
        glColor3f(r * 0.7f, g * 0.7f, b * 0.7f);
        glPushMatrix();
        glTranslatef(0.0f, h * 0.5f, oncoming ? 0.5f : -0.5f);
        glScalef(w * 0.78f, h * 0.46f, l * 0.52f);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Windshield
        glColor3f(0.55f, 0.8f, 0.95f);
        glPushMatrix();
        glTranslatef(0.0f, h * 0.62f, oncoming ? 0.7f : -0.7f);
        glScalef(w * 0.7f, h * 0.28f, l * 0.16f);
        glutSolidCube(1.0f);
        glPopMatrix();

        // Headlights (Yellow) & Taillights (Red)
        float headZ = oncoming ? (l/2 + 0.1f) : (-l/2 - 0.1f);
        float tailZ = oncoming ? (-l/2 - 0.1f) : (l/2 + 0.1f);

        // Headlights
        glColor3f(1.0f, 1.0f, 0.0f);
        glPushMatrix(); glTranslatef(-w/3, 0.0f, headZ); glutSolidSphere(0.3, 10, 10); glPopMatrix();
        glPushMatrix(); glTranslatef(w/3, 0.0f, headZ); glutSolidSphere(0.3, 10, 10); glPopMatrix();

        // Taillights
        glColor3f(1.0f, 0.0f, 0.0f);
        glPushMatrix(); glTranslatef(-w/3, 0.0f, tailZ); glutSolidSphere(0.3, 10, 10); glPopMatrix();
        glPushMatrix(); glTranslatef(w/3, 0.0f, tailZ); glutSolidSphere(0.3, 10, 10); glPopMatrix();

        // Wheels with rotation for motion realism
        glColor3f(0.06f, 0.06f, 0.06f);
        for (int side = -1; side <= 1; side += 2) {
            for (int frontBack = -1; frontBack <= 1; frontBack += 2) {
                glPushMatrix();
                glTranslatef(side * (w * 0.5f + 0.2f), -h * 0.2f, frontBack * (l * 0.35f));
                glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
                glRotatef(wheelSpin, 0.0f, 0.0f, 1.0f);
                glutSolidTorus(0.12, 0.42, 12, 18);
                glColor3f(0.75f, 0.75f, 0.75f);
                glutSolidTorus(0.05, 0.16, 8, 14);
                glColor3f(0.06f, 0.06f, 0.06f);
                glPopMatrix();
            }
        }

        glPopMatrix();
    }
};

class Scenery3D {
public:
    float x, z;
    int type; // 0 = Tree, 1 = Building

    Scenery3D(float startX, float startZ, int objType) : x(startX), z(startZ), type(objType) {}

    void draw() {
        glPushMatrix();
        glTranslatef(x, 0.0f, z);

        if (type == 0) { // Tree
            // Modern pine-style tree
            glColor3f(0.42f, 0.26f, 0.12f);
            glPushMatrix();
            glTranslatef(0.0f, 1.8f, 0.0f);
            glScalef(0.9f, 3.6f, 0.9f);
            glutSolidCube(1.0f);
            glPopMatrix();

            glColor3f(0.1f, 0.52f, 0.19f);
            glPushMatrix();
            glTranslatef(0.0f, 4.5f, 0.0f);
            glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
            glutSolidCone(2.8f, 4.0f, 14, 12);
            glPopMatrix();

            glColor3f(0.12f, 0.62f, 0.22f);
            glPushMatrix();
            glTranslatef(0.0f, 6.2f, 0.0f);
            glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
            glutSolidCone(2.2f, 3.4f, 14, 12);
            glPopMatrix();
        } else if (type == 1) { // Building
            // Modern high-rise building with windows
            float tint = (std::sin(z * 0.05f) + 1.0f) * 0.5f;
            glColor3f(0.35f + tint * 0.2f, 0.38f + tint * 0.2f, 0.45f + tint * 0.25f);
            glPushMatrix();
            glTranslatef(0.0f, 9.0f, 0.0f);
            glScalef(10.0f, 18.0f, 8.0f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Roof
            glColor3f(0.2f, 0.2f, 0.26f);
            glPushMatrix();
            glTranslatef(0.0f, 18.5f, 0.0f);
            glScalef(10.5f, 1.0f, 8.5f);
            glutSolidCube(1.0f);
            glPopMatrix();

            // Window strips
            glColor3f(0.65f, 0.84f, 0.95f);
            for (int i = 0; i < 7; ++i) {
                glPushMatrix();
                glTranslatef(5.05f, 3.0f + i * 2.2f, 0.0f);
                glScalef(0.2f, 1.2f, 6.5f);
                glutSolidCube(1.0f);
                glPopMatrix();

                glPushMatrix();
                glTranslatef(-5.05f, 3.0f + i * 2.2f, 0.0f);
                glScalef(0.2f, 1.2f, 6.5f);
                glutSolidCube(1.0f);
                glPopMatrix();
            }
        }
        glPopMatrix();
    }
};

// Instances
Car3D player(5.0f, -10.0f, 1.0f, 0.5f, 0.0f); // Player starts close to camera
std::vector<Car3D> enemies;
std::vector<Scenery3D> environmentObj;
struct LampPostObj { float x, z; };
std::vector<LampPostObj> lampPosts;

// ================= SCENE RENDERING =================

void drawRoad() {
    glDisable(GL_LIGHTING); // Road looks better unlit to see dashes clearly
    
    // Grass
    glColor3f(0.15f, 0.5f, 0.15f);
    glBegin(GL_QUADS);
    glVertex3f(-200.0f, -0.1f, -500.0f);
    glVertex3f(200.0f, -0.1f, -500.0f);
    glVertex3f(200.0f, -0.1f, 100.0f);
    glVertex3f(-200.0f, -0.1f, 100.0f);
    glEnd();

    // Asphalt
    glColor3f(0.2f, 0.2f, 0.2f);
    glBegin(GL_QUADS);
    glVertex3f(-20.0f, 0.0f, -500.0f);
    glVertex3f(20.0f, 0.0f, -500.0f);
    glVertex3f(20.0f, 0.0f, 100.0f);
    glVertex3f(-20.0f, 0.0f, 100.0f);
    glEnd();

    // Double Yellow Center Line
    glColor3f(1.0f, 0.8f, 0.0f);
    glBegin(GL_QUADS);
    glVertex3f(-0.5f, 0.01f, -500.0f); glVertex3f(0.5f, 0.01f, -500.0f);
    glVertex3f(0.5f, 0.01f, 100.0f);   glVertex3f(-0.5f, 0.01f, 100.0f);
    glEnd();

    // Moving Dashed Lines
    glColor3f(1.0f, 1.0f, 1.0f);
    for (float z = -500.0f + roadOffsetZ; z < 100.0f; z += 15.0f) {
        glBegin(GL_QUADS);
        // Left lane dash
        glVertex3f(-10.2f, 0.01f, z); glVertex3f(-9.8f, 0.01f, z);
        glVertex3f(-9.8f, 0.01f, z+8.0f); glVertex3f(-10.2f, 0.01f, z+8.0f);
        // Right lane dash
        glVertex3f(9.8f, 0.01f, z); glVertex3f(10.2f, 0.01f, z);
        glVertex3f(10.2f, 0.01f, z+8.0f); glVertex3f(9.8f, 0.01f, z+8.0f);
        glEnd();
    }
    // Sidewalk strips for better scene readability
    glColor3f(0.45f, 0.45f, 0.48f);
    glBegin(GL_QUADS);
    glVertex3f(-24.0f, 0.0f, -500.0f); glVertex3f(-20.0f, 0.0f, -500.0f);
    glVertex3f(-20.0f, 0.0f, 100.0f);  glVertex3f(-24.0f, 0.0f, 100.0f);
    glVertex3f(20.0f, 0.0f, -500.0f);  glVertex3f(24.0f, 0.0f, -500.0f);
    glVertex3f(24.0f, 0.0f, 100.0f);   glVertex3f(20.0f, 0.0f, 100.0f);
    glEnd();

    glEnable(GL_LIGHTING);
}

void drawLampPost(float x, float z, bool nightMode) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    glColor3f(0.25f, 0.25f, 0.25f);
    glPushMatrix();
    glTranslatef(0.0f, 5.0f, 0.0f);
    glScalef(0.5f, 10.0f, 0.5f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef((x < 0.0f) ? 1.8f : -1.8f, 9.7f, 0.0f);
    glScalef(3.6f, 0.3f, 0.3f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(nightMode ? 1.0f : 0.75f, nightMode ? 0.95f : 0.75f, nightMode ? 0.55f : 0.7f);
    glPushMatrix();
    glTranslatef((x < 0.0f) ? 3.3f : -3.3f, 9.2f, 0.0f);
    glutSolidSphere(0.45f, 12, 12);
    glPopMatrix();
    glPopMatrix();
}

void drawRoadsideDetails(bool nightMode) {
    for (const auto& lp : lampPosts) {
        drawLampPost(lp.x, lp.z, nightMode);
    }
}

void drawSkyAndSun() {
    glDisable(GL_LIGHTING);
    float cycleRad = (2.0f * PI * dayNightTimer) / 60.0f; // 60 sec full loop
    float sunHeight = std::cos(cycleRad);                 // start with day
    float sunY = 95.0f + sunHeight * 45.0f;
    float sunZ = -155.0f; // centered and clearly visible above road
    bool isDay = (sunHeight > 0.0f);

    // Draw Sun or Moon
    glPushMatrix();
    glTranslatef(0.0f, sunY, sunZ);
    if (isDay) {
        glColor3f(1.0f, 0.9f, 0.5f); // Sun
    } else {
        glColor3f(0.8f, 0.8f, 0.9f); // Moon
    }
    glutSolidSphere(20.0f, 20, 20);
    glPopMatrix();

    if (isDay) {
        // Day clouds (centered sky band)
        glColor3f(0.95f, 0.96f, 0.98f);
        for (int i = 0; i < 4; ++i) {
            float cx = -75.0f + i * 50.0f;
            float cy = 78.0f + (i % 2) * 12.0f;
            float cz = -165.0f - i * 12.0f;
            glPushMatrix();
            glTranslatef(cx, cy, cz);
            glScalef(1.6f, 0.75f, 1.0f);
            glutSolidSphere(8.0f, 16, 16);
            glTranslatef(9.0f, 1.0f, 0.0f);
            glutSolidSphere(6.2f, 16, 16);
            glTranslatef(-17.0f, -0.8f, 0.0f);
            glutSolidSphere(5.8f, 16, 16);
            glPopMatrix();
        }
    } else {
        // Night stars
        glPointSize(2.5f);
        glBegin(GL_POINTS);
        for (int i = 0; i < 120; ++i) {
            float x = -180.0f + std::fmod(i * 37.0f, 360.0f);
            float y = 35.0f + std::fmod(i * 19.0f, 165.0f);
            float z = -290.0f + std::fmod(i * 29.0f, 130.0f);
            float twinkle = 0.7f + 0.3f * std::sin(dayNightTimer * 6.0f + i * 0.5f);
            glColor3f(twinkle, twinkle, 0.95f * twinkle);
            glVertex3f(x, y, z);
        }
        glEnd();
    }
    glEnable(GL_LIGHTING);
}

void drawUIAndMinimap() {
    // Switch to 2D Orthographic Projection for UI
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_WIDTH, 0, WINDOW_HEIGHT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    // Score
    glColor3f(1.0f, 1.0f, 1.0f);
    drawText(20, WINDOW_HEIGHT - 40, "SCORE: " + std::to_string(score), GLUT_BITMAP_TIMES_ROMAN_24);

    // Minimap (Using your DDA Algorithm)
    glColor3f(0.2f, 0.2f, 0.2f);
    glBegin(GL_QUADS);
    glVertex2f(WINDOW_WIDTH - 160, WINDOW_HEIGHT - 210);
    glVertex2f(WINDOW_WIDTH - 10, WINDOW_HEIGHT - 210);
    glVertex2f(WINDOW_WIDTH - 10, WINDOW_HEIGHT - 10);
    glVertex2f(WINDOW_WIDTH - 160, WINDOW_HEIGHT - 10);
    glEnd();

    // Minimap border using DDA (demonstrates DDA usage)
    glColor3f(0.85f, 0.85f, 0.85f);
    drawLineDDA(WINDOW_WIDTH - 160, WINDOW_HEIGHT - 210, WINDOW_WIDTH - 10,  WINDOW_HEIGHT - 210);
    drawLineDDA(WINDOW_WIDTH - 10,  WINDOW_HEIGHT - 210, WINDOW_WIDTH - 10,  WINDOW_HEIGHT - 10);
    drawLineDDA(WINDOW_WIDTH - 10,  WINDOW_HEIGHT - 10,  WINDOW_WIDTH - 160, WINDOW_HEIGHT - 10);
    drawLineDDA(WINDOW_WIDTH - 160, WINDOW_HEIGHT - 10,  WINDOW_WIDTH - 160, WINDOW_HEIGHT - 210);

    // Map center line using Bresenham (crisp pixels)
    glColor3f(1.0f, 1.0f, 1.0f);
    drawLineBresenham(WINDOW_WIDTH - 85, WINDOW_HEIGHT - 200, WINDOW_WIDTH - 85, WINDOW_HEIGHT - 20);

    // Player marker (Midpoint Circle)
    glColor3f(0.0f, 1.0f, 0.0f);
    glPointSize(2.0f);
    drawCircleMidpoint(
        static_cast<int>(std::lround(WINDOW_WIDTH - 85 + (player.x * 2.5f))),
        WINDOW_HEIGHT - 50,
        6
    );

    if (isGameOver) {
        glColor3f(1.0f, 0.0f, 0.0f);
        drawText(static_cast<float>(WINDOW_WIDTH) / 2.0f - 80.0f, static_cast<float>(WINDOW_HEIGHT) / 2.0f + 20.0f, "CRASHED!", GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawText(static_cast<float>(WINDOW_WIDTH) / 2.0f - 100.0f, static_cast<float>(WINDOW_HEIGHT) / 2.0f - 20.0f, "Press 'R' to Play Again", GLUT_BITMAP_HELVETICA_18);
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

// ================= GAME LOGIC =================

void spawnEnemy() {
    float lanes[4] = {-15.0f, -5.0f, 5.0f, 15.0f};
    int laneIdx = rand() % 4;
    bool isOncoming = (laneIdx < 2);

    float r = (rand() % 100) / 100.0f;
    float g = (rand() % 100) / 100.0f;
    float b = (rand() % 100) / 100.0f;
    if (r < 0.3f && g < 0.3f && b < 0.3f) { r = 0.8f; g = 0.2f; } 

    enemies.push_back(Car3D(lanes[laneIdx], -300.0f, r, g, b, isOncoming));
}

void spawnScenery() {
    int side = rand() % 2; 
    float x = (side == 0) ? (-34.0f - rand() % 28) : (34.0f + rand() % 28);
    int type = (rand() % 100 < 70) ? 1 : 0; // denser buildings
    environmentObj.push_back(Scenery3D(x, -300.0f, type));
}

void spawnLampPair(float baseZ) {
    lampPosts.push_back({-25.0f, baseZ});
    lampPosts.push_back({25.0f, baseZ - 20.0f});
}

void spawnSingleLamp(float z) {
    float x = lampSpawnLeft ? -25.0f : 25.0f;
    lampPosts.push_back({x, z});
    lampSpawnLeft = !lampSpawnLeft;
}

void resetGame() {
    score = 0;
    gameSpeed = 1.0f;
    player.x = 5.0f; 
    player.z = -10.0f;
    enemies.clear();
    environmentObj.clear();
    lampPosts.clear();
    timeOfDay = 90.0f; // Legacy value
    dayNightTimer = 0.0f; // Start from day
    isGameOver = false;
    
    wheelSpin = 0.0f;
    playerYaw = 0.0f;
    playerRoll = 0.0f;
    lampSpawnTimer = 0.0f;
    lampSpawnLeft = true;
    // Dense city initialization
    for (int i = 0; i < 45; ++i) {
        int side = rand() % 2;
        float laneBand = static_cast<float>(rand() % 25);
        float x = (side == 0) ? (-34.0f - laneBand) : (34.0f + laneBand);
        int type = (rand() % 100 < 72) ? 1 : 0;
        float zPos = -450.0f + i * 12.0f;
        environmentObj.push_back(Scenery3D(x, zPos, type));
    }

    // Rapid lamp placement through the full visible road range.
    for (float z = -520.0f; z < 120.0f; z += 30.0f) {
        spawnLampPair(z);
    }

}

void update(int) {
    if (!isGameOver) {
        // --- Day/Night Cycle (30s day -> 30s night -> repeat) ---
        dayNightTimer += 0.016f;
        if (dayNightTimer >= 60.0f) dayNightTimer -= 60.0f;
        float cycleRad = (2.0f * PI * dayNightTimer) / 60.0f;
        float sunHeight = std::cos(cycleRad);

        // Update Sky Color
        if (sunHeight > 0) { // Day
            glClearColor(0.3f * sunHeight, 0.6f * sunHeight, 0.9f * sunHeight, 1.0f);
        } else { // Night
            glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
        }

        // Update Lighting Position
        GLfloat lightPos[] = {0.0f, sunHeight * 100.0f, std::sin(cycleRad) * 100.0f, 0.0f};
        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

        // Update Ambient light based on time
        float ambient = (sunHeight > 0) ? (0.3f + 0.5f * sunHeight) : 0.2f;
        GLfloat lightAmbient[] = {ambient, ambient, ambient, 1.0f};
        glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);


        // --- Player Movement ---
        if (keyA && player.x > -18.0f) player.x -= 0.5f;
        if (keyD && player.x < 18.0f)  player.x += 0.5f;
        // Lock Z so roadside lamps/barriers/pedestrians stay fixed.
        if (keyW || keyS) player.z = -10.0f;
        playerYaw = (keyA ? 5.0f : 0.0f) + (keyD ? -5.0f : 0.0f);
        playerRoll = (keyA ? 3.5f : 0.0f) + (keyD ? -3.5f : 0.0f);

        // --- Road Scrolling ---
        roadOffsetZ += gameSpeed;
        if (roadOffsetZ > 15.0f) roadOffsetZ -= 15.0f;
        wheelSpin -= 18.0f * gameSpeed;
        if (wheelSpin < -360.0f) wheelSpin += 360.0f;

        score++;
        if (score % 600 == 0) gameSpeed += 0.1f;

        // --- Spawners ---
        if (rand() % 40 == 0) spawnEnemy();
        if (rand() % 8 == 0) spawnScenery();
        lampSpawnTimer += 0.016f;
        if (lampSpawnTimer >= 4.0f) {
            spawnSingleLamp(-520.0f); // spawn one lamp every 4 seconds
            lampSpawnTimer = 0.0f;
        }

        // --- Update Objects ---
        for (auto& obj : environmentObj) obj.z += gameSpeed;
        if (!environmentObj.empty() && environmentObj.front().z > 20.0f) environmentObj.erase(environmentObj.begin());

        for (auto& lp : lampPosts) lp.z += gameSpeed;
        while (!lampPosts.empty() && lampPosts.front().z > 120.0f) {
            lampPosts.erase(lampPosts.begin());
        }

        for (auto& e : enemies) {
            if (e.oncoming) e.z += (gameSpeed + 1.0f); 
            else e.z += (gameSpeed - 0.5f); 
            
            if (player.getBounds().intersects(e.getBounds())) isGameOver = true;
        }
        
        if (!enemies.empty() && enemies.front().z > 20.0f) enemies.erase(enemies.begin());
    }

    glutPostRedisplay();
    glutTimerFunc(16, update, 0); // ~60 FPS
}

// ================= MAIN / INPUT =================

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 3D Camera Setup
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    // Fixed camera so roadside objects remain visually static.
    gluLookAt(0.0f, 10.0f, 5.0f,
              0.0f, 0.0f, -45.0f,
              0.0f, 1.0f, 0.0f);

    drawSkyAndSun();
    drawRoad();
    drawRoadsideDetails(((std::cos((2.0f * PI * dayNightTimer) / 60.0f)) <= 0.0f));
    for (auto& obj : environmentObj) obj.draw(); 
    for (auto& e : enemies) e.draw(false);            
    player.draw(true);                               

    drawUIAndMinimap(); // Draw 2D elements over the 3D scene

    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    float aspect = (float)w / (float)h;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0f, aspect, 1.0f, 600.0f); // 3D Perspective
    glMatrixMode(GL_MODELVIEW);
}

void keyboardDown(unsigned char key, int, int) {
    switch (key) {
        case 27: std::exit(0);
        case 'w': case 'W': keyW = true; break;
        case 'a': case 'A': keyA = true; break;
        case 's': case 'S': keyS = true; break;
        case 'd': case 'D': keyD = true; break;
        case 'r': case 'R': if (isGameOver) resetGame(); break;
    }
}

void keyboardUp(unsigned char key, int, int) {
    switch (key) {
        case 'w': case 'W': keyW = false; break;
        case 'a': case 'A': keyA = false; break;
        case 's': case 'S': keyS = false; break;
        case 'd': case 'D': keyD = false; break;
    }
}

void init3D() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL); 
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    // Basic light properties
    GLfloat lightDiffuse[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);
    GLfloat lightSpecular[] = {0.9f, 0.9f, 0.9f, 1.0f};
    glLightfv(GL_LIGHT0, GL_SPECULAR, lightSpecular);

    // Modern paint color for player car
    player.r = 0.12f; player.g = 0.5f; player.b = 0.95f;

    std::srand(std::time(0));
    resetGame();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT);
    glutCreateWindow("3D Traffic Racer: Day/Night Cycle");

    init3D();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboardDown);
    glutKeyboardUpFunc(keyboardUp); 
    glutTimerFunc(0, update, 0);

    glutMainLoop();
    return 0;
}