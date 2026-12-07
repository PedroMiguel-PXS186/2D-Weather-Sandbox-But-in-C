/*
 * 2D Weather Sandbox - Pure C / OpenGL Core Engine
 * Translated from JavaScript / WebGL2 to Pure C11 + OpenGL 3.3 Core
 * Optimized for NVIDIA GeForce GTX 750 Ti and Intel Core i7-3770
 */

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <time.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_IMPLEMENTATION
#define NK_GLFW_GL3_IMPLEMENTATION
#define NK_KEYSTATE_BASED_INPUT
#include "nuklear.h"
#include "nuklear_glfw_gl3.h"

#define MAX_VERTEX_BUFFER 512 * 1024
#define MAX_ELEMENT_BUFFER 128 * 1024

#define PI 3.14159265358979323846f
#define degToRad 0.017453292519943295f
#define radToDeg 57.29577951308232f

#define DEFAULT_SIM_RES_X 1200 // Default 1200 specifically tuned for GTX 750 Ti
#define DEFAULT_SIM_RES_Y 300
#define SIM_HEIGHT 12000.0f
#define TIME_PER_ITERATION 0.00008f // hours

static int sim_res_x = DEFAULT_SIM_RES_X;
static int sim_res_y = DEFAULT_SIM_RES_Y;

typedef enum {
    TOOL_NONE = 0,
    TOOL_TEMPERATURE = 1,
    TOOL_WATER = 2,
    TOOL_SMOKE = 3,
    TOOL_WIND = 4,
    TOOL_WALL = 10,
    TOOL_WALL_LAND = 11,
    TOOL_WALL_SEA = 12,
    TOOL_WALL_FIRE = 13,
    TOOL_WALL_URBAN = 14,
    TOOL_WALL_RUNWAY = 15,
    TOOL_WALL_INDUSTRIAL = 16,
    TOOL_WALL_MOIST = 20,
    TOOL_WALL_SNOW = 21,
    TOOL_VEGETATION = 22
} ToolType;

typedef enum {
    DISP_REAL = 0,
    DISP_TEMPERATURE,
    DISP_WATER,
    DISP_HORIVEL,
    DISP_VERTVEL,
    DISP_IRHEATING,
    DISP_IRDOWNTEMP,
    DISP_IRUPTEMP,
    DISP_AIRQUALITY,
    DISP_HUMD
} DisplayMode;

typedef struct {
    float vorticity;
    float dragMultiplier;
    float wind;
    float globalEffectsStartAlt;
    float globalEffectsEndAlt;
    float globalDrying;
    float globalHeating;
    float soundingForcing;
    float sunIntensity;
    float waterTemperature; // Celsius
    bool dynamicWaterTemperature;
    float landEvaporation;
    float waterEvaporation;
    float evapHeat;
    float meltingHeat;
    float condensationRate;
    float waterWeight;
    float aboveZeroThreshold;
    float subZeroThreshold;
    float spawnChance;
    float snowDensity;
    float fallSpeed;
    float growthRate0C;
    float growthRate_30C;
    float freezingRate;
    float meltingRate;
    float evapRate;
    DisplayMode displayMode;
    bool wrapHorizontally;
    bool smoothCam;
    float camSpeed;
    float exposure;
    float timeOfDay; // 0..24
    float latitude;
    float month; // 1..12
    float sunAngle;
    bool dayNightCycle;
    bool accelerateNight;
    float greenhouseGases;
    float waterGreenHouseEffect;
    float IR_rate;
    ToolType tool;
    float brushSize;
    float brushIntensity;
    bool wholeWidth;
    bool paused;
    int iterPerFrame;
    bool allowCaves;
    float dryLapseRate;
    float simHeight;
    float setupTerrainHeight;
    float setupTerrainSeed;
    bool enablePrecipitation;
    bool showDrops;
    float inactiveDroplets;
    int dropletCount;
} GuiControls;

static GuiControls gui = {
    .vorticity = 0.005f,
    .dragMultiplier = 0.001f,
    .wind = 0.0f,
    .globalEffectsStartAlt = 0.0f,
    .globalEffectsEndAlt = 10000.0f,
    .globalDrying = 0.0f,
    .globalHeating = 0.0f,
    .soundingForcing = 0.0f,
    .sunIntensity = 1.0f,
    .waterTemperature = 25.0f,
    .dynamicWaterTemperature = true,
    .landEvaporation = 0.00005f,
    .waterEvaporation = 0.0001f,
    .evapHeat = 2.90f,
    .meltingHeat = 0.43f,
    .condensationRate = 0.0050f,
    .waterWeight = 0.25f,
    .aboveZeroThreshold = 1.0f,
    .subZeroThreshold = 0.005f,
    .spawnChance = 0.00005f,
    .snowDensity = 0.2f,
    .fallSpeed = 0.0003f,
    .growthRate0C = 0.0001f,
    .growthRate_30C = 0.001f,
    .freezingRate = 0.01f,
    .meltingRate = 0.01f,
    .evapRate = 0.0008f,
    .displayMode = DISP_REAL,
    .wrapHorizontally = true,
    .smoothCam = true,
    .camSpeed = 0.01f,
    .exposure = 1.0f,
    .timeOfDay = 9.9f,
    .latitude = 45.0f,
    .month = 6.65f,
    .sunAngle = 9.9f,
    .dayNightCycle = true,
    .accelerateNight = true,
    .greenhouseGases = 0.0010f,
    .waterGreenHouseEffect = 0.0023f,
    .IR_rate = 1.0f,
    .tool = TOOL_WALL_LAND,
    .brushSize = 20.0f,
    .brushIntensity = 0.01f,
    .wholeWidth = false,
    .paused = false,
    .iterPerFrame = 5, // Reduced from 8 for GTX 750 Ti @ 74Hz target
    .allowCaves = true,
    .dryLapseRate = 10.0f,
    .simHeight = SIM_HEIGHT,
    .setupTerrainHeight = 1.0f,
    .setupTerrainSeed = 0.5f,
    .enablePrecipitation = true,
    .showDrops = true,
    .inactiveDroplets = 0.0f,
    .dropletCount = 8000
};

static inline float clampf(float v, float mn, float mx) {
    return v < mn ? mn : (v > mx ? mx : v);
}

static inline float map_range(float v, float low1, float high1, float low2, float high2) {
    return low2 + (v - low1) * (high2 - low2) / (high1 - low1);
}

static inline float map_range_C(float v, float low1, float high1, float low2, float high2) {
    float mn = low2 < high2 ? low2 : high2;
    float mx = low2 > high2 ? low2 : high2;
    return clampf(map_range(v, low1, high1, low2, high2), mn, mx);
}

static inline float fmod_wrap(float a, float b) {
    return fmodf(fmodf(a, b) + b, b);
}

static inline float CtoK(float c) { return c + 273.15f; }
static inline float KtoC(float k) { return k - 273.15f; }

typedef struct {
    float curXpos;
    float curXposLin;
    float curYpos;
    float curZoom;
    float tarXpos;
    float tarYpos;
    float tarZoom;
    float Xvel;
    float Yvel;
    float Zvel;
    float spring;
    float damp;
    bool smooth;
} Camera;

static Camera cam;

static void camera_init(void) {
    float aspect = (float)sim_res_y / (float)sim_res_x;
    cam.curXpos = 0.0f;
    cam.curXposLin = 0.0f;
    cam.curYpos = -0.5f + aspect;
    cam.curZoom = 1.0001f;
    cam.tarXpos = 0.0f;
    cam.tarYpos = -0.5f + aspect;
    cam.tarZoom = 1.0001f;
    cam.Xvel = 0.0f;
    cam.Yvel = 0.0f;
    cam.Zvel = 0.0f;
    cam.spring = 0.02f;
    cam.damp = 0.70f;
    cam.smooth = true;
}

static void camera_center(void) {
    float aspect = (float)sim_res_y / (float)sim_res_x;
    cam.tarXpos = cam.curXpos = cam.curXposLin = 0.0f;
    cam.tarYpos = cam.curYpos = -0.5f + aspect;
    cam.tarZoom = 1.0001f;
    cam.Xvel = 0.0f;
    cam.Yvel = 0.0f;
    cam.Zvel = 0.0f;
}

static void camera_change_x(float delta) {
    cam.curXposLin += delta;
    cam.curXpos = fmod_wrap(cam.curXposLin + 1.0f, 2.0f) - 1.0f;
}

static void camera_change_zoom(float delta) {
    cam.tarZoom *= (1.0f + delta);
    float minZoom = 0.5f;
    float maxZoom = 35.0f * ((float)sim_res_x / (float)sim_res_y);
    if (cam.tarZoom > maxZoom) cam.tarZoom = maxZoom;
    if (cam.tarZoom < minZoom) cam.tarZoom = minZoom;
}

static void camera_move(void) {
    float xDif = cam.tarXpos - cam.curXposLin;
    float yDif = cam.tarYpos - cam.curYpos;
    float zoomDif = cam.tarZoom - cam.curZoom;
    if (cam.smooth) {
        cam.Xvel += xDif * cam.spring;
        cam.Xvel *= cam.damp;
        camera_change_x(cam.Xvel);

        cam.Yvel += yDif * cam.spring;
        cam.Yvel *= cam.damp;
        cam.curYpos += cam.Yvel;

        cam.Zvel += zoomDif * cam.spring;
        cam.Zvel *= cam.damp;
        cam.curZoom += cam.Zvel;
    } else {
        camera_change_x(xDif);
        cam.curYpos += yDif;
        cam.curZoom += zoomDif;
    }
}

static int canvas_w = 1280;
static int canvas_h = 720;
static double mouse_x = 0;
static double mouse_y = 0;
static bool left_mouse_down = false;
static bool right_mouse_down = false;
static bool middle_mouse_down = false;
static double last_mouse_x = 0;
static double last_mouse_y = 0;
static bool ctrl_pressed = false;
static bool b_pressed = false;
static bool up_pressed = false;
static bool down_pressed = false;
static bool left_pressed = false;
static bool right_pressed = false;
static bool plus_pressed = false;
static bool minus_pressed = false;
static bool display_vector_field = false;
static bool setup_mode = true;
static bool show_sidebar = true;
static bool sun_is_up = true;
static float min_shadow_light = 0.02f;
static float dry_lapse = 0.0f;
static float cell_height = 40.0f;
static float sim_aspect = 0.0f;
static float canvas_aspect = 0.0f;
static float horizontal_display_mult = 3.0f;
static int iter_num = 0;
static bool light_even = true;
static int monitor_fps_limit = 74;

static float mouse_xin_sim = 0.0f;
static float mouse_yin_sim = 0.0f;
static float prev_mouse_xin_sim = 0.0f;
static float prev_mouse_yin_sim = 0.0f;

static struct nk_glfw glfw_nk;

static float screenToSimX(float sx) {
    float leftEdge = canvas_w * 0.5f - (canvas_w * cam.curZoom) * 0.5f;
    float rightEdge = canvas_w * 0.5f + (canvas_w * cam.curZoom) * 0.5f;
    return map_range(sx, leftEdge, rightEdge, 0.0f, 1.0f) - cam.curXpos * 0.5f;
}

static float screenToSimY(float sy) {
    float topEdge = canvas_h * 0.5f - ((canvas_w / sim_aspect) * cam.curZoom) * 0.5f;
    float bottomEdge = canvas_h * 0.5f + ((canvas_w / sim_aspect) * cam.curZoom) * 0.5f;
    return map_range(sy, bottomEdge, topEdge, 0.0f, 1.0f) - (cam.curYpos * 0.5f) * sim_aspect;
}

static char* read_file_string(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* b = (char*)malloc(sz + 1);
    fread(b, 1, sz, f);
    b[sz] = 0;
    fclose(f);
    return b;
}

static char* preprocess_shader_source(const char* filename, const char* common, const char* commonDisplay) {
    char* src = read_file_string(filename);
    if (!src) return NULL;
    char* inc1 = strstr(src, "#include \"common.glsl\"");
    if (inc1 && common) {
        size_t pfx = inc1 - src;
        size_t cl = strlen(common);
        size_t sfx = strlen(inc1 + 22);
        char* n = (char*)malloc(pfx + cl + sfx + 1);
        memcpy(n, src, pfx);
        memcpy(n + pfx, common, cl);
        memcpy(n + pfx + cl, inc1 + 22, sfx + 1);
        free(src);
        src = n;
    }
    char* inc2 = strstr(src, "#include \"commonDisplay.glsl\"");
    if (inc2 && commonDisplay) {
        size_t pfx = inc2 - src;
        size_t cl = strlen(commonDisplay);
        size_t sfx = strlen(inc2 + 29);
        char* n = (char*)malloc(pfx + cl + sfx + 1);
        memcpy(n, src, pfx);
        memcpy(n + pfx, commonDisplay, cl);
        memcpy(n + pfx + cl, inc2 + 29, sfx + 1);
        free(src);
        src = n;
    }
    return src;
}

static GLuint compile_shader(GLenum type, const char* path, const char* common, const char* commonDisplay) {
    char* src = preprocess_shader_source(path, common, commonDisplay);
    if (!src) {
        fprintf(stderr, "Error loading shader file: %s\n", path);
        return 0;
    }
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, (const char**)&src, NULL);
    glCompileShader(s);
    free(src);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "Shader compile error in %s:\n%s\n", path, log);
    }
    return s;
}

static GLuint create_program(GLuint vs, GLuint fs, const char* name) {
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), NULL, log);
        fprintf(stderr, "Program link error in %s:\n%s\n", name, log);
    }
    return p;
}

static GLuint create_program_tf(GLuint vs, GLuint fs, const char** varyings, int count, const char* name) {
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glTransformFeedbackVaryings(p, count, varyings, GL_INTERLEAVED_ATTRIBS);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), NULL, log);
        fprintf(stderr, "Program link error (TF) in %s:\n%s\n", name, log);
    }
    return p;
}

