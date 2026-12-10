// 14-апта. СӨЖ: «Материалдар стенді»
// Блинн-Фонг, Material/Light құрылымдары, жылтырлық картасы, әлсіреу, прожектор.
// Бір сахна, екі қатар: 1-қатар - бес материал, 2-қатар - бес қашықтық.
// Басқару: WASD + тінтуір (камера), B / M / N / P (тексеру пернелері), [ ] shininess, T - жарықты тоқтату.
// Тексеру режимі (терезесіз): ./app --check  - README есептерін C++ арқылы шығарады.

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

#ifndef ASSET_DIR
#define ASSET_DIR "assets/"
#endif

// ---------- тұрақтылар ----------
const float KC = 1.0f, KL = 0.09f, KQ = 0.032f;          // әлсіреу коэффициенттері (тапсырмада берілген)
const float CUT_DEG = 12.5f, OUTER_DEG = 17.5f;          // прожектор конусы
const float CUBE_SIZE = 1.5f;                            // кубтың өлшемі (аралығы 2 бірлік)
const glm::vec3 SCENE_CENTER(0.0f, 0.0f, -8.0f);         // прожектор осыған қарайды

// Материал: shininess және specular деңгейі (ambient/diffuse - текстура, сондықтан ақ)
struct MatPreset { float shininess; glm::vec3 spec; const char* name; };
const MatPreset ROW1[5] = {
    {   4.0f, glm::vec3(0.1f), "rezenke"  },
    {  16.0f, glm::vec3(0.3f), "agash"    },
    {  32.0f, glm::vec3(0.6f), "plastik"  },
    { 128.0f, glm::vec3(0.9f), "metall"   },
    { 256.0f, glm::vec3(1.0f), "hrom"     },
};
const float ROW_X[5]  = { -4.0f, -2.0f, 0.0f, 2.0f, 4.0f };
const float ROW2_Z[5] = { -2.0f, -6.0f, -10.0f, -16.0f, -24.0f };
const float ROW1_Y = 1.5f, ROW2_Y = -2.0f;

// ---------- күй (терезе тақырыбында көрсетіледі) ----------
bool  gBlinn    = true;     // B: Блинн-Фонг / Фонг
bool  gSpecMap  = true;     // M: жылтырлық картасы
bool  gAtten    = true;     // N: әлсіреу
bool  gSpot     = false;    // P: прожектор / нүктелік жарық
bool  gLightRun = true;     // T: жарық қозғалысын тоқтату (скриншотқа ыңғайлы)
float gShinScale = 1.0f;    // [ ]: бүкіл стендтің shininess көбейткіші, 0.5 .. 4
bool  gTitleDirty = true;

// ---------- камера ----------
struct Camera {
    glm::vec3 pos   = glm::vec3(0.0f, 0.5f, 9.0f);
    glm::vec3 front = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up    = glm::vec3(0.0f, 1.0f, 0.0f);
    float yaw = -90.0f, pitch = 0.0f;
} gCam;
float gFov = 45.0f;
float gLastX = 640.0f, gLastY = 360.0f;
bool  gFirstMouse = true;
int   gWidth = 1280, gHeight = 720;

void updateCameraVectors() {
    glm::vec3 f;
    f.x = std::cos(glm::radians(gCam.yaw)) * std::cos(glm::radians(gCam.pitch));
    f.y = std::sin(glm::radians(gCam.pitch));
    f.z = std::sin(glm::radians(gCam.yaw)) * std::cos(glm::radians(gCam.pitch));
    gCam.front = glm::normalize(f);
}

void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (gFirstMouse) { gLastX = (float)xpos; gLastY = (float)ypos; gFirstMouse = false; }
    float dx = (float)xpos - gLastX;
    float dy = gLastY - (float)ypos;          // экран y төмен өседі, ал pitch жоғары
    gLastX = (float)xpos; gLastY = (float)ypos;
    gCam.yaw   += dx * 0.1f;
    gCam.pitch  = std::clamp(gCam.pitch + dy * 0.1f, -89.0f, 89.0f);
    updateCameraVectors();
}