static GLuint setupProgram;
static GLuint velocityProgram;
static GLuint curlProgram;
static GLuint vorticityProgram;
static GLuint boundaryProgram;
static GLuint advectionProgram;
static GLuint pressureProgram;
static GLuint lightingProgram;
static GLuint lightningLocationProgram;
static GLuint realisticDisplayProgram;
static GLuint skyBackgroundDisplayProgram;
static GLuint temperatureDisplayProgram;
static GLuint airQualityDisplayProgram;
static GLuint humidityDisplayProgram;
static GLuint universalDisplayProgram;
static GLuint IRtempDisplayProgram;
static GLuint isolateBrightPartsProgram;
static GLuint bloomBlurProgram;
static GLuint postProcessingProgram;
static GLuint precipitationProgram;
static GLuint precipDisplayProgram;

static GLuint precipitationVao_0 = 0, precipitationVao_1 = 0;
static GLuint precipVertexBuffer_0 = 0, precipVertexBuffer_1 = 0;
static GLuint precipitationTF_0 = 0, precipitationTF_1 = 0;
static bool precip_even = true;
static int num_droplets = 8000;
static float inactive_droplets_count = 0.0f;

typedef struct {
    int width;
    int height;
    float texelSizeX;
    float texelSizeY;
    GLuint texture;
    GLuint frameBuffer;
} FBO;

static FBO fbo_create(int w, int h, GLint internalFormat, GLenum format, GLenum type, GLint filter, GLint wrap) {
    FBO f;
    f.width = w;
    f.height = h;
    f.texelSizeX = 1.0f / (float)w;
    f.texelSizeY = 1.0f / (float)h;

    glGenTextures(1, &f.texture);
    glBindTexture(GL_TEXTURE_2D, f.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, NULL);

    glGenFramebuffers(1, &f.frameBuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, f.frameBuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, f.texture, 0);
    glViewport(0, 0, w, h);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return f;
}

static void fbo_free(FBO* f) {
    if (f->frameBuffer) { glDeleteFramebuffers(1, &f->frameBuffer); f->frameBuffer = 0; }
    if (f->texture) { glDeleteTextures(1, &f->texture); f->texture = 0; }
}

static GLuint baseTexture_0 = 0, baseTexture_1 = 0;
static GLuint waterTexture_0 = 0, waterTexture_1 = 0;
static GLuint wallTexture_0 = 0, wallTexture_1 = 0;
static GLuint lightTexture_0 = 0, lightTexture_1 = 0;
static GLuint halfLightTexture_0 = 0, halfLightTexture_1 = 0; // half-res lighting textures
static GLuint curlTexture = 0, vortForceTexture = 0;
static GLuint precipitationFeedbackTexture = 0, precipitationDepositionTexture = 0;
static GLuint lightningDataTexture = 0;

static GLuint frameBuff_0 = 0, frameBuff_1 = 0;
static GLuint curlFrameBuff = 0, vortForceFrameBuff = 0;
static GLuint lightFrameBuff_0 = 0, lightFrameBuff_1 = 0;
static GLuint halfLightFrameBuff_0 = 0, halfLightFrameBuff_1 = 0; // half-res lighting FBOs
static GLuint precipitationFeedbackFrameBuff = 0;
static GLuint lightningDataFrameBuff = 0;

static FBO emittedLightFBO;
static FBO hdrFBO;
static FBO bloomFBOs[16];
static int bloom_count = 0;
static FBO ambientLightFBOs[16];
static int ambient_count = 0;

static GLuint noiseTexture = 0;
static GLuint surfaceTextureMap = 0;
static GLuint colorScalesTexture = 0;
static GLuint A380Texture = 0;
static GLuint A380_R_Texture = 0;
static GLuint A380GearTexture = 0;
static GLuint lightningTextures[10];

static GLuint fluidVao = 0, fluidVbo = 0;
static GLuint postVao = 0, postVbo = 0;

static void create_bloom_fbos(int w, int h) {
    for (int i = 0; i < bloom_count; i++) fbo_free(&bloomFBOs[i]);
    bloom_count = 0;
    int curW = w;
    int curH = h;
    for (int i = 0; i < 16; i++) {
        curW = w >> i;
        curH = h >> i;
        if (curW < 2 || curH < 2) break;
        bloomFBOs[i] = fbo_create(curW, curH, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloom_count++;
    }
}

static void create_ambient_fbos(void) {
    for (int i = 0; i < ambient_count; i++) fbo_free(&ambientLightFBOs[i]);
    ambient_count = 0;
    int curW = sim_res_x;
    int curH = sim_res_y;
    for (int i = 0; i < 16; i++) {
        curW = sim_res_x >> i;
        curH = sim_res_y >> i;
        if (curW < 2 || curH < 2) break;
        ambientLightFBOs[i] = fbo_create(curW, curH, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT);
        ambient_count++;
    }
}

static GLuint load_gl_texture(const char* path, bool mipmap, GLint wrapS) {
    int w, h, comp;
    stbi_set_flip_vertically_on_load(0);
    unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data) {
        fprintf(stderr, "Warning: failed to load texture: %s\n", path);
        GLuint dummy;
        glGenTextures(1, &dummy);
        glBindTexture(GL_TEXTURE_2D, dummy);
        unsigned char white[4] = {255, 255, 255, 255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
        return dummy;
    }
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (mipmap) {
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    stbi_image_free(data);
    return tex;
}

static float randf(void) {
    return (float)rand() / (float)RAND_MAX;
}

static void draw_lightning_brush(uint8_t* img, int w, int h, float cx, float cy, float radius, float b) {
    int r = (int)ceilf(radius);
    int minx = (int)floorf(cx - r);
    int maxx = (int)ceilf(cx + r);
    int miny = (int)floorf(cy - r);
    int maxy = (int)ceilf(cy + r);
    for (int y = miny; y <= maxy; y++) {
        if (y < 0 || y >= h) continue;
        for (int x = minx; x <= maxx; x++) {
            if (x < 0 || x >= w) continue;
            float d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d2 <= radius * radius) {
                float falloff = 1.0f - sqrtf(d2) / (radius + 0.001f);
                float val = b * falloff * 255.0f;
                int idx = y * w + x;
                if ((uint8_t)val > img[idx]) img[idx] = (uint8_t)val;
            }
        }
    }
}

static void draw_lightning_line(uint8_t* img, int w, int h, float x0, float y0, float x1, float y1, float lw, float b) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    int steps = (int)ceilf(len * 2.0f);
    if (steps < 1) steps = 1;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        draw_lightning_brush(img, w, h, x0 + dx * t, y0 + dy * t, lw * 0.5f, b);
    }
}

static void draw_lightning_branch(uint8_t* img, int w, int h, float startX, float startY, float targetAngle, float lw) {
    float angle = targetAngle;
    float curX = startX;
    float curY = startY;
    while (curY < (float)h) {
        float nextX = curX + sinf(angle) * 3.0f;
        float nextY = curY + cosf(angle) * 3.0f;
        angle += (randf() - 0.5f) * 0.7f;
        angle -= (angle - targetAngle) * 0.08f;
        float b = (lw * lw) / 81.0f;
        if (b > 1.0f) b = 1.0f;
        draw_lightning_line(img, w, h, curX, curY, nextX, nextY, lw, b);
        curX = nextX;
        curY = nextY;
        if (randf() < 0.018f) {
            lw -= 0.3f;
            if (lw < 0.5f) return;
            if (randf() < 0.1f) {
                draw_lightning_branch(img, w, h, nextX, nextY, targetAngle + (randf() - 0.5f) * 1.5f, lw);
            }
        }
    }
}

static void generate_lightning_bolt(uint8_t* img, int w, int h) {
    float startX = w / 2.0f;
    float startY = 0.0f;
    float angle = PI / 6.0f;
    float lineWidth = 8.0f;
    float targetAngle = 0.0f;
    while (startY < (float)h) {
        float nextX = startX + sinf(angle) * 3.0f;
        float nextY = startY + cosf(angle) * 3.0f;
        angle += (randf() - 0.5f) * 1.4f;
        angle -= (angle - targetAngle) * 0.08f;
        float b = (lineWidth * lineWidth) / 64.0f;
        if (b > 1.0f) b = 1.0f;
        draw_lightning_line(img, w, h, startX, startY, nextX, nextY, lineWidth, b);
        if (randf() < 0.02f * (1.0f - nextY / (float)h)) {
            draw_lightning_branch(img, w, h, nextX, nextY, targetAngle + (randf() - 0.5f) * 2.5f, lineWidth * 0.6f);
        }
        startX = nextX;
        startY = nextY;
    }
}

static void init_lightning_textures(void) {
    int w = 512, h = 1024;
    uint8_t* buf = (uint8_t*)calloc(w * h, 1);
    for (int i = 0; i < 10; i++) {
        memset(buf, 0, w * h);
        generate_lightning_bolt(buf, w, h);
        glGenTextures(1, &lightningTextures[i]);
        glBindTexture(GL_TEXTURE_2D, lightningTextures[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, buf);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    free(buf);
}

static float initial_T[504];

static void init_temperature_profile(void) {
    dry_lapse = (gui.simHeight * gui.dryLapseRate) / 1000.0f;
    cell_height = gui.simHeight / (float)sim_res_y;
    for (int y = 0; y < sim_res_y + 1; y++) {
        float alt = (float)y / (float)(sim_res_y + 1) * gui.simHeight;
        float realT = map_range(alt, 0.0f, 12000.0f, 15.0f, -70.0f);
        if (realT < -60.0f) realT = -60.0f;
        initial_T[y] = CtoK(realT) + (float)y / (float)sim_res_y * dry_lapse;
    }
}

static void update_sunlight(float delta_hours) {
    if (delta_hours != 0.0f) {
        gui.timeOfDay += delta_hours;
        if (gui.timeOfDay >= 24.0f) gui.timeOfDay -= 24.0f;
        if (gui.timeOfDay < 0.0f) gui.timeOfDay += 24.0f;
    }
    float timeOfDayRad = (gui.timeOfDay / 24.0f) * 2.0f * PI - PI * 0.5f;
    float tiltDeg = sinf(gui.month * 0.5236f - 1.92f) * 23.5f;
    float t = tiltDeg * degToRad;
    float l = gui.latitude * degToRad;
    gui.sunAngle = asinf(sinf(t) * sinf(l) + cosf(t) * cosf(l) * sinf(timeOfDayRad)) * radToDeg;
    if (gui.latitude - tiltDeg < 0.0f) {
        gui.sunAngle = 180.0f - gui.sunAngle;
    }
    float solarZenithAngleDeg = gui.sunAngle - 90.0f;
    float solarZenithAngle = solarZenithAngleDeg * degToRad;
    sun_is_up = fabsf(solarZenithAngle) < 85.0f * degToRad;

    float sunIntensity = gui.sunIntensity * powf(clampf(sinf((180.0f - gui.sunAngle) * degToRad), 0.0f, 1.0f), 0.1f) * 1300.0f;
    min_shadow_light = map_range_C(fabsf(solarZenithAngleDeg), 100.0f, 85.0f, 0.005f, 0.040f);

    glUseProgram(boundaryProgram);
    glUniform1f(glGetUniformLocation(boundaryProgram, "sunAngle"), solarZenithAngle);

    glUseProgram(lightingProgram);
    glUniform1f(glGetUniformLocation(lightingProgram, "sunIntensity"), sunIntensity);
    glUniform1f(glGetUniformLocation(lightingProgram, "sunAngle"), solarZenithAngle);

    glUseProgram(realisticDisplayProgram);
    glUniform1f(glGetUniformLocation(realisticDisplayProgram, "sunAngle"), solarZenithAngle);
    glUniform1f(glGetUniformLocation(realisticDisplayProgram, "minShadowLight"), min_shadow_light);

    glUseProgram(skyBackgroundDisplayProgram);
    glUniform1f(glGetUniformLocation(skyBackgroundDisplayProgram, "minShadowLight"), min_shadow_light);
}

static void set_gui_uniforms(void) {
    glUseProgram(boundaryProgram);
    glUniform1f(glGetUniformLocation(boundaryProgram, "vorticity"), gui.vorticity);
    glUniform1f(glGetUniformLocation(boundaryProgram, "landEvaporation"), gui.landEvaporation);
    glUniform1f(glGetUniformLocation(boundaryProgram, "waterEvaporation"), gui.waterEvaporation);
    glUniform1f(glGetUniformLocation(boundaryProgram, "dynamicWaterTemperature"), gui.dynamicWaterTemperature ? 1.0f : 0.0f);
    glUniform1f(glGetUniformLocation(boundaryProgram, "evapHeat"), gui.evapHeat);
    glUniform1f(glGetUniformLocation(boundaryProgram, "waterWeight"), gui.waterWeight);

    glUseProgram(velocityProgram);
    glUniform1f(glGetUniformLocation(velocityProgram, "dragMultiplier"), gui.dragMultiplier);
    glUniform1f(glGetUniformLocation(velocityProgram, "wind"), gui.wind);

    glUseProgram(lightingProgram);
    glUniform1f(glGetUniformLocation(lightingProgram, "waterTemperature"), CtoK(gui.waterTemperature));
    glUniform1f(glGetUniformLocation(lightingProgram, "greenhouseGases"), gui.greenhouseGases);
    glUniform1f(glGetUniformLocation(lightingProgram, "waterGreenHouseEffect"), gui.waterGreenHouseEffect);
    glUniform1f(glGetUniformLocation(lightingProgram, "IR_rate"), gui.IR_rate);

    glUseProgram(advectionProgram);
    glUniform1f(glGetUniformLocation(advectionProgram, "evapHeat"), gui.evapHeat);
    glUniform1f(glGetUniformLocation(advectionProgram, "meltingHeat"), gui.meltingHeat);
    glUniform1f(glGetUniformLocation(advectionProgram, "condensationRate"), gui.condensationRate);
    glUniform1f(glGetUniformLocation(advectionProgram, "globalDrying"), gui.globalDrying);
    glUniform1f(glGetUniformLocation(advectionProgram, "globalHeating"), gui.globalHeating);
    glUniform1f(glGetUniformLocation(advectionProgram, "soundingForcing"), gui.soundingForcing);
    glUniform1f(glGetUniformLocation(advectionProgram, "globalEffectsStartAlt"), gui.globalEffectsStartAlt / gui.simHeight);
    glUniform1f(glGetUniformLocation(advectionProgram, "globalEffectsEndAlt"), gui.globalEffectsEndAlt / gui.simHeight);
    glUniform1f(glGetUniformLocation(advectionProgram, "waterTemperature"), CtoK(gui.waterTemperature));

    glUseProgram(postProcessingProgram);
    glUniform1f(glGetUniformLocation(postProcessingProgram, "exposure"), gui.exposure);

    glUseProgram(precipitationProgram);
    glUniform1f(glGetUniformLocation(precipitationProgram, "evapHeat"), gui.evapHeat);
    glUniform1f(glGetUniformLocation(precipitationProgram, "meltingHeat"), gui.meltingHeat);
    glUniform1f(glGetUniformLocation(precipitationProgram, "aboveZeroThreshold"), gui.aboveZeroThreshold);
    glUniform1f(glGetUniformLocation(precipitationProgram, "subZeroThreshold"), gui.subZeroThreshold);
    glUniform1f(glGetUniformLocation(precipitationProgram, "spawnChanceMult"), gui.spawnChance);
    glUniform1f(glGetUniformLocation(precipitationProgram, "snowDensity"), gui.snowDensity);
    glUniform1f(glGetUniformLocation(precipitationProgram, "fallSpeed"), gui.fallSpeed);
    glUniform1f(glGetUniformLocation(precipitationProgram, "growthRate0C"), gui.growthRate0C);
    glUniform1f(glGetUniformLocation(precipitationProgram, "growthRate_30C"), gui.growthRate_30C);
    glUniform1f(glGetUniformLocation(precipitationProgram, "freezingRate"), gui.freezingRate);
    glUniform1f(glGetUniformLocation(precipitationProgram, "meltingRate"), gui.meltingRate);
    glUniform1f(glGetUniformLocation(precipitationProgram, "evapRate"), gui.evapRate);
}

static void apply_constant_uniforms(void) {
    float texelSizeX = 1.0f / (float)sim_res_x;
    float texelSizeY = 1.0f / (float)sim_res_y;

    glUseProgram(setupProgram);
    glUniform2f(glGetUniformLocation(setupProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform2f(glGetUniformLocation(setupProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform1f(glGetUniformLocation(setupProgram, "dryLapse"), dry_lapse);
    glUniform1f(glGetUniformLocation(setupProgram, "simHeight"), gui.simHeight);
    glUniform4fv(glGetUniformLocation(setupProgram, "initial_Tv"), 126, initial_T);

    glUseProgram(advectionProgram);
    glUniform1i(glGetUniformLocation(advectionProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(advectionProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(advectionProgram, "wallTex"), 2);
    glUniform2f(glGetUniformLocation(advectionProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform2f(glGetUniformLocation(advectionProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform4fv(glGetUniformLocation(advectionProgram, "initial_Tv"), 126, initial_T);
    glUniform1f(glGetUniformLocation(advectionProgram, "dryLapse"), dry_lapse);
    glUniform1f(glGetUniformLocation(advectionProgram, "waterTemperature"), CtoK(gui.waterTemperature));

    glUseProgram(pressureProgram);
    glUniform1i(glGetUniformLocation(pressureProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(pressureProgram, "wallTex"), 1);
    glUniform2f(glGetUniformLocation(pressureProgram, "texelSize"), texelSizeX, texelSizeY);

    glUseProgram(velocityProgram);
    glUniform1i(glGetUniformLocation(velocityProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(velocityProgram, "wallTex"), 1);
    glUniform2f(glGetUniformLocation(velocityProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform4fv(glGetUniformLocation(velocityProgram, "initial_Tv"), 126, initial_T);

    glUseProgram(vorticityProgram);
    glUniform2f(glGetUniformLocation(vorticityProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(vorticityProgram, "curlTex"), 0);

    glUseProgram(boundaryProgram);
    glUniform1i(glGetUniformLocation(boundaryProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(boundaryProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(boundaryProgram, "vortForceTex"), 2);
    glUniform1i(glGetUniformLocation(boundaryProgram, "wallTex"), 3);
    glUniform1i(glGetUniformLocation(boundaryProgram, "lightTex"), 4);
    glUniform1i(glGetUniformLocation(boundaryProgram, "precipFeedbackTex"), 5);
    glUniform1i(glGetUniformLocation(boundaryProgram, "precipDepositionTex"), 6);
    glUniform2f(glGetUniformLocation(boundaryProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(boundaryProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1f(glGetUniformLocation(boundaryProgram, "dryLapse"), dry_lapse);
    glUniform4fv(glGetUniformLocation(boundaryProgram, "initial_Tv"), 126, initial_T);
    glUniform1i(glGetUniformLocation(boundaryProgram, "allowCaves"), gui.allowCaves ? 1 : 0);

    glUseProgram(curlProgram);
    glUniform2f(glGetUniformLocation(curlProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(curlProgram, "baseTex"), 0);

    glUseProgram(lightingProgram);
    glUniform2f(glGetUniformLocation(lightingProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(lightingProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(lightingProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(lightingProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(lightingProgram, "wallTex"), 2);
    glUniform1i(glGetUniformLocation(lightingProgram, "lightTex"), 3);
    glUniform1f(glGetUniformLocation(lightingProgram, "dryLapse"), dry_lapse);

    glUseProgram(skyBackgroundDisplayProgram);
    glUniform2f(glGetUniformLocation(skyBackgroundDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(skyBackgroundDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1f(glGetUniformLocation(skyBackgroundDisplayProgram, "simHeight"), gui.simHeight);
    glUniform1i(glGetUniformLocation(skyBackgroundDisplayProgram, "lightTex"), 3);
    glUniform1i(glGetUniformLocation(skyBackgroundDisplayProgram, "ambientLightTex"), 9);
    glUniform1i(glGetUniformLocation(skyBackgroundDisplayProgram, "precipFeedbackTex"), 7);
    glUniform1i(glGetUniformLocation(skyBackgroundDisplayProgram, "planeTex"), 8);
    glUniform1i(glGetUniformLocation(skyBackgroundDisplayProgram, "planeGearTex"), 10);

    glUseProgram(realisticDisplayProgram);
    glUniform2f(glGetUniformLocation(realisticDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(realisticDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "wallTex"), 2);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "lightTex"), 3);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "noiseTex"), 4);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "surfaceTextureMap"), 5);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "curlTex"), 6);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "lightningTex"), 7);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "lightningDataTex"), 8);
    glUniform1i(glGetUniformLocation(realisticDisplayProgram, "ambientLightTex"), 9);
    glUniform1f(glGetUniformLocation(realisticDisplayProgram, "dryLapse"), dry_lapse);
    glUniform1f(glGetUniformLocation(realisticDisplayProgram, "cellHeight"), cell_height);

    glUseProgram(temperatureDisplayProgram);
    glUniform2f(glGetUniformLocation(temperatureDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(temperatureDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(temperatureDisplayProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(temperatureDisplayProgram, "wallTex"), 2);
    glUniform1i(glGetUniformLocation(temperatureDisplayProgram, "colorScalesTex"), 9);
    glUniform1f(glGetUniformLocation(temperatureDisplayProgram, "dryLapse"), dry_lapse);

    glUseProgram(airQualityDisplayProgram);
    glUniform2f(glGetUniformLocation(airQualityDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(airQualityDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(airQualityDisplayProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(airQualityDisplayProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(airQualityDisplayProgram, "wallTex"), 2);
    glUniform1i(glGetUniformLocation(airQualityDisplayProgram, "colorScalesTex"), 9);
    glUniform1f(glGetUniformLocation(airQualityDisplayProgram, "dryLapse"), dry_lapse);

    glUseProgram(humidityDisplayProgram);
    glUniform2f(glGetUniformLocation(humidityDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(humidityDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(humidityDisplayProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(humidityDisplayProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(humidityDisplayProgram, "wallTex"), 2);
    glUniform1i(glGetUniformLocation(humidityDisplayProgram, "colorScalesTex"), 9);
    glUniform1f(glGetUniformLocation(humidityDisplayProgram, "dryLapse"), dry_lapse);

    glUseProgram(universalDisplayProgram);
    glUniform2f(glGetUniformLocation(universalDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(universalDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(universalDisplayProgram, "anyTex"), 0);
    glUniform1i(glGetUniformLocation(universalDisplayProgram, "wallTex"), 2);

    glUseProgram(IRtempDisplayProgram);
    glUniform2f(glGetUniformLocation(IRtempDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(IRtempDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(IRtempDisplayProgram, "lightTex"), 0);
    glUniform1i(glGetUniformLocation(IRtempDisplayProgram, "wallTex"), 2);

    glUseProgram(postProcessingProgram);
    glUniform1i(glGetUniformLocation(postProcessingProgram, "hdrTex"), 0);
    glUniform1i(glGetUniformLocation(postProcessingProgram, "bloomTex"), 1);

    glUseProgram(isolateBrightPartsProgram);
    glUniform1i(glGetUniformLocation(isolateBrightPartsProgram, "hdrTex"), 0);

    glUseProgram(lightningLocationProgram);
    glUniform1i(glGetUniformLocation(lightningLocationProgram, "precipFeedbackTex"), 0);
    glUniform2f(glGetUniformLocation(lightningLocationProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(lightningLocationProgram, "texelSize"), texelSizeX, texelSizeY);

    glUseProgram(precipitationProgram);
    glUniform1i(glGetUniformLocation(precipitationProgram, "baseTex"), 0);
    glUniform1i(glGetUniformLocation(precipitationProgram, "waterTex"), 1);
    glUniform1i(glGetUniformLocation(precipitationProgram, "lightningDataTex"), 2);
    glUniform2f(glGetUniformLocation(precipitationProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(precipitationProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1f(glGetUniformLocation(precipitationProgram, "dryLapse"), dry_lapse);
    glUniform1f(glGetUniformLocation(precipitationProgram, "numDroplets"), (float)num_droplets);
    glUniform1f(glGetUniformLocation(precipitationProgram, "inactiveDroplets"), inactive_droplets_count);

    glUseProgram(precipDisplayProgram);
    glUniform2f(glGetUniformLocation(precipDisplayProgram, "resolution"), (float)sim_res_x, (float)sim_res_y);
    glUniform2f(glGetUniformLocation(precipDisplayProgram, "texelSize"), texelSizeX, texelSizeY);
    glUniform1i(glGetUniformLocation(precipDisplayProgram, "waterTex"), 0);
    glUniform1i(glGetUniformLocation(precipDisplayProgram, "wallTex"), 2);

    set_gui_uniforms();
}

static void free_simulation_textures(void) {
    if (baseTexture_0) glDeleteTextures(1, &baseTexture_0);
    if (baseTexture_1) glDeleteTextures(1, &baseTexture_1);
    if (waterTexture_0) glDeleteTextures(1, &waterTexture_0);
    if (waterTexture_1) glDeleteTextures(1, &waterTexture_1);
    if (wallTexture_0) glDeleteTextures(1, &wallTexture_0);
    if (wallTexture_1) glDeleteTextures(1, &wallTexture_1);
    if (lightTexture_0) glDeleteTextures(1, &lightTexture_0);
    if (lightTexture_1) glDeleteTextures(1, &lightTexture_1);
    if (halfLightTexture_0) { glDeleteTextures(1, &halfLightTexture_0); halfLightTexture_0 = 0; }
    if (halfLightTexture_1) { glDeleteTextures(1, &halfLightTexture_1); halfLightTexture_1 = 0; }
    if (curlTexture) glDeleteTextures(1, &curlTexture);
    if (vortForceTexture) glDeleteTextures(1, &vortForceTexture);
    if (precipitationFeedbackTexture) glDeleteTextures(1, &precipitationFeedbackTexture);
    if (precipitationDepositionTexture) glDeleteTextures(1, &precipitationDepositionTexture);
    if (lightningDataTexture) glDeleteTextures(1, &lightningDataTexture);

    if (frameBuff_0) glDeleteFramebuffers(1, &frameBuff_0);
    if (frameBuff_1) glDeleteFramebuffers(1, &frameBuff_1);
    if (curlFrameBuff) glDeleteFramebuffers(1, &curlFrameBuff);
    if (vortForceFrameBuff) glDeleteFramebuffers(1, &vortForceFrameBuff);
    if (lightFrameBuff_0) glDeleteFramebuffers(1, &lightFrameBuff_0);
    if (lightFrameBuff_1) glDeleteFramebuffers(1, &lightFrameBuff_1);
    if (halfLightFrameBuff_0) { glDeleteFramebuffers(1, &halfLightFrameBuff_0); halfLightFrameBuff_0 = 0; }
    if (halfLightFrameBuff_1) { glDeleteFramebuffers(1, &halfLightFrameBuff_1); halfLightFrameBuff_1 = 0; }
    if (precipitationFeedbackFrameBuff) glDeleteFramebuffers(1, &precipitationFeedbackFrameBuff);
    if (lightningDataFrameBuff) glDeleteFramebuffers(1, &lightningDataFrameBuff);

    if (precipitationVao_0) { glDeleteVertexArrays(1, &precipitationVao_0); precipitationVao_0 = 0; }
    if (precipitationVao_1) { glDeleteVertexArrays(1, &precipitationVao_1); precipitationVao_1 = 0; }
    if (precipVertexBuffer_0) { glDeleteBuffers(1, &precipVertexBuffer_0); precipVertexBuffer_0 = 0; }
    if (precipVertexBuffer_1) { glDeleteBuffers(1, &precipVertexBuffer_1); precipVertexBuffer_1 = 0; }
    if (precipitationTF_0) { glDeleteTransformFeedbacks(1, &precipitationTF_0); precipitationTF_0 = 0; }
    if (precipitationTF_1) { glDeleteTransformFeedbacks(1, &precipitationTF_1); precipitationTF_1 = 0; }

    fbo_free(&emittedLightFBO);
}

static void init_precipitation_buffers(void) {
    if (precipitationVao_0) { glDeleteVertexArrays(1, &precipitationVao_0); precipitationVao_0 = 0; }
    if (precipitationVao_1) { glDeleteVertexArrays(1, &precipitationVao_1); precipitationVao_1 = 0; }
    if (precipVertexBuffer_0) { glDeleteBuffers(1, &precipVertexBuffer_0); precipVertexBuffer_0 = 0; }
    if (precipVertexBuffer_1) { glDeleteBuffers(1, &precipVertexBuffer_1); precipVertexBuffer_1 = 0; }
    if (precipitationTF_0) { glDeleteTransformFeedbacks(1, &precipitationTF_0); precipitationTF_0 = 0; }
    if (precipitationTF_1) { glDeleteTransformFeedbacks(1, &precipitationTF_1); precipitationTF_1 = 0; }

    num_droplets = gui.dropletCount;
    if (num_droplets < 1000) num_droplets = 1000;
    if (num_droplets > 30000) num_droplets = 30000;

    float* rainDrops = (float*)malloc(num_droplets * 5 * sizeof(float));
    if (!rainDrops) return;
    for (int i = 0; i < num_droplets; i++) {
        rainDrops[i * 5 + 0] = (float)rand() / (float)RAND_MAX; // X
        rainDrops[i * 5 + 1] = (float)rand() / (float)RAND_MAX; // Y
        rainDrops[i * 5 + 2] = -10.0f + ((float)rand() / (float)RAND_MAX); // Inactive
        rainDrops[i * 5 + 3] = (float)rand() / (float)RAND_MAX; // Ice
        rainDrops[i * 5 + 4] = (float)rand() / (float)RAND_MAX; // Density
    }

    // Ping buffer 0
    glGenVertexArrays(1, &precipitationVao_0);
    glBindVertexArray(precipitationVao_0);
    glGenBuffers(1, &precipVertexBuffer_0);
    glBindBuffer(GL_ARRAY_BUFFER, precipVertexBuffer_0);
    glBufferData(GL_ARRAY_BUFFER, num_droplets * 5 * sizeof(float), rainDrops, GL_DYNAMIC_COPY);

    glEnableVertexAttribArray(0); // dropPosition
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1); // mass
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2); // density
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(4 * sizeof(float)));

    glGenTransformFeedbacks(1, &precipitationTF_0);
    glBindTransformFeedback(GL_TRANSFORM_FEEDBACK, precipitationTF_0);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, precipVertexBuffer_0);
    glBindTransformFeedback(GL_TRANSFORM_FEEDBACK, 0);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);

    // Pong buffer 1
    glGenVertexArrays(1, &precipitationVao_1);
    glBindVertexArray(precipitationVao_1);
    glGenBuffers(1, &precipVertexBuffer_1);
    glBindBuffer(GL_ARRAY_BUFFER, precipVertexBuffer_1);
    glBufferData(GL_ARRAY_BUFFER, num_droplets * 5 * sizeof(float), rainDrops, GL_DYNAMIC_COPY);

    glEnableVertexAttribArray(0); // dropPosition
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1); // mass
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2); // density
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(4 * sizeof(float)));

    glGenTransformFeedbacks(1, &precipitationTF_1);
    glBindTransformFeedback(GL_TRANSFORM_FEEDBACK, precipitationTF_1);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, precipVertexBuffer_1);
    glBindTransformFeedback(GL_TRANSFORM_FEEDBACK, 0);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);

    free(rainDrops);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    precip_even = true;
    inactive_droplets_count = (float)num_droplets * 0.95f;
}

static void init_simulation_textures_and_fbos(void) {
    free_simulation_textures();

    sim_aspect = (float)sim_res_x / (float)sim_res_y;

    glGenTextures(1, &baseTexture_0);
    glBindTexture(GL_TEXTURE_2D, baseTexture_0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &baseTexture_1);
    glBindTexture(GL_TEXTURE_2D, baseTexture_1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &waterTexture_0);
    glBindTexture(GL_TEXTURE_2D, waterTexture_0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &waterTexture_1);
    glBindTexture(GL_TEXTURE_2D, waterTexture_1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &wallTexture_0);
    glBindTexture(GL_TEXTURE_2D, wallTexture_0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8I, sim_res_x, sim_res_y, 0, GL_RGBA_INTEGER, GL_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &wallTexture_1);
    glBindTexture(GL_TEXTURE_2D, wallTexture_1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8I, sim_res_x, sim_res_y, 0, GL_RGBA_INTEGER, GL_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    emittedLightFBO = fbo_create(sim_res_x, sim_res_y, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &lightTexture_0);
    glBindTexture(GL_TEXTURE_2D, lightTexture_0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &lightTexture_1);
    glBindTexture(GL_TEXTURE_2D, lightTexture_1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Half-res lighting textures (600x150 for 1200x300 sim) - 4x less bandwidth
    int hLW = sim_res_x / 2, hLH = sim_res_y / 2;
    if (hLW < 1) hLW = 1;
    if (hLH < 1) hLH = 1;
    glGenTextures(1, &halfLightTexture_0);
    glBindTexture(GL_TEXTURE_2D, halfLightTexture_0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, hLW, hLH, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);

    glGenTextures(1, &halfLightTexture_1);
    glBindTexture(GL_TEXTURE_2D, halfLightTexture_1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, hLW, hLH, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);

    glGenTextures(1, &curlTexture);
    glBindTexture(GL_TEXTURE_2D, curlTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, sim_res_x, sim_res_y, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &vortForceTexture);
    glBindTexture(GL_TEXTURE_2D, vortForceTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, sim_res_x, sim_res_y, 0, GL_RG, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &precipitationFeedbackTexture);
    glBindTexture(GL_TEXTURE_2D, precipitationFeedbackTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, sim_res_x, sim_res_y, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &precipitationDepositionTexture);
    glBindTexture(GL_TEXTURE_2D, precipitationDepositionTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, sim_res_x, sim_res_y, 0, GL_RG, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &lightningDataTexture);
    glBindTexture(GL_TEXTURE_2D, lightningDataTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 1, 1, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenFramebuffers(1, &frameBuff_0);
    glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, baseTexture_0, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, waterTexture_0, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, wallTexture_0, 0);

    glGenFramebuffers(1, &frameBuff_1);
    glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_1);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, baseTexture_1, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, waterTexture_1, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, wallTexture_1, 0);

    glGenFramebuffers(1, &curlFrameBuff);
    glBindFramebuffer(GL_FRAMEBUFFER, curlFrameBuff);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, curlTexture, 0);

    glGenFramebuffers(1, &vortForceFrameBuff);
    glBindFramebuffer(GL_FRAMEBUFFER, vortForceFrameBuff);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, vortForceTexture, 0);

    glGenFramebuffers(1, &lightFrameBuff_0);
    glBindFramebuffer(GL_FRAMEBUFFER, lightFrameBuff_0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, lightTexture_0, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, emittedLightFBO.texture, 0);

    glGenFramebuffers(1, &lightFrameBuff_1);
    glBindFramebuffer(GL_FRAMEBUFFER, lightFrameBuff_1);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, lightTexture_1, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, emittedLightFBO.texture, 0);

    // Half-res lighting FBOs (ping-pong, no emittedLight attachment needed)
    glGenFramebuffers(1, &halfLightFrameBuff_0);
    glBindFramebuffer(GL_FRAMEBUFFER, halfLightFrameBuff_0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, halfLightTexture_0, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, emittedLightFBO.texture, 0);

    glGenFramebuffers(1, &halfLightFrameBuff_1);
    glBindFramebuffer(GL_FRAMEBUFFER, halfLightFrameBuff_1);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, halfLightTexture_1, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, emittedLightFBO.texture, 0);

    glGenFramebuffers(1, &precipitationFeedbackFrameBuff);
    glBindFramebuffer(GL_FRAMEBUFFER, precipitationFeedbackFrameBuff);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, precipitationFeedbackTexture, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, precipitationDepositionTexture, 0);

    glGenFramebuffers(1, &lightningDataFrameBuff);
    glBindFramebuffer(GL_FRAMEBUFFER, lightningDataFrameBuff);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, lightningDataTexture, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    create_ambient_fbos();
    apply_constant_uniforms();
    init_precipitation_buffers();
}

static void init_geometry(void) {
    float fluidQuad[16] = {
        1.0f, -1.0f, (float)sim_res_x * 1.0000001f, 0.0f,
       -1.0f, -1.0f, 0.0f, 0.0f,
        1.0f,  1.0f, (float)sim_res_x * 1.0000001f, (float)sim_res_y * 1.0000001f,
       -1.0f,  1.0f, 0.0f, (float)sim_res_y * 1.0000001f
    };

    if (!fluidVao) glGenVertexArrays(1, &fluidVao);
    if (!fluidVbo) glGenBuffers(1, &fluidVbo);

    glBindVertexArray(fluidVao);
    glBindBuffer(GL_ARRAY_BUFFER, fluidVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(fluidQuad), fluidQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    float postQuad[16] = {
        1.0f, -1.0f, 1.0f, 0.0f,
       -1.0f, -1.0f, 0.0f, 0.0f,
        1.0f,  1.0f, 1.0f, 1.0f,
       -1.0f,  1.0f, 0.0f, 1.0f
    };

    if (!postVao) glGenVertexArrays(1, &postVao);
    if (!postVbo) glGenBuffers(1, &postVbo);

    glBindVertexArray(postVao);
    glBindBuffer(GL_ARRAY_BUFFER, postVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(postQuad), postQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    glBindVertexArray(0);
}

static void change_resolution(int new_x, int new_y) {
    if (new_x == sim_res_x && new_y == sim_res_y) return;
    sim_res_x = new_x;
    sim_res_y = new_y;
    init_temperature_profile();
    init_geometry();
    init_simulation_textures_and_fbos();
    camera_init();
}

static void run_setup_step(void) {
    glDisable(GL_BLEND);
    glViewport(0, 0, sim_res_x, sim_res_y);
    glUseProgram(setupProgram);
    glUniform1f(glGetUniformLocation(setupProgram, "seed"), gui.setupTerrainSeed);
    glUniform1f(glGetUniformLocation(setupProgram, "heightMult"), gui.setupTerrainHeight);

    GLenum bufs[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };

    glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_0);
    glDrawBuffers(3, bufs);
    glBindVertexArray(fluidVao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_1);
    glDrawBuffers(3, bufs);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void run_simulation_iterations(void) {
    if (gui.paused) return;

    if (gui.dayNightCycle) {
        update_sunlight(TIME_PER_ITERATION * (float)gui.iterPerFrame);
    }

    glDisable(GL_BLEND);
    glViewport(0, 0, sim_res_x, sim_res_y);
    glBindVertexArray(fluidVao);

    int inputType = -1;
    if (left_mouse_down) {
        inputType = (int)gui.tool;
        float intensity = gui.brushIntensity;
        if (ctrl_pressed || right_mouse_down) intensity *= -1.0f;

        float posXinSim = gui.wholeWidth ? -1.0f : (gui.wrapHorizontally ? fmod_wrap(mouse_xin_sim, 1.0f) : clampf(mouse_xin_sim, 0.0f, 1.0f));
        float moveX = mouse_xin_sim - prev_mouse_xin_sim;
        float moveY = mouse_yin_sim - prev_mouse_yin_sim;

        glUseProgram(advectionProgram);
        glUniform4f(glGetUniformLocation(advectionProgram, "userInputValues"), posXinSim, mouse_yin_sim, intensity, gui.brushSize * 0.5f);
        glUniform2f(glGetUniformLocation(advectionProgram, "userInputMove"), moveX, moveY);
        glUniform1i(glGetUniformLocation(advectionProgram, "wrapHorizontally"), gui.wrapHorizontally ? 1 : 0);
    }
    glUseProgram(advectionProgram);
    glUniform1i(glGetUniformLocation(advectionProgram, "userInputType"), inputType);

    for (int iter = 0; iter < gui.iterPerFrame; iter++) {
        // 1. Velocity
        glUseProgram(velocityProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, wallTexture_0);
        glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_1);
        GLenum bufsVel[3] = { GL_COLOR_ATTACHMENT0, GL_NONE, GL_COLOR_ATTACHMENT2 };
        glDrawBuffers(3, bufsVel);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 2. Curl
        glUseProgram(curlProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_1);
        glBindFramebuffer(GL_FRAMEBUFFER, curlFrameBuff);
        GLenum bufsCurl[1] = { GL_COLOR_ATTACHMENT0 };
        glDrawBuffers(1, bufsCurl);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 3. Vorticity
        glUseProgram(vorticityProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, curlTexture);
        glBindFramebuffer(GL_FRAMEBUFFER, vortForceFrameBuff);
        glDrawBuffers(1, bufsCurl);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 4. Boundary
        glUseProgram(boundaryProgram);
        glUniform1f(glGetUniformLocation(boundaryProgram, "iterNum"), (float)iter_num);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, waterTexture_1);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, vortForceTexture);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, wallTexture_1);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, lightTexture_0);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, precipitationFeedbackTexture);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, precipitationDepositionTexture);

        glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_0);
        GLenum bufsAll[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
        glDrawBuffers(3, bufsAll);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 5. Advection
        glUseProgram(advectionProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, waterTexture_0);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, wallTexture_0);
        glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_1);
        glDrawBuffers(3, bufsAll);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 6. Pressure
        glUseProgram(pressureProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, wallTexture_1);
        glBindFramebuffer(GL_FRAMEBUFFER, frameBuff_0);
        glDrawBuffers(3, bufsVel);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 7. Light — run at HALF resolution (sim_res_x/2 x sim_res_y/2) to cut bandwidth 4x
        // The lightingShader samples the previous half-res light texture, computes absorption and
        // IR exchange, and writes into the half-res ping-pong FBO.
        // realisticDisplayShader reads lightTexture_0 with GL_LINEAR -> free bilinear upscale.
        {
            int hLW = sim_res_x / 2; if (hLW < 1) hLW = 1;
            int hLH = sim_res_y / 2; if (hLH < 1) hLH = 1;
            glViewport(0, 0, hLW, hLH);

            glUseProgram(lightingProgram);
            // Pass half-res resolution so the top-of-screen guard works correctly
            glUniform2f(glGetUniformLocation(lightingProgram, "resolution"), (float)hLW, (float)hLH);
            glUniform2f(glGetUniformLocation(lightingProgram, "texelSize"),  1.0f/(float)hLW, 1.0f/(float)hLH);
            // iterNum for jitter seed
            glUniform1f(glGetUniformLocation(lightingProgram, "iterNum"), (float)iter_num);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, baseTexture_1);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, waterTexture_1);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, wallTexture_1);
            glActiveTexture(GL_TEXTURE3);

            GLenum bufsLight[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            if (light_even) {
                glBindTexture(GL_TEXTURE_2D, halfLightTexture_0);
                glBindFramebuffer(GL_FRAMEBUFFER, halfLightFrameBuff_1);
            } else {
                glBindTexture(GL_TEXTURE_2D, halfLightTexture_1);
                glBindFramebuffer(GL_FRAMEBUFFER, halfLightFrameBuff_0);
            }
            light_even = !light_even;

            glDrawBuffers(2, bufsLight);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

            // Restore sim viewport and re-sync lightTexture_0 to the active half-res result
            // so that boundaryShader (which reads lightTexture_0) still works.
            // We blit the half-res texture into the full-res lightTexture_0 via a simple
            // glBlitFramebuffer (scales up with GL_LINEAR).
            GLuint srcHalfFB  = light_even ? halfLightFrameBuff_1 : halfLightFrameBuff_0;
            glBindFramebuffer(GL_READ_FRAMEBUFFER, srcHalfFB);
            glReadBuffer(GL_COLOR_ATTACHMENT0);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, lightFrameBuff_0);
            GLenum drawBuf0 = GL_COLOR_ATTACHMENT0;
            glDrawBuffers(1, &drawBuf0);
            glBlitFramebuffer(0, 0, hLW, hLH,
                              0, 0, sim_res_x, sim_res_y,
                              GL_COLOR_BUFFER_BIT, GL_LINEAR);

            glViewport(0, 0, sim_res_x, sim_res_y);
        }

        // 8. Clear precipitation feedback & run transform feedback precipitation
        glBindFramebuffer(GL_FRAMEBUFFER, precipitationFeedbackFrameBuff);
        GLenum bufsPrecip[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glDrawBuffers(2, bufsPrecip);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        if (gui.enablePrecipitation && num_droplets > 0 && (iter % 2 == 0)) {
            GLuint srcVAO, destTF;
            if (precip_even) {
                srcVAO = precipitationVao_0;
                destTF = precipitationTF_1;
            } else {
                srcVAO = precipitationVao_1;
                destTF = precipitationTF_0;
            }
            precip_even = !precip_even;

            glUseProgram(precipitationProgram);
            glUniform1f(glGetUniformLocation(precipitationProgram, "iterNum"), (float)iter_num);
            glUniform1f(glGetUniformLocation(precipitationProgram, "inactiveDroplets"), inactive_droplets_count);

            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, baseTexture_1);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, waterTexture_1);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, lightningDataTexture);

            glBindVertexArray(srcVAO);
            glBindTransformFeedback(GL_TRANSFORM_FEEDBACK, destTF);
            glBeginTransformFeedback(GL_POINTS);

            glDrawBuffers(2, bufsPrecip);
            glDrawArrays(GL_POINTS, 0, num_droplets);

            glEndTransformFeedback();
            glBindTransformFeedback(GL_TRANSFORM_FEEDBACK, 0);

            if (iter_num % 300 == 0) {
                glReadBuffer(GL_COLOR_ATTACHMENT0);
                float sampleValues[4] = {0};
                glReadPixels(0, 0, 1, 1, GL_RGBA, GL_FLOAT, sampleValues);
                if (sampleValues[0] > 0.0f) {
                    inactive_droplets_count = sampleValues[0];
                }
            }

            glDisable(GL_BLEND);
            glBindVertexArray(fluidVao);
        }

        // 9. Update lightning location from precipitation feedback
        glUseProgram(lightningLocationProgram);
        glUniform1f(glGetUniformLocation(lightningLocationProgram, "iterNum"), (float)iter_num);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, precipitationFeedbackTexture);
        glBindFramebuffer(GL_FRAMEBUFFER, lightningDataFrameBuff);
        glDrawBuffers(1, bufsCurl);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        iter_num++;
    }
}

static void render_display(void) {
    float cursorType = 1.0f;
    if (gui.wholeWidth) {
        cursorType = 2.0f;
    } else if (setup_mode || (!left_mouse_down && !right_mouse_down && !b_pressed && gui.tool == TOOL_NONE)) {
        cursorType = 0.0f;
    }

    if (gui.displayMode == DISP_REAL) {
        // 1. Ambient Light Blur
        glBindVertexArray(postVao);
        glBindFramebuffer(GL_FRAMEBUFFER, ambientLightFBOs[0].frameBuffer);
        glViewport(0, 0, ambientLightFBOs[0].width, ambientLightFBOs[0].height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(bloomBlurProgram);
        glUniform1i(glGetUniformLocation(bloomBlurProgram, "bloomTexture"), 0);

        for (int blur = 0; blur < 2; blur++) {
            FBO* prev = &emittedLightFBO;
            for (int i = 1; i < ambient_count; i++) {
                FBO* dest = &ambientLightFBOs[i];
                glUniform2f(glGetUniformLocation(bloomBlurProgram, "texelSize"), prev->texelSizeX, prev->texelSizeY);
                glViewport(0, 0, dest->width, dest->height);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, prev->texture);
                glBindFramebuffer(GL_FRAMEBUFFER, dest->frameBuffer);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                prev = dest;
            }

            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            for (int i = ambient_count - 2; i >= 0; i--) {
                FBO* dest = &ambientLightFBOs[i];
                glUniform2f(glGetUniformLocation(bloomBlurProgram, "texelSize"), prev->texelSizeX, prev->texelSizeY);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, prev->texture);
                glViewport(0, 0, dest->width, dest->height);
                glBindFramebuffer(GL_FRAMEBUFFER, dest->frameBuffer);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                prev = dest;
            }
            glDisable(GL_BLEND);
        }

        // 2. Sky Background -> hdrFBO
        glBindVertexArray(fluidVao);
        glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO.frameBuffer);
        glViewport(0, 0, canvas_w, canvas_h);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(skyBackgroundDisplayProgram);
        glUniform2f(glGetUniformLocation(skyBackgroundDisplayProgram, "aspectRatios"), sim_aspect, canvas_aspect);
        glUniform3f(glGetUniformLocation(skyBackgroundDisplayProgram, "view"), cam.curXpos, cam.curYpos, cam.curZoom);
        glUniform1f(glGetUniformLocation(skyBackgroundDisplayProgram, "Xmult"), horizontal_display_mult);
        glUniform1f(glGetUniformLocation(skyBackgroundDisplayProgram, "iterNum"), (float)iter_num);

        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, lightTexture_0);
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, precipitationFeedbackTexture);
        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D, A380Texture);
        glActiveTexture(GL_TEXTURE9);
        glBindTexture(GL_TEXTURE_2D, ambientLightFBOs[0].texture);
        glActiveTexture(GL_TEXTURE10);
        glBindTexture(GL_TEXTURE_2D, A380GearTexture);

        GLenum bufsHdr[1] = { GL_COLOR_ATTACHMENT0 };
        glDrawBuffers(1, bufsHdr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 3. Realistic Display (Terrain, Clouds, Fire, Water, Smoke) -> hdrFBO
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glUseProgram(realisticDisplayProgram);
        glUniform2f(glGetUniformLocation(realisticDisplayProgram, "aspectRatios"), sim_aspect, canvas_aspect);
        glUniform3f(glGetUniformLocation(realisticDisplayProgram, "view"), cam.curXpos, cam.curYpos, cam.curZoom);
        glUniform4f(glGetUniformLocation(realisticDisplayProgram, "cursor"), mouse_xin_sim, mouse_yin_sim, gui.brushSize * 0.5f, cursorType);
        glUniform1f(glGetUniformLocation(realisticDisplayProgram, "Xmult"), horizontal_display_mult);
        glUniform1f(glGetUniformLocation(realisticDisplayProgram, "iterNum"), (float)iter_num);
        glUniform1f(glGetUniformLocation(realisticDisplayProgram, "displayVectorField"), display_vector_field ? 1.0f : 0.0f);

        int lightningTexNum = (iter_num / 400) % 10;
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, waterTexture_1);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, wallTexture_1);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, lightTexture_0);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, noiseTexture);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, surfaceTextureMap);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, curlTexture);
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, lightningTextures[lightningTexNum]);
        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D, lightningDataTexture);
        glActiveTexture(GL_TEXTURE9);
        glBindTexture(GL_TEXTURE_2D, ambientLightFBOs[0].texture);

        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisable(GL_BLEND);

        // 4. Bloom Isolation
        glBindVertexArray(postVao);
        glUseProgram(isolateBrightPartsProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrFBO.texture);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBOs[0].frameBuffer);
        glViewport(0, 0, canvas_w, canvas_h);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawBuffers(1, bufsHdr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 5. Bloom Blur Pyramid
        FBO* prev = &bloomFBOs[0];
        glUseProgram(bloomBlurProgram);
        glUniform1i(glGetUniformLocation(bloomBlurProgram, "bloomTexture"), 0);

        for (int i = 1; i < bloom_count; i++) {
            FBO* dest = &bloomFBOs[i];
            glUniform2f(glGetUniformLocation(bloomBlurProgram, "texelSize"), prev->texelSizeX, prev->texelSizeY);
            glViewport(0, 0, dest->width, dest->height);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, prev->texture);
            glBindFramebuffer(GL_FRAMEBUFFER, dest->frameBuffer);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            prev = dest;
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (int i = bloom_count - 2; i >= 0; i--) {
            FBO* dest = &bloomFBOs[i];
            glUniform2f(glGetUniformLocation(bloomBlurProgram, "texelSize"), prev->texelSizeX, prev->texelSizeY);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, prev->texture);
            glViewport(0, 0, dest->width, dest->height);
            glBindFramebuffer(GL_FRAMEBUFFER, dest->frameBuffer);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            prev = dest;
        }
        glDisable(GL_BLEND);

        // 6. Post Processing -> Screen
        glUseProgram(postProcessingProgram);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdrFBO.texture);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bloomFBOs[0].texture);
        glUniform1f(glGetUniformLocation(postProcessingProgram, "exposure"), setup_mode ? 50.0f : gui.exposure);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, canvas_w, canvas_h);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        // 7. Draw falling precipitation droplets/snowflakes over the scene
        if (gui.showDrops && gui.enablePrecipitation && !setup_mode && num_droplets > 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(precipDisplayProgram);
            glUniform2f(glGetUniformLocation(precipDisplayProgram, "aspectRatios"), sim_aspect, canvas_aspect);
            glUniform3f(glGetUniformLocation(precipDisplayProgram, "view"), cam.curXpos, cam.curYpos, cam.curZoom);

            GLuint currentDestVAO = precip_even ? precipitationVao_0 : precipitationVao_1;
            glBindVertexArray(currentDestVAO);
            glDrawArrays(GL_POINTS, 0, num_droplets);

            glBindVertexArray(fluidVao);
            glDisable(GL_BLEND);
        }

    } else {
        // Alternate display modes (1-9)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, canvas_w, canvas_h);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glBindVertexArray(fluidVao);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture_1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, waterTexture_1);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, wallTexture_1);
        glActiveTexture(GL_TEXTURE9);
        glBindTexture(GL_TEXTURE_2D, colorScalesTexture);

        GLuint prog = universalDisplayProgram;
        if (gui.displayMode == DISP_TEMPERATURE) prog = temperatureDisplayProgram;
        else if (gui.displayMode == DISP_AIRQUALITY) prog = airQualityDisplayProgram;
        else if (gui.displayMode == DISP_HUMD) prog = humidityDisplayProgram;
        else if (gui.displayMode == DISP_IRDOWNTEMP || gui.displayMode == DISP_IRUPTEMP) {
            prog = IRtempDisplayProgram;
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, lightTexture_0);
        }

        glUseProgram(prog);
        glUniform2f(glGetUniformLocation(prog, "aspectRatios"), sim_aspect, canvas_aspect);
        glUniform3f(glGetUniformLocation(prog, "view"), cam.curXpos, cam.curYpos, cam.curZoom);
        glUniform4f(glGetUniformLocation(prog, "cursor"), mouse_xin_sim, mouse_yin_sim, gui.brushSize * 0.5f, cursorType);
        glUniform1f(glGetUniformLocation(prog, "Xmult"), horizontal_display_mult);

        if (gui.displayMode == DISP_TEMPERATURE) {
            glUniform1f(glGetUniformLocation(prog, "displayVectorField"), display_vector_field ? 1.0f : 0.0f);
        } else if (gui.displayMode == DISP_IRDOWNTEMP) {
            glUniform1i(glGetUniformLocation(prog, "upOrDown"), 0);
        } else if (gui.displayMode == DISP_IRUPTEMP) {
            glUniform1i(glGetUniformLocation(prog, "upOrDown"), 1);
        } else if (prog == universalDisplayProgram) {
            if (gui.displayMode == DISP_HORIVEL) {
                glUniform1i(glGetUniformLocation(prog, "quantityIndex"), 0);
                glUniform1f(glGetUniformLocation(prog, "dispMultiplier"), 10.0f);
            } else if (gui.displayMode == DISP_VERTVEL) {
                glUniform1i(glGetUniformLocation(prog, "quantityIndex"), 1);
                glUniform1f(glGetUniformLocation(prog, "dispMultiplier"), 10.0f);
            } else if (gui.displayMode == DISP_WATER) {
                glUniform1i(glGetUniformLocation(prog, "quantityIndex"), 2);
                glUniform1f(glGetUniformLocation(prog, "dispMultiplier"), 1.0f);
            } else if (gui.displayMode == DISP_IRHEATING) {
                glUniform1i(glGetUniformLocation(prog, "quantityIndex"), 3);
                glUniform1f(glGetUniformLocation(prog, "dispMultiplier"), 1.0f);
            }
        }
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
}