void scrollCallback(GLFWwindow*, double, double yoff) {
    gFov = std::clamp(gFov - (float)yoff, 20.0f, 80.0f);
}

void framebufferCallback(GLFWwindow*, int w, int h) {
    gWidth = w; gHeight = h;
    glViewport(0, 0, w, h);
}

// Бір рет басылғанда ғана сигнал береді (ұстап тұрғанда қайталамайды)
bool keyTapped(GLFWwindow* w, int key) {
    static bool prev[GLFW_KEY_LAST + 1] = {};
    bool now = glfwGetKey(w, key) == GLFW_PRESS;
    bool hit = now && !prev[key];
    prev[key] = now;
    return hit;
}

void handleInput(GLFWwindow* w, float dt) {
    if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, true);

    float v = 4.0f * dt;
    glm::vec3 right = glm::normalize(glm::cross(gCam.front, gCam.up));
    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) gCam.pos += gCam.front * v;
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) gCam.pos -= gCam.front * v;
    if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) gCam.pos -= right * v;
    if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) gCam.pos += right * v;
    if (glfwGetKey(w, GLFW_KEY_SPACE) == GLFW_PRESS)      gCam.pos += gCam.up * v;
    if (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) gCam.pos -= gCam.up * v;

    if (keyTapped(w, GLFW_KEY_B)) { gBlinn   = !gBlinn;   gTitleDirty = true; }
    if (keyTapped(w, GLFW_KEY_M)) { gSpecMap = !gSpecMap; gTitleDirty = true; }
    if (keyTapped(w, GLFW_KEY_N)) { gAtten   = !gAtten;   gTitleDirty = true; }
    if (keyTapped(w, GLFW_KEY_P)) { gSpot    = !gSpot;    gTitleDirty = true; }
    if (keyTapped(w, GLFW_KEY_T)) { gLightRun = !gLightRun; }
    // [ және ]: барлық кубтың shininess-ін бірдей коэффициентке көбейтеді (қатардағы айырмашылық сақталады)
    if (keyTapped(w, GLFW_KEY_LEFT_BRACKET))  { gShinScale = std::max(gShinScale * 0.5f, 0.5f); gTitleDirty = true; }
    if (keyTapped(w, GLFW_KEY_RIGHT_BRACKET)) { gShinScale = std::min(gShinScale * 2.0f, 4.0f); gTitleDirty = true; }
}

void updateTitle(GLFWwindow* w) {
    char buf[256];
    std::snprintf(buf, sizeof(buf),
        "Week14 SRS | %s | SpecMap: %s | Atten: %s | Light: %s | Shininess x%.1f",
        gBlinn ? "Blinn-Phong" : "Phong",
        gSpecMap ? "ON" : "OFF",
        gAtten ? "ON" : "OFF",
        gSpot ? "Spotlight" : "Point",
        gShinScale);
    glfwSetWindowTitle(w, buf);
    gTitleDirty = false;
}

// ---------- текстура ----------
unsigned int makeTexture(int w, int h, GLenum fmt, const unsigned char* data) {
    unsigned int id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);                 // жол ұзындығы 4-ке еселі болмауы мүмкін
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    return id;
}

// Файл бар болса жүктейді. Жоқ болса: өзіміз жасаған ауыстырғыш (ағаш - қара, темір жиек - ақ)
unsigned int loadTexture(const std::string& path, bool isSpecular) {
    stbi_set_flip_vertically_on_load(true);                // OpenGL-де v төменнен жоғары
    int w = 0, h = 0, n = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 0);
    if (data) {
        GLenum fmt = (n == 4) ? GL_RGBA : (n == 3 ? GL_RGB : (n == 2 ? GL_RG : GL_RED));
        unsigned int id = makeTexture(w, h, fmt, data);
        stbi_image_free(data);
        std::cout << path << " " << w << "x" << h << " arna: " << n << "\n";
        return id;
    }
    std::cerr << "Suret tabylmady: " << path << " - ishki ausystyrgysh zhasalady\n";
    const int N = 64, B = 6;
    unsigned char px[N * N * 3];
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            bool edge = (x < B || y < B || x >= N - B || y >= N - B);
            unsigned char* p = &px[(y * N + x) * 3];
            if (isSpecular) { p[0] = p[1] = p[2] = edge ? 255 : 0; }
            else if (edge)  { p[0] = 120; p[1] = 120; p[2] = 130; }   // темір жиек
            else            { p[0] = 150; p[1] = 100; p[2] = 55;  }   // ағаш
        }
    return makeTexture(N, N, GL_RGB, px);
}