static const char* get_tool_name(ToolType t) {
    switch (t) {
        case TOOL_NONE: return "NONE (Lanterna)";
        case TOOL_TEMPERATURE: return "TEMPERATURA (Calor/Frio)";
        case TOOL_WATER: return "UMIDADE / NUVEM";
        case TOOL_SMOKE: return "FUMACA";
        case TOOL_WIND: return "VENTO (Forca)";
        case TOOL_WALL: return "PAREDE (Inerte)";
        case TOOL_WALL_LAND: return "TERRA / RELEVO";
        case TOOL_WALL_SEA: return "AGUA / MAR";
        case TOOL_WALL_FIRE: return "FOGO";
        case TOOL_WALL_URBAN: return "CIDADE / URBANO";
        case TOOL_WALL_RUNWAY: return "PISTA DE POUSO";
        case TOOL_WALL_INDUSTRIAL: return "INDUSTRIAL";
        case TOOL_WALL_MOIST: return "UMIDADE DO SOLO";
        case TOOL_WALL_SNOW: return "NEVE";
        case TOOL_VEGETATION: return "VEGETACAO / ARVORES";
        default: return "OUTRO";
    }
}

static const char* get_disp_name(DisplayMode m) {
    switch (m) {
        case DISP_REAL: return "REALISTA (Ceu, Nuvens, Terreno, Agua, Fogo)";
        case DISP_TEMPERATURE: return "TEMPERATURA (C)";
        case DISP_WATER: return "AGUA / VAPOR";
        case DISP_HORIVEL: return "VENTO HORIZONTAL";
        case DISP_VERTVEL: return "VENTO VERTICAL";
        case DISP_IRHEATING: return "AQUECIMENTO IR";
        case DISP_IRDOWNTEMP: return "IR PARA BAIXO";
        case DISP_IRUPTEMP: return "IR PARA CIMA";
        case DISP_AIRQUALITY: return "QUALIDADE DO AR / FUMACA";
        case DISP_HUMD: return "UMIDADE RELATIVA (%)";
        default: return "CUSTOM";
    }
}

static void set_dark_theme(struct nk_context *ctx) {
    struct nk_color table[NK_COLOR_COUNT];
    table[NK_COLOR_TEXT] = nk_rgba(235, 235, 235, 255);
    table[NK_COLOR_WINDOW] = nk_rgba(18, 22, 28, 235);
    table[NK_COLOR_HEADER] = nk_rgba(35, 45, 60, 255);
    table[NK_COLOR_BORDER] = nk_rgba(50, 65, 85, 255);
    table[NK_COLOR_BUTTON] = nk_rgba(30, 42, 58, 255);
    table[NK_COLOR_BUTTON_HOVER] = nk_rgba(45, 75, 115, 255);
    table[NK_COLOR_BUTTON_ACTIVE] = nk_rgba(35, 100, 180, 255);
    table[NK_COLOR_TOGGLE] = nk_rgba(35, 45, 60, 255);
    table[NK_COLOR_TOGGLE_HOVER] = nk_rgba(45, 60, 80, 255);
    table[NK_COLOR_TOGGLE_CURSOR] = nk_rgba(40, 130, 230, 255);
    table[NK_COLOR_SELECT] = nk_rgba(35, 45, 60, 255);
    table[NK_COLOR_SELECT_ACTIVE] = nk_rgba(40, 130, 230, 255);
    table[NK_COLOR_SLIDER] = nk_rgba(30, 38, 50, 255);
    table[NK_COLOR_SLIDER_CURSOR] = nk_rgba(40, 130, 230, 255);
    table[NK_COLOR_SLIDER_CURSOR_HOVER] = nk_rgba(60, 150, 250, 255);
    table[NK_COLOR_SLIDER_CURSOR_ACTIVE] = nk_rgba(80, 170, 255, 255);
    table[NK_COLOR_PROPERTY] = nk_rgba(30, 38, 50, 255);
    table[NK_COLOR_EDIT] = nk_rgba(20, 25, 35, 255);
    table[NK_COLOR_EDIT_CURSOR] = nk_rgba(235, 235, 235, 255);
    table[NK_COLOR_COMBO] = nk_rgba(30, 40, 55, 255);
    table[NK_COLOR_CHART] = nk_rgba(30, 38, 50, 255);
    table[NK_COLOR_CHART_COLOR] = nk_rgba(40, 130, 230, 255);
    table[NK_COLOR_CHART_COLOR_HIGHLIGHT] = nk_rgba(255, 60, 60, 255);
    table[NK_COLOR_SCROLLBAR] = nk_rgba(18, 22, 28, 255);
    table[NK_COLOR_SCROLLBAR_CURSOR] = nk_rgba(45, 55, 70, 255);
    table[NK_COLOR_SCROLLBAR_CURSOR_HOVER] = nk_rgba(65, 75, 95, 255);
    table[NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = nk_rgba(85, 95, 115, 255);
    table[NK_COLOR_TAB_HEADER] = nk_rgba(35, 45, 60, 255);
    nk_style_from_table(ctx, table);
}

static void draw_ui_setup(struct nk_context* ctx) {
    int win_w = 480;
    int win_h = 360;
    int win_x = (canvas_w - win_w) / 2;
    int win_y = (canvas_h - win_h) / 2;

    if (nk_begin(ctx, "SetupScreen", nk_rect(win_x, win_y, win_w, win_h),
                 NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_NO_SCROLLBAR)) {
        nk_layout_row_dynamic(ctx, 24, 1);
        nk_label(ctx, "2D WEATHER SANDBOX - CONFIGURACAO", NK_TEXT_CENTERED);

        nk_layout_row_dynamic(ctx, 20, 1);
        char res_text[128];
        float sim_width_km = (SIM_HEIGHT / (float)sim_res_y * (float)sim_res_x) / 1000.0f;
        snprintf(res_text, sizeof(res_text), "Resolucao: %d x %d  |  Largura: %.1f km  |  Celula: 40m",
                 sim_res_x, sim_res_y, sim_width_km);
        nk_label_colored(ctx, res_text, NK_TEXT_CENTERED, nk_rgb(100, 200, 255));

        nk_layout_row_dynamic(ctx, 28, 5);
        if (nk_button_label(ctx, "600")) change_resolution(600, 300);
        if (nk_button_label(ctx, "800")) change_resolution(800, 300);
        if (nk_button_label(ctx, "1200*")) change_resolution(1200, 300);
        if (nk_button_label(ctx, "1600")) change_resolution(1600, 300);
        if (nk_button_label(ctx, "2400")) change_resolution(2400, 300);

        nk_layout_row_dynamic(ctx, 16, 1);
        nk_label_colored(ctx, "* 1200: Padrao recomendado para GTX 750 Ti (60-75 FPS)", NK_TEXT_LEFT, nk_rgb(180, 220, 180));

        nk_layout_row_dynamic(ctx, 22, 1);
        nk_label(ctx, "Altura das Montanhas / Relevo:", NK_TEXT_LEFT);
        nk_layout_row_dynamic(ctx, 24, 1);
        nk_slider_float(ctx, 0.0f, &gui.setupTerrainHeight, 2.5f, 0.05f);

        nk_layout_row_dynamic(ctx, 22, 1);
        nk_label(ctx, "Semente do Terreno (Seed):", NK_TEXT_LEFT);
        nk_layout_row_dynamic(ctx, 24, 1);
        nk_slider_float(ctx, 0.0f, &gui.setupTerrainSeed, 5.0f, 0.01f);

        nk_layout_row_dynamic(ctx, 10, 1);
        nk_spacing(ctx, 1);

        nk_layout_row_dynamic(ctx, 36, 1);
        if (nk_button_label(ctx, "[ INICIAR SIMULACAO ]")) {
            setup_mode = false;
        }

        nk_layout_row_dynamic(ctx, 16, 1);
        nk_label_colored(ctx, "Dica: Mova o mouse na tela para ver o relevo e clique para iniciar!", NK_TEXT_CENTERED, nk_rgb(170, 170, 170));
    }
    nk_end(ctx);
}

static void draw_ui_sidebar(struct nk_context* ctx) {
    if (!show_sidebar) return;

    int panel_w = 320;
    int panel_h = canvas_h - 20;
    int panel_x = canvas_w - panel_w - 10;
    int panel_y = 10;

    if (nk_begin(ctx, "ClimaPanel", nk_rect(panel_x, panel_y, panel_w, panel_h),
                 NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE)) {

        // Seção: Simulação & Performance
        if (nk_tree_push(ctx, NK_TREE_TAB, "Simulacao & Performance", NK_MAXIMIZED)) {
            nk_layout_row_dynamic(ctx, 22, 1);
            int paused_val = gui.paused ? 1 : 0;
            nk_checkbox_label(ctx, "Pausado (Espaco)", &paused_val);
            gui.paused = (paused_val != 0);

            nk_layout_row_dynamic(ctx, 20, 1);
            char iter_str[64];
            snprintf(iter_str, sizeof(iter_str), "Iteracoes/quadro: %d", gui.iterPerFrame);
            nk_label(ctx, iter_str, NK_TEXT_LEFT);
            nk_slider_int(ctx, 1, &gui.iterPerFrame, 30, 1);

            nk_layout_row_dynamic(ctx, 20, 1);
            char fps_str[64];
            snprintf(fps_str, sizeof(fps_str), "Limitador de FPS: %d Hz (Monitor)", monitor_fps_limit);
            nk_label(ctx, fps_str, NK_TEXT_LEFT);
            nk_slider_int(ctx, 30, &monitor_fps_limit, 165, 1);

            if (nk_button_label(ctx, "Gerar Novo Terreno (Setup)")) {
                setup_mode = true;
            }
            nk_tree_pop(ctx);
        }

        // Seção: Ferramentas & Pincel
        if (nk_tree_push(ctx, NK_TREE_TAB, "Pincel & Ferramentas", NK_MAXIMIZED)) {
            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Ferramenta Atual:", NK_TEXT_LEFT);

            static const char* tool_names[] = {
                "Terra / Relevo (E)",
                "Agua / Mar (R)",
                "Fogo (T)",
                "Umidade / Nuvem (W)",
                "Temperatura (Q)",
                "Fumaca (Y)",
                "Umidade do Solo (U)",
                "Vegetacao / Arvores (I)",
                "Neve (O)",
                "Vento (P)",
                "Cidade / Urbano ([)",
                "Pista de Pouso (])",
                "Industrial (\\)",
                "Lanterna / Nenhuma (Esc)"
            };
            static const ToolType tool_vals[] = {
                TOOL_WALL_LAND, TOOL_WALL_SEA, TOOL_WALL_FIRE, TOOL_WATER,
                TOOL_TEMPERATURE, TOOL_SMOKE, TOOL_WALL_MOIST, TOOL_VEGETATION,
                TOOL_WALL_SNOW, TOOL_WIND, TOOL_WALL_URBAN, TOOL_WALL_RUNWAY,
                TOOL_WALL_INDUSTRIAL, TOOL_NONE
            };

            int current_tool_idx = 0;
            for (int i = 0; i < 14; i++) {
                if (gui.tool == tool_vals[i]) { current_tool_idx = i; break; }
            }

            nk_layout_row_dynamic(ctx, 25, 1);
            int new_tool_idx = nk_combo(ctx, tool_names, 14, current_tool_idx, 22, nk_vec2(280, 240));
            if (new_tool_idx != current_tool_idx) {
                gui.tool = tool_vals[new_tool_idx];
            }

            nk_layout_row_dynamic(ctx, 20, 1);
            char brush_str[64];
            snprintf(brush_str, sizeof(brush_str), "Tamanho do Pincel: %.0f", gui.brushSize);
            nk_label(ctx, brush_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, 2.0f, &gui.brushSize, 120.0f, 1.0f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Intensidade:", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.001f, &gui.brushIntensity, 0.05f, 0.001f);

            nk_layout_row_dynamic(ctx, 22, 1);
            int ww = gui.wholeWidth ? 1 : 0;
            nk_checkbox_label(ctx, "Pincel Largura Toda (B x2)", &ww);
            gui.wholeWidth = (ww != 0);

            nk_tree_pop(ctx);
        }

        // Seção: Visualização
        if (nk_tree_push(ctx, NK_TREE_TAB, "Modo de Visualizacao", NK_MAXIMIZED)) {
            static const char* disp_names[] = {
                "3: Realista (Ceu, Nuvens, Relevo, Agua)",
                "1: Mapa de Temperatura (C)",
                "2: Agua / Vapor / Nuvens",
                "4: Vento Horizontal",
                "5: Vento Vertical",
                "6: Aquecimento IR",
                "7: IR Descendente",
                "8: IR Ascendente",
                "K: Qualidade do Ar / Fumaca",
                "C: Umidade Relativa (%)"
            };
            static const DisplayMode disp_vals[] = {
                DISP_REAL, DISP_TEMPERATURE, DISP_WATER, DISP_HORIVEL,
                DISP_VERTVEL, DISP_IRHEATING, DISP_IRDOWNTEMP, DISP_IRUPTEMP,
                DISP_AIRQUALITY, DISP_HUMD
            };

            int cur_disp_idx = 0;
            for (int i = 0; i < 10; i++) {
                if (gui.displayMode == disp_vals[i]) { cur_disp_idx = i; break; }
            }

            nk_layout_row_dynamic(ctx, 25, 1);
            int new_disp = nk_combo(ctx, disp_names, 10, cur_disp_idx, 22, nk_vec2(280, 200));
            if (new_disp != cur_disp_idx) {
                gui.displayMode = disp_vals[new_disp];
            }

            nk_layout_row_dynamic(ctx, 22, 1);
            int vec_val = display_vector_field ? 1 : 0;
            nk_checkbox_label(ctx, "Mostrar Vetores de Vento (Tab)", &vec_val);
            display_vector_field = (vec_val != 0);

            nk_layout_row_dynamic(ctx, 20, 1);
            char exp_str[64];
            snprintf(exp_str, sizeof(exp_str), "Exposicao HDR: %.2f", gui.exposure);
            nk_label(ctx, exp_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.2f, &gui.exposure, 2.5f, 0.05f);

            nk_tree_pop(ctx);
        }

        // Seção: Precipitação & Cortina de Chuva (Otimizado para GTX 750 Ti)
        if (nk_tree_push(ctx, NK_TREE_TAB, "Precipitacao e Cortina de Chuva", NK_MAXIMIZED)) {
            nk_layout_row_dynamic(ctx, 22, 1);
            int ep = gui.enablePrecipitation ? 1 : 0;
            nk_checkbox_label(ctx, "Ativar Cortina & Precipitacao", &ep);
            gui.enablePrecipitation = (ep != 0);

            nk_layout_row_dynamic(ctx, 22, 1);
            int sd = gui.showDrops ? 1 : 0;
            nk_checkbox_label(ctx, "Exibir Gotas/Neve no Ar", &sd);
            gui.showDrops = (sd != 0);

            nk_layout_row_dynamic(ctx, 20, 1);
            char drop_str[64];
            snprintf(drop_str, sizeof(drop_str), "Gotas no Buffer: %d", num_droplets);
            nk_label(ctx, drop_str, NK_TEXT_LEFT);
            int prev_drops = gui.dropletCount;
            nk_slider_int(ctx, 2000, &gui.dropletCount, 20000, 1000);
            if (gui.dropletCount != prev_drops) {
                init_precipitation_buffers();
            }

            nk_layout_row_dynamic(ctx, 20, 1);
            char fall_str[64];
            snprintf(fall_str, sizeof(fall_str), "Velocidade Queda: %.4f", gui.fallSpeed);
            nk_label(ctx, fall_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.0001f, &gui.fallSpeed, 0.0010f, 0.00005f);

            nk_layout_row_dynamic(ctx, 20, 1);
            char spw_str[64];
            snprintf(spw_str, sizeof(spw_str), "Taxa Formacao: %.5f", gui.spawnChance);
            nk_label(ctx, spw_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.00001f, &gui.spawnChance, 0.00020f, 0.00001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            char th_pos_str[64];
            snprintf(th_pos_str, sizeof(th_pos_str), "Limiar Chuva (+C): %.2f", gui.aboveZeroThreshold);
            nk_label(ctx, th_pos_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.1f, &gui.aboveZeroThreshold, 2.0f, 0.05f);

            nk_layout_row_dynamic(ctx, 20, 1);
            char th_neg_str[64];
            snprintf(th_neg_str, sizeof(th_neg_str), "Limiar Neve (-C): %.3f", gui.subZeroThreshold);
            nk_label(ctx, th_neg_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.001f, &gui.subZeroThreshold, 0.05f, 0.001f);

            nk_tree_pop(ctx);
        }

        // Seção: Clima, Sol & Radiação
        if (nk_tree_push(ctx, NK_TREE_TAB, "Clima, Sol e Radiacao", NK_MAXIMIZED)) {
            nk_layout_row_dynamic(ctx, 22, 1);
            int dnc = gui.dayNightCycle ? 1 : 0;
            nk_checkbox_label(ctx, "Ciclo Dia/Noite Ativo", &dnc);
            gui.dayNightCycle = (dnc != 0);

            nk_layout_row_dynamic(ctx, 20, 1);
            int h = (int)gui.timeOfDay;
            int m = (int)((gui.timeOfDay - h) * 60.0f);
            char time_str[64];
            snprintf(time_str, sizeof(time_str), "Hora do Dia: %02d:%02d", h, m);
            nk_label(ctx, time_str, NK_TEXT_LEFT);
            if (nk_slider_float(ctx, 0.0f, &gui.timeOfDay, 24.0f, 0.1f)) {
                update_sunlight(0.0f);
            }

            nk_layout_row_dynamic(ctx, 20, 1);
            char month_str[64];
            snprintf(month_str, sizeof(month_str), "Mes do Ano: %.1f", gui.month);
            nk_label(ctx, month_str, NK_TEXT_LEFT);
            if (nk_slider_float(ctx, 1.0f, &gui.month, 12.0f, 0.1f)) {
                update_sunlight(0.0f);
            }

            nk_layout_row_dynamic(ctx, 20, 1);
            char sun_str[64];
            snprintf(sun_str, sizeof(sun_str), "Angulo Solar: %.1f deg  (%s)", gui.sunAngle, sun_is_up ? "Dia" : "Noite");
            nk_label_colored(ctx, sun_str, NK_TEXT_LEFT, sun_is_up ? nk_rgb(255, 230, 100) : nk_rgb(120, 150, 220));

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Intensidade Solar:", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.0f, &gui.sunIntensity, 2.0f, 0.05f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Efeito Estufa (Gases):", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.0001f, &gui.greenhouseGases, 0.0050f, 0.0001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Efeito Estufa (Vapor):", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.0001f, &gui.waterGreenHouseEffect, 0.0050f, 0.0001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Taxa Radiacao IR:", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.1f, &gui.IR_rate, 3.0f, 0.1f);

            nk_tree_pop(ctx);
        }

        // Seção: Fluidos, Vento & Termodinâmica
        if (nk_tree_push(ctx, NK_TREE_TAB, "Vento e Termodinamica", NK_MAXIMIZED)) {
            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Vorticidade:", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.001f, &gui.vorticity, 0.020f, 0.001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Arrasto / Drag:", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.0001f, &gui.dragMultiplier, 0.0050f, 0.0001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Vento Global:", NK_TEXT_LEFT);
            nk_slider_float(ctx, -0.05f, &gui.wind, 0.05f, 0.002f);

            nk_layout_row_dynamic(ctx, 20, 1);
            char wt_str[64];
            snprintf(wt_str, sizeof(wt_str), "Temp. da Agua: %.1f C", gui.waterTemperature);
            nk_label(ctx, wt_str, NK_TEXT_LEFT);
            nk_slider_float(ctx, -5.0f, &gui.waterTemperature, 40.0f, 0.5f);

            nk_layout_row_dynamic(ctx, 22, 1);
            int dwt = gui.dynamicWaterTemperature ? 1 : 0;
            nk_checkbox_label(ctx, "Temp. Dinamica da Agua", &dwt);
            gui.dynamicWaterTemperature = (dwt != 0);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Taxa de Condensacao:", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.001f, &gui.condensationRate, 0.020f, 0.001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Evaporacao (Terra):", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.00001f, &gui.landEvaporation, 0.00020f, 0.00001f);

            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Evaporacao (Agua):", NK_TEXT_LEFT);
            nk_slider_float(ctx, 0.00001f, &gui.waterEvaporation, 0.00050f, 0.00001f);

            nk_tree_pop(ctx);
        }

        set_gui_uniforms();
    }
    nk_end(ctx);
}

static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    (void)scancode; (void)mods;
    nk_glfw3_key_callback(window, key, scancode, action, mods);

    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        if (key == GLFW_KEY_LEFT_CONTROL || key == GLFW_KEY_RIGHT_CONTROL) ctrl_pressed = true;
        if (key == GLFW_KEY_B) b_pressed = true;
        if (key == GLFW_KEY_UP) up_pressed = true;
        if (key == GLFW_KEY_DOWN) down_pressed = true;
        if (key == GLFW_KEY_LEFT) left_pressed = true;
        if (key == GLFW_KEY_RIGHT) right_pressed = true;
        if (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD) plus_pressed = true;
        if (key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT) minus_pressed = true;

        if (key == GLFW_KEY_SPACE && action == GLFW_PRESS) gui.paused = !gui.paused;
        if (key == GLFW_KEY_TAB && action == GLFW_PRESS) display_vector_field = !display_vector_field;
        if (key == GLFW_KEY_V && action == GLFW_PRESS) camera_center();
        if (key == GLFW_KEY_N && action == GLFW_PRESS) setup_mode = true;
        if (key == GLFW_KEY_H && action == GLFW_PRESS) show_sidebar = !show_sidebar;

        if (key == GLFW_KEY_1) gui.displayMode = DISP_TEMPERATURE;
        if (key == GLFW_KEY_2) gui.displayMode = DISP_WATER;
        if (key == GLFW_KEY_3) gui.displayMode = DISP_REAL;
        if (key == GLFW_KEY_4) gui.displayMode = DISP_HORIVEL;
        if (key == GLFW_KEY_5) gui.displayMode = DISP_VERTVEL;
        if (key == GLFW_KEY_6) gui.displayMode = DISP_IRHEATING;
        if (key == GLFW_KEY_7) gui.displayMode = DISP_IRDOWNTEMP;
        if (key == GLFW_KEY_8) gui.displayMode = DISP_IRUPTEMP;
        if (key == GLFW_KEY_K) gui.displayMode = DISP_AIRQUALITY;
        if (key == GLFW_KEY_C) gui.displayMode = DISP_HUMD;

        if (key == GLFW_KEY_ESCAPE) gui.tool = TOOL_NONE;
        if (key == GLFW_KEY_Q) gui.tool = TOOL_TEMPERATURE;
        if (key == GLFW_KEY_W) gui.tool = TOOL_WATER;
        if (key == GLFW_KEY_E) gui.tool = TOOL_WALL_LAND;
        if (key == GLFW_KEY_R) gui.tool = TOOL_WALL_SEA;
        if (key == GLFW_KEY_T) gui.tool = TOOL_WALL_FIRE;
        if (key == GLFW_KEY_Y) gui.tool = TOOL_SMOKE;
        if (key == GLFW_KEY_U) gui.tool = TOOL_WALL_MOIST;
        if (key == GLFW_KEY_I) gui.tool = TOOL_VEGETATION;
        if (key == GLFW_KEY_O) gui.tool = TOOL_WALL_SNOW;
        if (key == GLFW_KEY_P) gui.tool = TOOL_WIND;
        if (key == GLFW_KEY_LEFT_BRACKET) gui.tool = TOOL_WALL_URBAN;
        if (key == GLFW_KEY_RIGHT_BRACKET) gui.tool = TOOL_WALL_RUNWAY;
        if (key == GLFW_KEY_BACKSLASH) gui.tool = TOOL_WALL_INDUSTRIAL;

        if (key == GLFW_KEY_PAGE_UP && action == GLFW_PRESS) {
            gui.iterPerFrame = (gui.iterPerFrame < 50) ? gui.iterPerFrame + 1 : 50;
        }
        if (key == GLFW_KEY_PAGE_DOWN && action == GLFW_PRESS) {
            gui.iterPerFrame = (gui.iterPerFrame > 1) ? gui.iterPerFrame - 1 : 1;
        }

        if (key == GLFW_KEY_F11 && action == GLFW_PRESS) {
            static bool is_fullscreen = false;
            static int saved_x, saved_y, saved_w, saved_h;
            if (!is_fullscreen) {
                glfwGetWindowPos(window, &saved_x, &saved_y);
                glfwGetWindowSize(window, &saved_w, &saved_h);
                GLFWmonitor* mon = glfwGetPrimaryMonitor();
                const GLFWvidmode* mode = glfwGetVideoMode(mon);
                glfwSetWindowMonitor(window, mon, 0, 0, mode->width, mode->height, mode->refreshRate);
                is_fullscreen = true;
            } else {
                glfwSetWindowMonitor(window, NULL, saved_x, saved_y, saved_w, saved_h, 0);
                is_fullscreen = false;
            }
        }
    } else if (action == GLFW_RELEASE) {
        if (key == GLFW_KEY_LEFT_CONTROL || key == GLFW_KEY_RIGHT_CONTROL) ctrl_pressed = false;
        if (key == GLFW_KEY_B) b_pressed = false;
        if (key == GLFW_KEY_UP) up_pressed = false;
        if (key == GLFW_KEY_DOWN) down_pressed = false;
        if (key == GLFW_KEY_LEFT) left_pressed = false;
        if (key == GLFW_KEY_RIGHT) right_pressed = false;
        if (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD) plus_pressed = false;
        if (key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT) minus_pressed = false;
    }
}