// ---------- шейдерлер ----------
// Стенд шейдері. Құрылымдар uniform-нан БҰРЫН жарияланады.
const char* VS_STAND = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;
layout (location = 2) in vec3 aNormal;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat3 uNormalMatrix;

out vec3 FragPos;
out vec3 Normal;
out vec2 vTexCoord;

void main() {
    FragPos   = vec3(uModel * vec4(aPos, 1.0));
    Normal    = uNormalMatrix * aNormal;
    vTexCoord = aTexCoord;
    gl_Position = uProjection * uView * vec4(FragPos, 1.0);
}
)";

const char* FS_STAND = R"(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 vTexCoord;
out vec4 FragColor;

struct Material {
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
    float shininess;
};

struct Light {
    vec3  position;
    vec3  direction;      // прожектор осі (жарықтан сахнаға қарай)
    float cutOff;         // cos(12.5 градус)
    float outerCutOff;    // cos(17.5 градус)
    vec3  ambient;
    vec3  diffuse;
    vec3  specular;
    float Kc, Kl, Kq;
};

uniform sampler2D diffuseMap;     // 0-бірлік
uniform sampler2D specularMap;    // 1-бірлік
uniform vec3 viewPos;
uniform Material material;
uniform Light    light;
uniform int uBlinn;       // B
uniform int uUseSpecMap;  // M
uniform int uAtten;       // N
uniform int uSpot;        // P

void main() {
    vec3 norm     = normalize(Normal);
    vec3 lightDir = normalize(light.position - FragPos);   // беттен жарыққа
    vec3 viewDir  = normalize(viewPos - FragPos);          // беттен камераға

    vec3 texColor = texture(diffuseMap, vTexCoord).rgb;

    vec3 ambient = light.ambient * material.ambient;

    float diff   = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = light.diffuse * (diff * material.diffuse);

    float spec;
    if (uBlinn == 1) {
        vec3 halfway = normalize(lightDir + viewDir);      // L + V (минус емес!)
        spec = pow(max(dot(norm, halfway), 0.0), material.shininess);
    } else {
        vec3 R = reflect(-lightDir, norm);
        spec = pow(max(dot(viewDir, R), 0.0), material.shininess);
    }
    if (diff <= 0.0) spec = 0.0;                           // бет жарыққа артымен тұр: дақ жоқ

    // Картадағы сан түс емес: "осы нүкте қаншалықты жылтыр" коэффициенті
    float specK = (uUseSpecMap == 1) ? texture(specularMap, vTexCoord).r : 1.0;
    vec3 specular = light.specular * (spec * specK) * material.specular;

    // Прожектор: конус ішінде ғана diffuse/specular. ambient-ке қолданылмайды
    if (uSpot == 1) {
        float theta     = dot(lightDir, normalize(-light.direction));
        float epsilon   = light.cutOff - light.outerCutOff;
        float intensity = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);
        diffuse  *= intensity;
        specular *= intensity;
    }

    // Әлсіреу: ҮШ құраушыға да (ambient-ке де)
    if (uAtten == 1) {
        float d   = length(light.position - FragPos);
        float att = 1.0 / (light.Kc + light.Kl * d + light.Kq * d * d);
        ambient  *= att;
        diffuse  *= att;
        specular *= att;
    }

    // Текстура түсі ambient + diffuse-ке көбейтіледі, дақ жарықтың түсінде қалады
    FragColor = vec4((ambient + diffuse) * texColor + specular, 1.0);
}
)";

// Шам кубы үшін бөлек қарапайым шейдер: жарықтанбайды, таза ақ
const char* VS_LAMP = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
void main() { gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0); }
)";
const char* FS_LAMP = R"(
#version 330 core
out vec4 FragColor;
void main() { FragColor = vec4(1.0); }
)";

unsigned int compileStage(GLenum type, const char* src) {
    unsigned int id = glCreateShader(type);
    glShaderSource(id, 1, &src, nullptr);
    glCompileShader(id);
    int ok = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char msg[1024];
        glGetShaderInfoLog(id, 1024, nullptr, msg);
        std::cerr << "Shader qatesi:\n" << msg << "\n";
    }
    return id;
}

unsigned int buildProgram(const char* vs, const char* fs) {
    unsigned int v = compileStage(GL_VERTEX_SHADER, vs);
    unsigned int f = compileStage(GL_FRAGMENT_SHADER, fs);
    unsigned int p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    int ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char msg[1024];
        glGetProgramInfoLog(p, 1024, nullptr, msg);
        std::cerr << "Link qatesi:\n" << msg << "\n";
    }
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

// ---------- README есептерін бағдарламамен тексеру (терезесіз) ----------
void runCheck() {
    std::printf("=== 1-esep: 0.9^n ===\n");
    const int sh[5] = { 4, 16, 32, 128, 256 };
    for (int n : sh) std::printf("shininess %3d : %.10g\n", n, std::pow(0.9, n));

    std::printf("\n=== 2-esep: attenuation (Kc=%.1f Kl=%.2f Kq=%.3f) ===\n", KC, KL, KQ);
    const float ds[5] = { 2, 6, 10, 16, 24 };
    float first = 0.0f, last = 0.0f;
    for (int i = 0; i < 5; i++) {
        float den = KC + KL * ds[i] + KQ * ds[i] * ds[i];
        float att = 1.0f / den;
        if (i == 0) first = att;
        last = att;
        std::printf("d=%2.0f : denominator %.3f -> att %.4f\n", ds[i], den, att);
    }
    std::printf("first/last = %.2f\n", first / last);

    std::printf("\n=== 3-esep: Phong vs Blinn-Phong ===\n");
    glm::vec3 N(0, 1, 0), L(-0.707f, 0.707f, 0), V(0.966f, 0.259f, 0);
    glm::vec3 R = 2.0f * glm::dot(N, L) * N - L;
    glm::vec3 H = glm::normalize(L + V);
    float rv = glm::dot(R, V), nh = glm::dot(N, H);
    std::printf("R = (%.3f, %.3f, %.3f)  R.V = %.4f  angle = %.1f deg\n", R.x, R.y, R.z, rv, glm::degrees(std::acos(rv)));
    std::printf("H = (%.3f, %.3f, %.3f)  N.H = %.4f  angle = %.1f deg\n", H.x, H.y, H.z, nh, glm::degrees(std::acos(nh)));
    std::printf("shininess 32: Phong %.4f  Blinn %.4f  ratio %.1f\n", std::pow(rv, 32.0f), std::pow(nh, 32.0f),
                std::pow(nh, 32.0f) / std::pow(rv, 32.0f));
    float equalN = std::log(std::pow(rv, 32.0f)) / std::log(nh);
    std::printf("equal look: n = %.1f (x%.2f)\n", equalN, equalN / 32.0f);

    std::printf("\n=== 4-esep: ambient ===\n");
    float att24 = 1.0f / (KC + KL * 24 + KQ * 24 * 24);
    std::printf("att(24) = %.4f ; ambient 0.3 -> with att %.4f, without att 0.3000 (x%.1f)\n", att24, 0.3f * att24, 1.0f / att24);

    std::printf("\n=== 5-esep: spotlight ===\n");
    float cutOff = std::cos(glm::radians(CUT_DEG)), outer = std::cos(glm::radians(OUTER_DEG));
    float eps = cutOff - outer;
    std::printf("cutOff = %.4f  outerCutOff = %.4f  epsilon = %.4f\n", cutOff, outer, eps);
    const float ang[3] = { 10, 15, 20 };
    for (float a : ang) {
        float c = std::cos(glm::radians(a));
        float raw = (c - outer) / eps;
        std::printf("%2.0f deg : cos %.4f  raw %.3f  intensity %.3f\n", a, c, raw, std::clamp(raw, 0.0f, 1.0f));
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--check") == 0) { runCheck(); return 0; }

    if (!glfwInit()) { std::cerr << "GLFW qosylmady\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

    GLFWwindow* win = glfwCreateWindow(gWidth, gHeight, "Week14 SRS", nullptr, nullptr);
    if (!win) { std::cerr << "Tereze zhasalmady\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(win, mouseCallback);
    glfwSetScrollCallback(win, scrollCallback);
    glfwSetFramebufferSizeCallback(win, framebufferCallback);

    if (gladLoadGL(glfwGetProcAddress) == 0) { std::cerr << "GLAD qosylmady\n"; return -1; }
    glfwGetFramebufferSize(win, &gWidth, &gHeight);
    glViewport(0, 0, gWidth, gHeight);
    updateCameraVectors();

    std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\n";
    std::cout << "WASD+tintuir - kamera, Space/Shift - zhogary/tomen, scroll - zoom\n";
    std::cout << "B - Phong/Blinn-Phong, M - specular map, N - attenuation, P - spotlight/point\n";
    std::cout << "[ ] - shininess x0.5..x4, T - zharyqty toqtatu, Esc - shygu\n";

    // ---------- бір VAO, 10 куб + шам ----------
    const float cubeData[] = {
        // алдыңғы жақ (+Z)
         -0.5f,  -0.5f,   0.5f,  0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
          0.5f,  -0.5f,   0.5f,  1.0f, 0.0f,  0.0f, 0.0f, 1.0f,
          0.5f,   0.5f,   0.5f,  1.0f, 1.0f,  0.0f, 0.0f, 1.0f,
         -0.5f,  -0.5f,   0.5f,  0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
          0.5f,   0.5f,   0.5f,  1.0f, 1.0f,  0.0f, 0.0f, 1.0f,
         -0.5f,   0.5f,   0.5f,  0.0f, 1.0f,  0.0f, 0.0f, 1.0f,
        // артқы жақ (-Z)
          0.5f,  -0.5f,  -0.5f,  0.0f, 0.0f,  0.0f, 0.0f, -1.0f,
         -0.5f,  -0.5f,  -0.5f,  1.0f, 0.0f,  0.0f, 0.0f, -1.0f,
         -0.5f,   0.5f,  -0.5f,  1.0f, 1.0f,  0.0f, 0.0f, -1.0f,
          0.5f,  -0.5f,  -0.5f,  0.0f, 0.0f,  0.0f, 0.0f, -1.0f,
         -0.5f,   0.5f,  -0.5f,  1.0f, 1.0f,  0.0f, 0.0f, -1.0f,
          0.5f,   0.5f,  -0.5f,  0.0f, 1.0f,  0.0f, 0.0f, -1.0f,
        // сол жақ (-X)
         -0.5f,  -0.5f,  -0.5f,  0.0f, 0.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,  -0.5f,   0.5f,  1.0f, 0.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,   0.5f,   0.5f,  1.0f, 1.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,  -0.5f,  -0.5f,  0.0f, 0.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,   0.5f,   0.5f,  1.0f, 1.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,   0.5f,  -0.5f,  0.0f, 1.0f,  -1.0f, 0.0f, 0.0f,
        // оң жақ (+X)
          0.5f,  -0.5f,   0.5f,  0.0f, 0.0f,  1.0f, 0.0f, 0.0f,
          0.5f,  -0.5f,  -0.5f,  1.0f, 0.0f,  1.0f, 0.0f, 0.0f,
          0.5f,   0.5f,  -0.5f,  1.0f, 1.0f,  1.0f, 0.0f, 0.0f,
          0.5f,  -0.5f,   0.5f,  0.0f, 0.0f,  1.0f, 0.0f, 0.0f,
          0.5f,   0.5f,  -0.5f,  1.0f, 1.0f,  1.0f, 0.0f, 0.0f,
          0.5f,   0.5f,   0.5f,  0.0f, 1.0f,  1.0f, 0.0f, 0.0f,
        // төменгі жақ (-Y)
         -0.5f,  -0.5f,  -0.5f,  0.0f, 0.0f,  0.0f, -1.0f, 0.0f,
          0.5f,  -0.5f,  -0.5f,  1.0f, 0.0f,  0.0f, -1.0f, 0.0f,
          0.5f,  -0.5f,   0.5f,  1.0f, 1.0f,  0.0f, -1.0f, 0.0f,
         -0.5f,  -0.5f,  -0.5f,  0.0f, 0.0f,  0.0f, -1.0f, 0.0f,
          0.5f,  -0.5f,   0.5f,  1.0f, 1.0f,  0.0f, -1.0f, 0.0f,
         -0.5f,  -0.5f,   0.5f,  0.0f, 1.0f,  0.0f, -1.0f, 0.0f,
        // жоғарғы жақ (+Y)
         -0.5f,   0.5f,   0.5f,  0.0f, 0.0f,  0.0f, 1.0f, 0.0f,
          0.5f,   0.5f,   0.5f,  1.0f, 0.0f,  0.0f, 1.0f, 0.0f,
          0.5f,   0.5f,  -0.5f,  1.0f, 1.0f,  0.0f, 1.0f, 0.0f,
         -0.5f,   0.5f,   0.5f,  0.0f, 0.0f,  0.0f, 1.0f, 0.0f,
          0.5f,   0.5f,  -0.5f,  1.0f, 1.0f,  0.0f, 1.0f, 0.0f,
         -0.5f,   0.5f,  -0.5f,  0.0f, 1.0f,  0.0f, 1.0f, 0.0f
    };
    const int VERTEX_COUNT = 36;

    unsigned int vao = 0, vbo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeData), cubeData, GL_STATIC_DRAW);
    const GLsizei stride = 8 * sizeof(float);              // pos(3) + uv(2) + normal(3)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(5 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    unsigned int progStand = buildProgram(VS_STAND, FS_STAND);
    unsigned int progLamp  = buildProgram(VS_LAMP, FS_LAMP);

    unsigned int texDiffuse  = loadTexture(std::string(ASSET_DIR) + "container.png", false);
    unsigned int texSpecular = loadTexture(std::string(ASSET_DIR) + "container_specular.png", true);

    // uniform орындары
    auto U = [&](const char* name) { return glGetUniformLocation(progStand, name); };
    int uModel = U("uModel"), uView = U("uView"), uProj = U("uProjection"), uNormal = U("uNormalMatrix");
    int uViewPos = U("viewPos");
    int uBlinn = U("uBlinn"), uUseSpec = U("uUseSpecMap"), uAtten = U("uAtten"), uSpot = U("uSpot");
    int uMatSpec = U("material.specular"), uMatShin = U("material.shininess");
    int uLightPos = U("light.position"), uLightDir = U("light.direction");

    // Тұрақты uniform-дар бір рет: бірліктер, материалдың ambient/diffuse, жарық түстері, коэффициенттер
    glUseProgram(progStand);
    glUniform1i(U("diffuseMap"), 0);
    glUniform1i(U("specularMap"), 1);                       // жылтырлық картасы - екінші бірлік
    glUniform3f(U("material.ambient"), 1.0f, 1.0f, 1.0f);
    glUniform3f(U("material.diffuse"), 1.0f, 1.0f, 1.0f);
    glUniform3f(U("light.ambient"),  0.3f, 0.3f, 0.3f);
    glUniform3f(U("light.diffuse"),  1.0f, 1.0f, 1.0f);
    glUniform3f(U("light.specular"), 1.0f, 1.0f, 1.0f);
    glUniform1f(U("light.Kc"), KC);
    glUniform1f(U("light.Kl"), KL);
    glUniform1f(U("light.Kq"), KQ);
    glUniform1f(U("light.cutOff"),      std::cos(glm::radians(CUT_DEG)));
    glUniform1f(U("light.outerCutOff"), std::cos(glm::radians(OUTER_DEG)));

    int lModel = glGetUniformLocation(progLamp, "uModel");
    int lView  = glGetUniformLocation(progLamp, "uView");
    int lProj  = glGetUniformLocation(progLamp, "uProjection");

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    float lightTime = 0.0f;
    float prev = (float)glfwGetTime();

    while (!glfwWindowShouldClose(win)) {
        float now = (float)glfwGetTime();
        float dt = now - prev;
        prev = now;

        handleInput(win, dt);
        if (gTitleDirty) updateTitle(win);
        if (gLightRun) lightTime += dt;

        // Жарық қатар бойымен жүреді (x: -5.5 .. 5.5), қатардың алдында тұрады
        glm::vec3 lightPos(5.5f * std::sin(lightTime * 0.6f), -0.25f, 2.0f);
        // Прожектор осі жарық қозғалған сайын қайта есептеледі: әрқашан сахна ортасына қарайды
        glm::vec3 lightDir = glm::normalize(SCENE_CENTER - lightPos);

        glClearColor(0.05f, 0.06f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float aspect = (gHeight > 0) ? (float)gWidth / (float)gHeight : 1.0f;
        glm::mat4 proj = glm::perspective(glm::radians(gFov), aspect, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(gCam.pos, gCam.pos + gCam.front, gCam.up);

        // ----- стенд кубтары -----
        glUseProgram(progStand);
        glUniformMatrix4fv(uProj, 1, GL_FALSE, glm::value_ptr(proj));
        glUniformMatrix4fv(uView, 1, GL_FALSE, glm::value_ptr(view));
        glUniform3fv(uViewPos, 1, glm::value_ptr(gCam.pos));         // әр кадр жаңарады
        glUniform3fv(uLightPos, 1, glm::value_ptr(lightPos));
        glUniform3fv(uLightDir, 1, glm::value_ptr(lightDir));
        glUniform1i(uBlinn,   gBlinn ? 1 : 0);
        glUniform1i(uUseSpec, gSpecMap ? 1 : 0);
        glUniform1i(uAtten,   gAtten ? 1 : 0);
        glUniform1i(uSpot,    gSpot ? 1 : 0);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texDiffuse);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, texSpecular);

        glBindVertexArray(vao);

        auto drawCube = [&](const glm::vec3& pos, const MatPreset& m) {
            glm::mat4 model = glm::translate(glm::mat4(1.0f), pos);
            model = glm::scale(model, glm::vec3(CUBE_SIZE));
            glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(model)));
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix3fv(uNormal, 1, GL_FALSE, glm::value_ptr(nm));
            // Материал uniform-дары әр куб үшін цикл ішінде жаңарады
            glUniform3fv(uMatSpec, 1, glm::value_ptr(m.spec));
            glUniform1f(uMatShin, m.shininess * gShinScale);
            glDrawArrays(GL_TRIANGLES, 0, VERTEX_COUNT);
        };

        for (int i = 0; i < 5; i++)                                   // 1-қатар: материал
            drawCube(glm::vec3(ROW_X[i], ROW1_Y, 0.0f), ROW1[i]);
        for (int i = 0; i < 5; i++)                                   // 2-қатар: қашықтық (материал C)
            drawCube(glm::vec3(ROW_X[i], ROW2_Y, ROW2_Z[i]), ROW1[2]);

        // ----- шам: кішкентай ақ куб, бөлек шейдермен -----
        glUseProgram(progLamp);
        glUniformMatrix4fv(lProj, 1, GL_FALSE, glm::value_ptr(proj));
        glUniformMatrix4fv(lView, 1, GL_FALSE, glm::value_ptr(view));
        glm::mat4 lm = glm::scale(glm::translate(glm::mat4(1.0f), lightPos), glm::vec3(0.25f));
        glUniformMatrix4fv(lModel, 1, GL_FALSE, glm::value_ptr(lm));
        glDrawArrays(GL_TRIANGLES, 0, VERTEX_COUNT);

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteTextures(1, &texDiffuse);
    glDeleteTextures(1, &texSpecular);
    glDeleteProgram(progStand);
    glDeleteProgram(progLamp);
    glfwTerminate();
    return 0;
}