static void char_callback(GLFWwindow* window, unsigned int codepoint) {
    nk_glfw3_char_callback(window, codepoint);
}

static void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    nk_glfw3_mouse_button_callback(window, button, action, mods);

    bool mouse_on_ui = nk_window_is_any_hovered(&glfw_nk.ctx) || nk_item_is_any_active(&glfw_nk.ctx);

    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            if (!mouse_on_ui) {
                left_mouse_down = true;
                if (setup_mode) {
                    setup_mode = false;
                }
            }
        } else if (action == GLFW_RELEASE) {
            left_mouse_down = false;
        }
    } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS) {
            if (!mouse_on_ui) right_mouse_down = true;
        } else if (action == GLFW_RELEASE) {
            right_mouse_down = false;
        }
    } else if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
        if (action == GLFW_PRESS) {
            if (!mouse_on_ui) {
                middle_mouse_down = true;
                last_mouse_x = mouse_x;
                last_mouse_y = mouse_y;
            }
        } else if (action == GLFW_RELEASE) {
            middle_mouse_down = false;
        }
    }
}

static void cursor_pos_callback(GLFWwindow* window, double xpos, double ypos) {
    (void)window;
    if (middle_mouse_down) {
        double dx = xpos - last_mouse_x;
        double dy = ypos - last_mouse_y;
        cam.tarXpos += (float)dx / (float)canvas_w * cam.curZoom * 2.0f;
        cam.tarYpos -= (float)dy / (float)canvas_h * cam.curZoom * 2.0f / sim_aspect;
    }
    last_mouse_x = xpos;
    last_mouse_y = ypos;
    mouse_x = xpos;
    mouse_y = ypos;

    if (setup_mode && !middle_mouse_down && !nk_window_is_any_hovered(&glfw_nk.ctx)) {
        gui.setupTerrainSeed = (float)mouse_x / (float)canvas_w * 2.0f;
        gui.setupTerrainHeight = ((float)(canvas_h - mouse_y) / (float)canvas_h) * 2.0f;
    }
}

static void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    nk_gflw3_scroll_callback(window, xoffset, yoffset);

    if (nk_window_is_any_hovered(&glfw_nk.ctx) || nk_item_is_any_active(&glfw_nk.ctx)) {
        return;
    }

    if (b_pressed) {
        gui.brushSize += (float)yoffset * 2.0f;
        if (gui.brushSize < 2.0f) gui.brushSize = 2.0f;
        if (gui.brushSize > 200.0f) gui.brushSize = 200.0f;
    } else {
        camera_change_zoom((float)yoffset * 0.08f);
    }
}

static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;
    if (width <= 0 || height <= 0) return;
    canvas_w = width;
    canvas_h = height;
    canvas_aspect = (float)canvas_w / (float)canvas_h;
    fbo_free(&hdrFBO);
    hdrFBO = fbo_create(canvas_w, canvas_h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
    create_bloom_fbos(canvas_w, canvas_h);
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    printf("===================================================================\n");
    printf("  2D Weather Sandbox - Pure C Core Engine\n");
    printf("  Native OpenGL 3.3 Core Profile | GTX 750 Ti + i7-3770 Optimized\n");
    printf("===================================================================\n\n");

    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW!\n");
        return 1;
    }

    // Detect primary monitor refresh rate to limit FPS precisely
    GLFWmonitor* primary_mon = glfwGetPrimaryMonitor();
    const GLFWvidmode* vid_mode = glfwGetVideoMode(primary_mon);
    if (vid_mode && vid_mode->refreshRate > 0) {
        monitor_fps_limit = vid_mode->refreshRate;
    } else {
        monitor_fps_limit = 74;
    }
    printf("Monitor detectado: %dx%d @ %d Hz (FPS limitado a %d)\n",
           vid_mode ? vid_mode->width : 1366,
           vid_mode ? vid_mode->height : 768,
           monitor_fps_limit, monitor_fps_limit);

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(canvas_w, canvas_h, "2D Weather Sandbox [C / OpenGL]", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Failed to create GLFW window!\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable VSync

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        fprintf(stderr, "Failed to initialize GLEW!\n");
        return 1;
    }

    // Initialize Nuklear UI
    struct nk_context* nk_ctx = nk_glfw3_init(&glfw_nk, window, NK_GLFW3_DEFAULT);
    struct nk_font_atlas* atlas;
    nk_glfw3_font_stash_begin(&glfw_nk, &atlas);
    nk_glfw3_font_stash_end(&glfw_nk);
    set_dark_theme(nk_ctx);

    glfwSetKeyCallback(window, key_callback);
    glfwSetCharCallback(window, char_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetCursorPosCallback(window, cursor_pos_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    printf("Renderer : %s\n", glGetString(GL_RENDERER));
    printf("OpenGL   : %s\n", glGetString(GL_VERSION));
    printf("GLSL     : %s\n\n", glGetString(GL_SHADING_LANGUAGE_VERSION));

    glEnable(GL_PROGRAM_POINT_SIZE);

    sim_aspect = (float)sim_res_x / (float)sim_res_y;
    canvas_aspect = (float)canvas_w / (float)canvas_h;

    char* common = read_file_string("shaders/common.glsl");
    char* commonDisplay = read_file_string("shaders/commonDisplay.glsl");
    if (!common || !commonDisplay) {
        fprintf(stderr, "Failed to load shaders/common.glsl or shaders/commonDisplay.glsl!\n");
        return 1;
    }

    printf("Compiling core shaders...\n");
    GLuint simVS = compile_shader(GL_VERTEX_SHADER, "shaders/vertex/simShader.vert", common, commonDisplay);
    GLuint dispVS = compile_shader(GL_VERTEX_SHADER, "shaders/vertex/dispShader.vert", common, commonDisplay);
    GLuint realDispVS = compile_shader(GL_VERTEX_SHADER, "shaders/vertex/realDispShader.vert", common, commonDisplay);
    GLuint postVS = compile_shader(GL_VERTEX_SHADER, "shaders/vertex/postProcessingShader.vert", common, commonDisplay);

    setupProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/setupShader.frag", common, commonDisplay), "setup");
    velocityProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/velocityShader.frag", common, commonDisplay), "velocity");
    curlProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/curlShader.frag", common, commonDisplay), "curl");
    vorticityProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/vorticityShader.frag", common, commonDisplay), "vorticity");
    boundaryProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/boundaryShader.frag", common, commonDisplay), "boundary");
    advectionProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/advectionShader.frag", common, commonDisplay), "advection");
    pressureProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/pressureShader.frag", common, commonDisplay), "pressure");
    lightingProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/lightingShader.frag", common, commonDisplay), "lighting");
    lightningLocationProgram = create_program(simVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/lightningLocationShader.frag", common, commonDisplay), "lightningLocation");

    temperatureDisplayProgram = create_program(dispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/temperatureDisplayShader.frag", common, commonDisplay), "tempDisplay");
    airQualityDisplayProgram = create_program(dispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/airQualityDisplayShader.frag", common, commonDisplay), "airDisplay");
    humidityDisplayProgram = create_program(dispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/humidityDisplayShader.frag", common, commonDisplay), "humDisplay");
    universalDisplayProgram = create_program(dispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/universalDisplayShader.frag", common, commonDisplay), "univDisplay");
    IRtempDisplayProgram = create_program(dispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/IRtempDisplayShader.frag", common, commonDisplay), "irDisplay");

    skyBackgroundDisplayProgram = create_program(realDispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/skyBackgroundDisplayShader.frag", common, commonDisplay), "skyDisplay");
    realisticDisplayProgram = create_program(realDispVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/realisticDisplayShader.frag", common, commonDisplay), "realDisplay");

    isolateBrightPartsProgram = create_program(postVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/isolateBrightPartsShader.frag", common, commonDisplay), "brightParts");
    bloomBlurProgram = create_program(postVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/bloomBlurShader.frag", common, commonDisplay), "bloomBlur");
    postProcessingProgram = create_program(postVS, compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/postProcessingShader.frag", common, commonDisplay), "postProcessing");

    GLuint precipVS = compile_shader(GL_VERTEX_SHADER, "shaders/vertex/precipitationShader.vert", common, commonDisplay);
    GLuint precipFS = compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/precipitationShader.frag", common, commonDisplay);
    const char* tf_varyings[3] = { "position_out", "mass_out", "density_out" };
    precipitationProgram = create_program_tf(precipVS, precipFS, tf_varyings, 3, "precipitation");

    GLuint precipDispVS = compile_shader(GL_VERTEX_SHADER, "shaders/vertex/precipDisplayShader.vert", common, commonDisplay);
    GLuint precipDispFS = compile_shader(GL_FRAGMENT_SHADER, "shaders/fragment/precipDisplayShader.frag", common, commonDisplay);
    precipDisplayProgram = create_program(precipDispVS, precipDispFS, "precipDisplay");

    free(common);
    free(commonDisplay);

    printf("Initializing geometry, textures & FBOs (Res: %dx%d)...\n", sim_res_x, sim_res_y);
    init_geometry();
    camera_init();
    init_temperature_profile();
    init_simulation_textures_and_fbos();

    hdrFBO = fbo_create(canvas_w, canvas_h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
    create_bloom_fbos(canvas_w, canvas_h);

    noiseTexture = load_gl_texture("resources/img/noise_texture.jpg", true, GL_REPEAT);
    surfaceTextureMap = load_gl_texture("resources/img/surfaceTextureMap.png", false, GL_REPEAT);
    colorScalesTexture = load_gl_texture("resources/img/ColorScales.png", false, GL_CLAMP_TO_EDGE);
    A380Texture = load_gl_texture("resources/img/A380.png", true, GL_CLAMP_TO_EDGE);
    A380_R_Texture = load_gl_texture("resources/img/A380_R.png", true, GL_CLAMP_TO_EDGE);
    A380GearTexture = load_gl_texture("resources/img/A380_gear.png", true, GL_CLAMP_TO_EDGE);

    init_lightning_textures();
    update_sunlight(0.0f);

    printf("\nReady! Starting in SETUP MODE (Res: %dx%d)\n", sim_res_x, sim_res_y);
    printf("Controls:\n");
    printf("  [Left Click] Paint tool (or start simulation)\n");
    printf("  [Right Click / Ctrl] Invert tool\n");
    printf("  [Middle Drag] Pan camera | [Scroll] Zoom\n");
    printf("  [H] Ocultar / Exibir painel de clima lateral\n");
    printf("  [1..8, K, C] Display modes | [F11] Fullscreen\n\n");

    double last_fps_time = glfwGetTime();
    int frames = 0;
    int fps = 60;
    char title_buf[256];

    while (!glfwWindowShouldClose(window)) {
        double frame_start_time = glfwGetTime();

        glfwPollEvents();
        nk_glfw3_new_frame(&glfw_nk);

        // UI Drawing
        if (setup_mode) {
            draw_ui_setup(nk_ctx);
        } else {
            draw_ui_sidebar(nk_ctx);
        }

        frames++;
        if (frame_start_time - last_fps_time >= 0.5) {
            fps = (int)((double)frames / (frame_start_time - last_fps_time));
            frames = 0;
            last_fps_time = frame_start_time;
            snprintf(title_buf, sizeof(title_buf),
                     "2D Weather Sandbox | FPS: %d/%d Hz | %s | Res: %dx%d | Tool: %s | Mode: %s",
                     fps, monitor_fps_limit, setup_mode ? "[SETUP MODE]" : (gui.paused ? "[PAUSADO]" : "[RODANDO]"),
                     sim_res_x, sim_res_y, get_tool_name(gui.tool), get_disp_name(gui.displayMode));
            glfwSetWindowTitle(window, title_buf);
        }

        // Camera keyboard panning
        float camPanSpeed = gui.camSpeed;
        if (ctrl_pressed) camPanSpeed *= 0.2f;
        if (up_pressed) cam.tarYpos += camPanSpeed / cam.curZoom;
        if (down_pressed) cam.tarYpos -= camPanSpeed / cam.curZoom;
        if (left_pressed) cam.tarXpos -= camPanSpeed / cam.curZoom;
        if (right_pressed) cam.tarXpos += camPanSpeed / cam.curZoom;
        if (plus_pressed) camera_change_zoom(camPanSpeed);
        if (minus_pressed) camera_change_zoom(-camPanSpeed);

        camera_move();

        prev_mouse_xin_sim = mouse_xin_sim;
        prev_mouse_yin_sim = mouse_yin_sim;
        mouse_xin_sim = screenToSimX((float)mouse_x);
        mouse_yin_sim = screenToSimY((float)mouse_y);

        if (setup_mode) {
            run_setup_step();
        } else {
            run_simulation_iterations();
        }

        render_display();

        // Render Nuklear GUI on top
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, canvas_w, canvas_h);
        nk_glfw3_render(&glfw_nk, NK_ANTI_ALIASING_ON, MAX_VERTEX_BUFFER, MAX_ELEMENT_BUFFER);

        glfwSwapBuffers(window);

        // Precise Frame Limiter matched to monitor refresh rate
        if (monitor_fps_limit > 0) {
            double target_dt = 1.0 / (double)monitor_fps_limit;
            double elapsed = glfwGetTime() - frame_start_time;
            if (elapsed < target_dt) {
                double wait_time = target_dt - elapsed;
                if (wait_time > 0.002) {
                    #if defined(_WIN32)
                    Sleep((DWORD)((wait_time - 0.001) * 1000.0));
                    #endif
                }
                while (glfwGetTime() - frame_start_time < target_dt) {
                    #if defined(_WIN32)
                    Sleep(0);
                    #endif
                }
            }
        }
    }

    nk_glfw3_shutdown(&glfw_nk);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
