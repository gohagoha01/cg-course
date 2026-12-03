// stb_image: #define тек бір .cpp-да, #include-тан БҰРЫН тұруы шарт
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

// Сурет қоятын папка. Басқа жерде болса, компиляцияда -DASSET_DIR="\"жол/\"" беруге болады
#ifndef ASSET_DIR
#define ASSET_DIR "assets/"
#endif

// ---------- терезе өлшемі (resize кезінде екеуі де жаңарады) ----------
int gWidth  = 1280;
int gHeight = 720;

static bool gPaused = false;                         // T — сахнаның айналуын тоқтату
static bool gKeyHeld[GLFW_KEY_LAST + 1] = { false };

// ---------- камера (9-апта) + yaw/pitch (10-апта) ----------
struct Camera {
    glm::vec3 pos   = glm::vec3(0.0f, 0.0f, 3.0f);    // камера орны
    glm::vec3 front = glm::vec3(0.0f, 0.0f, -1.0f);   // қарайтын бағыт (тінтуірден жаңарады)
    glm::vec3 up    = glm::vec3(0.0f, 1.0f, 0.0f);    // жоғары бағыт, әрқашан тұрақты
    float yaw   = -90.0f;   // -90: front (0,0,-1) болу үшін (yaw=0 болса +X-ке қарайды)
    float pitch = 0.0f;     // жоғары-төмен бұрыш
};
Camera gCamera;

const float CAM_SPEED     = 2.5f;    // бірлік/сек
const float CAM_MAX_RANGE = 20.0f;   // камера сахнадан алыс кетпесін
const float MOUSE_SENS    = 0.1f;    // 1 пиксель = 0.1 градус

// ---------- тінтуір күйі (10-апта) ----------
float gLastX = 640.0f;               // терезе ортасы
float gLastY = 360.0f;
bool  gFirstMouse = true;            // бірінші callback-те секіріп кетпеу үшін

// ---------- зум (10-апта) ----------
float gFov = 45.0f;

// ---------- 12-апта: екі текстураның араласуы ----------
float gBlend = 0.5f;       // 0 = тек 1-сурет, 1 = тек 2-сурет (Up/Down, dt арқылы)
int   gMixMode = 0;        // M: 0 = mix(a,b,blend), 1 = альфамен жапсыру, 2 = төменнен жоғары ауысу

// ---------- 13-апта: жарық және нормаль матрицасын тексеру ----------
glm::vec3 gLightPos(1.2f, 1.0f, 2.0f);   // жарық көзінің дүниелік орны
glm::vec3 gLightColor(1.0f, 1.0f, 1.0f);
bool gScaleDemo = false;                 // 7: кубты біркелкі емес масштабтау (1,2,1)
bool gUseNormalMatrix = true;            // 8: true = transpose(inverse(mat3(model))), false = mat3(model)

// ---------- 14-апта: Блинн-Фонг, материал, әлсіреу ----------
float gShininess   = 32.0f;   // 9 / 0: екі есе кемиді / артады (Блинн-Фонгта 32 - әдепкі)
bool  gBlinn       = true;    // B: true = Блинн-Фонг (halfway), false = Фонг (reflect)
bool  gUseSpecMap  = true;    // L: жылтырлық картасы қосулы/өшірулі
bool  gAttenOn     = true;    // K: қашықтыққа байланысты әлсіреу қосулы/өшірулі
// Әлсіреу коэффициенттері (кесте бойынша 50 бірлік қашықтық)
const float ATT_KC = 1.0f, ATT_KL = 0.09f, ATT_KQ = 0.032f;

// ---------- 7-8 апта: проекция және тексеру режимдері ----------

struct ViewParams {
    float nearPlane = 0.1f;
    float farPlane  = 100.0f;
    bool  ortho     = false;    // O
    bool  wireframe = false;    // Tab
    bool  depthOn   = true;     // 1
    bool  cullOn    = true;     // 2
    bool  cullFront = false;    // 3
    bool  zFightDemo = false;   // 6
};
ViewParams gView;

bool keyTapped(GLFWwindow* w, int key) {
    bool down = glfwGetKey(w, key) == GLFW_PRESS;
    bool tap  = down && !gKeyHeld[key];
    gKeyHeld[key] = down;
    return tap;
}

void handleResize(GLFWwindow*, int w, int h) {
    glViewport(0, 0, w, h);
    gWidth  = w;
    gHeight = h;
}

// Тінтуір қозғалғанда ғана шақырылады (әр кадрда емес)
void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (gFirstMouse) {
        gLastX = (float)xpos;
        gLastY = (float)ypos;
        gFirstMouse = false;
    }

    float xoffset = (float)xpos - gLastX;
    float yoffset = gLastY - (float)ypos;   // кері: экранның y-і төмен қарай өседі, pitch жоғары
    gLastX = (float)xpos;
    gLastY = (float)ypos;

    // Тінтуір — ығысу (пиксель), сондықтан dt-ге көбейтпейміз
    gCamera.yaw   += xoffset * MOUSE_SENS;
    gCamera.pitch += yoffset * MOUSE_SENS;

    // ±89°: 90°-та front worldUp-қа параллель болып, cross нөл вектор береді (NaN)
    gCamera.pitch = std::clamp(gCamera.pitch, -89.0f, 89.0f);

    glm::vec3 dir;
    dir.x = std::cos(glm::radians(gCamera.yaw)) * std::cos(glm::radians(gCamera.pitch));
    dir.y = std::sin(glm::radians(gCamera.pitch));
    dir.z = std::sin(glm::radians(gCamera.yaw)) * std::cos(glm::radians(gCamera.pitch));
    gCamera.front = glm::normalize(dir);
}

// Дөңгелек: fov кішірейсе — жақындайды
void scrollCallback(GLFWwindow*, double, double yoffset) {
    gFov -= (float)yoffset;
    gFov = std::clamp(gFov, 1.0f, 45.0f);
}

void applyGlState() {
    if (gView.depthOn) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (gView.cullOn)  glEnable(GL_CULL_FACE);  else glDisable(GL_CULL_FACE);
    glCullFace(gView.cullFront ? GL_FRONT : GL_BACK);
    glPolygonMode(GL_FRONT_AND_BACK, gView.wireframe ? GL_LINE : GL_FILL);
}

// Камераны пернетақтамен жылжыту (dt-ге көбейтілген, FPS-ке тәуелсіз)
void moveCamera(GLFWwindow* w, float dt) {
    float step = CAM_SPEED * dt;
    if (glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) step *= 2.0f;   // жүгіру

    glm::vec3 right = glm::normalize(glm::cross(gCamera.front, gCamera.up));

    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) gCamera.pos += step * gCamera.front;
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) gCamera.pos -= step * gCamera.front;
    if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) gCamera.pos -= right * step;
    if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) gCamera.pos += right * step;

    // Жоғары-төмен: әлемнің Y осі бойымен
    if (glfwGetKey(w, GLFW_KEY_SPACE)      == GLFW_PRESS) gCamera.pos += step * glm::vec3(0.0f, 1.0f, 0.0f);
    if (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) gCamera.pos -= step * glm::vec3(0.0f, 1.0f, 0.0f);

    // Камера орнынан 20 бірліктен аспасын
    float dist = glm::length(gCamera.pos);
    if (dist > CAM_MAX_RANGE) gCamera.pos = gCamera.pos / dist * CAM_MAX_RANGE;
}

void readInput(GLFWwindow* w) {
    if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(w, true);

    if (keyTapped(w, GLFW_KEY_T)) gPaused = !gPaused;

    // R — бастапқы орынға қайту, P — координат
    if (keyTapped(w, GLFW_KEY_R)) {
        gCamera = Camera();
        gFov = 45.0f;
    }
    if (keyTapped(w, GLFW_KEY_P)) {
        std::cout << "camPos: " << gCamera.pos.x << ", "
                  << gCamera.pos.y << ", " << gCamera.pos.z
                  << "  yaw: " << gCamera.yaw << " pitch: " << gCamera.pitch << "\n";
    }

    if (keyTapped(w, GLFW_KEY_O)) {
        gView.ortho = !gView.ortho;
        std::cout << (gView.ortho ? "Rezhim: ortho\n" : "Rezhim: perspective\n");
    }
    if (keyTapped(w, GLFW_KEY_TAB)) gView.wireframe = !gView.wireframe;

    // M — араластыру тәсілін ауыстыру (0: blend, 1: альфа, 2: UV.y градиенті)
    if (keyTapped(w, GLFW_KEY_M)) {
        gMixMode = (gMixMode + 1) % 3;
        const char* names[3] = { "mix(a, b, blend)", "mix(a, b, b.a) - alfa", "mix(a, b, vTexCoord.y)" };
        std::cout << "Mix rezhimi: " << names[gMixMode] << "\n";
    }

    // 8-аптаның тексеру пернелері (сандар қатарында)
    if (keyTapped(w, GLFW_KEY_1)) {
        gView.depthOn = !gView.depthOn;
        std::cout << "Depth test: " << (gView.depthOn ? "ON" : "OFF") << "\n";
    }
    if (keyTapped(w, GLFW_KEY_2)) {
        gView.cullOn = !gView.cullOn;
        std::cout << "Culling: " << (gView.cullOn ? "ON" : "OFF") << "\n";
    }
    if (keyTapped(w, GLFW_KEY_3)) {
        gView.cullFront = !gView.cullFront;
        std::cout << "CullFace: " << (gView.cullFront ? "GL_FRONT" : "GL_BACK") << "\n";
    }
    if (keyTapped(w, GLFW_KEY_4)) {
        gView.nearPlane = (gView.nearPlane < 0.01f) ? 0.1f : 0.0001f;
        std::cout << "near = " << gView.nearPlane << "\n";
    }
    if (keyTapped(w, GLFW_KEY_5)) {
        gView.farPlane = (gView.farPlane > 500.0f) ? 100.0f : 1000.0f;
        std::cout << "far = " << gView.farPlane << "\n";
    }
    if (keyTapped(w, GLFW_KEY_6)) {
        gView.zFightDemo = !gView.zFightDemo;
        std::cout << "Z-fight demo: " << (gView.zFightDemo ? "ON" : "OFF") << "\n";
    }
    // 13-апта: нормаль матрицасын тексеру
    if (keyTapped(w, GLFW_KEY_7)) {
        gScaleDemo = !gScaleDemo;
        std::cout << "Biirkelki emes masshtab (1,2,1): " << (gScaleDemo ? "ON" : "OFF") << "\n";
    }
    if (keyTapped(w, GLFW_KEY_8)) {
        gUseNormalMatrix = !gUseNormalMatrix;
        std::cout << "Normal matrix: " << (gUseNormalMatrix ? "transpose(inverse(mat3(model)))" : "mat3(model) - QATE") << "\n";
    }
    // 14-апта: Блинн-Фонг параметрлері
    if (keyTapped(w, GLFW_KEY_9)) {
        gShininess = std::max(gShininess * 0.5f, 2.0f);
        std::cout << "shininess = " << gShininess << "\n";
    }
    if (keyTapped(w, GLFW_KEY_0)) {
        gShininess = std::min(gShininess * 2.0f, 512.0f);
        std::cout << "shininess = " << gShininess << "\n";
    }
    if (keyTapped(w, GLFW_KEY_B)) {
        gBlinn = !gBlinn;
        std::cout << "Model: " << (gBlinn ? "Blinn-Phong (halfway)" : "Phong (reflect) - shininess-ti 2-4 ese arttyr") << "\n";
    }
    if (keyTapped(w, GLFW_KEY_L)) {
        gUseSpecMap = !gUseSpecMap;
        std::cout << "Specular map: " << (gUseSpecMap ? "ON" : "OFF") << "\n";
    }
    if (keyTapped(w, GLFW_KEY_K)) {
        gAttenOn = !gAttenOn;
        std::cout << "Attenuation: " << (gAttenOn ? "ON" : "OFF") << "\n";
    }
    applyGlState();
}

// ---------- шейдер көмекшілері ----------
unsigned int compileStage(GLenum type, const char* src) {
    unsigned int id = glCreateShader(type);
    glShaderSource(id, 1, &src, nullptr);
    glCompileShader(id);
    int status = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &status);
    if (!status) {
        char msg[1024];
        glGetShaderInfoLog(id, 1024, nullptr, msg);
        std::cerr << "Shader qate: " << msg << "\n";
    }
    return id;
}

unsigned int buildProgram(const char* vsSrc, const char* fsSrc) {
    unsigned int vs = compileStage(GL_VERTEX_SHADER, vsSrc);
    unsigned int fs = compileStage(GL_FRAGMENT_SHADER, fsSrc);

    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    int status = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &status);
    if (!status) {
        char msg[1024];
        glGetProgramInfoLog(prog, 1024, nullptr, msg);
        std::cerr << "Link qate: " << msg << "\n";
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

// ---------- 11-апта: текстураны файлдан жүктеу ----------
// VBO-мен бірдей схема: Gen -> Bind -> дерек (glTexImage2D)
unsigned int loadTexture(const char* path, bool* ok = nullptr) {
    unsigned int id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);       // осыдан кейінгі glTex* осы текстураға барады

    // wrapping (UV 0..1 сыртына шықса) және фильтрация
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);  // алыстағы: mipmap
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);                // жақын: mipmap жоқ

    // OpenGL-де v осі төменнен жоғары, ал суретте жоғарыдан төмен: сондықтан аударамыз
    stbi_set_flip_vertically_on_load(true);

    int w = 0, h = 0, n = 0;
    unsigned char* data = stbi_load(path, &w, &h, &n, 0);
    if (data) {
        // Арна санынан формат: тұрақты GL_RGB болса, RGBA суретте түстер жылжиды
        // 1 арналы (сұр) сурет жылтырлық картасы үшін керек: шейдерде .r алынады
        GLenum fmt = (n == 4) ? GL_RGBA : (n == 3 ? GL_RGB : (n == 2 ? GL_RG : GL_RED));
        if (n != 4) glPixelStorei(GL_UNPACK_ALIGNMENT, 1);   // жол ұзындығы 4-ке еселі болмауы мүмкін
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);    // ТЕК glTexImage2D-ден кейін
        std::cout << path << " " << w << "x" << h << " arna: " << n << "\n";
        if (ok) *ok = true;
    } else {
        if (ok) *ok = false;
        std::cerr << "Suret zhuktelmedi: " << path << "\n";
    }
    stbi_image_free(data);                  // GPU-ға көшті, CPU көшірмесі керек емес
    return id;
}

// Жылтырлық картасы файлы табылмаса: өзіміз жасаймыз (ағаш - қара, темір жиек - ақ)
unsigned int makeFallbackSpecular() {
    const int N = 64, B = 6;                         // 64x64, жиек қалыңдығы 6 пиксель
    unsigned char px[N * N];
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            bool edge = (x < B || y < B || x >= N - B || y >= N - B);
            px[y * N + x] = edge ? 255 : 0;
        }
    unsigned int id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, N, N, 0, GL_RED, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    return id;
}

// Вершина шейдері: FragPos дүниелік кеңістікте (тек model), Normal нормаль матрицасымен түрленеді
const char* VS_CODE = R"(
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
    FragPos   = vec3(uModel * vec4(aPos, 1.0));     // дүниелік координат
    Normal    = uNormalMatrix * aNormal;
    vTexCoord = aTexCoord;
    gl_Position = uProjection * uView * vec4(FragPos, 1.0);   // model қайта қолданылмайды
}
)";

// Фрагмент шейдері: Блинн-Фонг (ambient + diffuse + specular), материал мен жарық құрылымдары,
// жылтырлық картасы (3-бірлік) және қашықтыққа байланысты әлсіреу.
// Текстура 12-аптадағыдай араласады (baseColor), uTint әдетте (1,1,1): Z-fight демосында ғана өзгереді.
// Құрылымдар uniform-нан БҰРЫН жарияланады
const char* FS_CODE = R"(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 vTexCoord;
out vec4 FragColor;

struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

struct Light {
    vec3 position;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float Kc, Kl, Kq;
};

uniform sampler2D texture1;   // 0-бірлік: сурет (diffuse карта)
uniform sampler2D texture2;   // 1-бірлік: екінші сурет
uniform sampler2D specularMap;// 2-бірлік: жылтырлық картасы
uniform float blend;          // екінші суреттің үлесі, 0..1
uniform int   uMode;          // 0: blend, 1: альфа, 2: vTexCoord.y
uniform vec3  uTint;
uniform int   uBlinn;         // 1: Блинн-Фонг, 0: Фонг
uniform int   uUseSpecMap;    // 1: карта, 0: бүкіл бет бірдей жылтыр
uniform int   uAtten;         // 1: әлсіреу қосулы

uniform vec3 viewPos;         // камераның дүниелік координаты
uniform Material material;
uniform Light    light;

void main() {
    vec4 a = texture(texture1, vTexCoord);
    vec4 b = texture(texture2, vTexCoord);

    vec4 baseColor;
    if (uMode == 0)      baseColor = mix(a, b, blend);
    else if (uMode == 1) baseColor = mix(a, b, b.a);
    else                 baseColor = mix(a, b, vTexCoord.y);

    vec3 norm     = normalize(Normal);
    vec3 lightDir = normalize(light.position - FragPos);   // беттен жарыққа қарай
    vec3 viewDir  = normalize(viewPos - FragPos);          // беттен камераға қарай

    vec3 ambient = light.ambient * material.ambient;

    float diff   = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = light.diffuse * (diff * material.diffuse);

    // Айналық құраушы: Блинн-Фонг (жарты бұрыш векторы) немесе Фонг (шағылған сәуле)
    float spec;
    if (uBlinn == 1) {
        vec3 halfway = normalize(lightDir + viewDir);
        spec = pow(max(dot(norm, halfway), 0.0), material.shininess);
    } else {
        vec3 R = reflect(-lightDir, norm);                 // минус: reflect түсетін сәуле бағытын күтеді
        spec = pow(max(dot(viewDir, R), 0.0), material.shininess);
    }
    // Диффузия 0 болса (бет жарыққа артымен тұр), дақ болмауы керек
    if (diff <= 0.0) spec = 0.0;

    // Картаның қызыл арнасы = "осы нүкте қаншалықты жылтыр" коэффициенті (1 арналы суретте тек .r бар)
    float specK = (uUseSpecMap == 1) ? texture(specularMap, vTexCoord).r : 1.0;
    vec3 specular = light.specular * spec * specK * material.specular;

    // Әлсіреу үш құраушыға да қолданылады (ambient-ке де)
    float att = 1.0;
    if (uAtten == 1) {
        float d = length(light.position - FragPos);
        att = 1.0 / (light.Kc + light.Kl * d + light.Kq * d * d);
    }

    vec3 lit = (ambient + diffuse) * baseColor.rgb * att;   // түс текстурадан
    vec3 shine = specular * att;                             // дақ жарықтың түсінде, текстураға көбейтілмейді
    FragColor = vec4((lit + shine) * uTint, 1.0);
}
)";

int main() {
    if (!glfwInit()) {
        std::cerr << "GLFW qosylmady\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

    GLFWwindow* win = glfwCreateWindow(gWidth, gHeight, "Week 14 - Blinn-Phong", nullptr, nullptr);
    if (!win) {
        std::cerr << "Tereze ashylmady\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(win);
    glfwSetFramebufferSizeCallback(win, handleResize);
    glfwSwapInterval(1);

    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(win, mouseCallback);
    glfwSetScrollCallback(win, scrollCallback);

    if (gladLoadGL(glfwGetProcAddress) == 0) {
        std::cerr << "GLAD qate\n";
        glfwTerminate();
        return -1;
    }

    glfwGetFramebufferSize(win, &gWidth, &gHeight);
    gLastX = gWidth * 0.5f;
    gLastY = gHeight * 0.5f;

    std::cout << "OpenGL: " << glGetString(GL_VERSION) << "\n";
    std::cout << "Kamera: tintuir - burylu, WASD - zhuru, Space/Shift - zhogary/tomen, Ctrl - zhugiru, scroll - zoom\n";
    std::cout << "Basqa: R - bastapqy, P - koordinat, T - pauza, O - ortho, Tab - wireframe, 1..6 - tekseru, ESC - shygu\n";
    std::cout << "Textura: Up/Down - blend, M - mix rezhimi\n";
    std::cout << "Zharyq: 7 - masshtab (1,2,1), 8 - normalMatrix ON/OFF\n";
    std::cout << "Blinn-Phong: 9/0 - shininess /2 x2, B - Blinn/Phong, L - specular map, K - attenuation\n";

    int texUnits = 0;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &texUnits);
    std::cout << "texture units: " << texUnits << "\n";

    int depthBits = 0;
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH,
                                          GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE, &depthBits);
    std::cout << "depth bits: " << depthBits << "\n";

    // ---------- КУБ: 36 вершина, әрқайсысы 8 float (позиция xyz + UV + нормаль) ----------
    // Әр жақта UV реті бірдей: (0,0)(1,0)(1,1) және (0,0)(1,1)(0,1).
    // Нормаль: жақтың 6 төбесінде бірдей, бірлік вектор (flat shading). Үшбұрыштар сыртынан CCW.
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

    // Stride 5 -> 8 (үш жерде). 0: позиция, 1: UV (offset 3), 2: нормаль (offset 5)
    const GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(5 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);

    unsigned int prog = buildProgram(VS_CODE, FS_CODE);

    int locModel = glGetUniformLocation(prog, "uModel");
    int locView  = glGetUniformLocation(prog, "uView");
    int locProj  = glGetUniformLocation(prog, "uProjection");
    int locTex1  = glGetUniformLocation(prog, "texture1");
    int locTex2  = glGetUniformLocation(prog, "texture2");
    int locBlend = glGetUniformLocation(prog, "blend");
    int locMode  = glGetUniformLocation(prog, "uMode");
    int locTint  = glGetUniformLocation(prog, "uTint");
    int locNormal = glGetUniformLocation(prog, "uNormalMatrix");
    int locSpecMap = glGetUniformLocation(prog, "specularMap");
    int locBlinn   = glGetUniformLocation(prog, "uBlinn");
    int locUseSpec = glGetUniformLocation(prog, "uUseSpecMap");
    int locAtten   = glGetUniformLocation(prog, "uAtten");
    int locViewPos = glGetUniformLocation(prog, "viewPos");
    int locShin    = glGetUniformLocation(prog, "material.shininess");

    // Екі текстураны циклге дейін жүктейміз: loadTexture өзгерген жоқ, тек екі рет шақырылады
    std::string path1 = std::string(ASSET_DIR) + "container.png";
    std::string path2 = std::string(ASSET_DIR) + "logo.png";       // төрт арналы PNG (альфасы бар)
    unsigned int tex1 = loadTexture(path1.c_str());
    unsigned int tex2 = loadTexture(path2.c_str());

    // 14-апта: жылтырлық картасы (3-ші текстуралық бірлік). Файл жоқ болса, өзіміз жасаймыз
    std::string path3 = std::string(ASSET_DIR) + "container_specular.png";
    bool specOk = false;
    unsigned int texSpec = loadTexture(path3.c_str(), &specOk);
    if (!specOk) {
        std::cout << "container_specular.png tabylmady - ishki karta zhasalady\n";
        glDeleteTextures(1, &texSpec);
        texSpec = makeFallbackSpecular();
    }

    // Бір рет: алдымен программаны байлаймыз, сосын sampler-ге бірлік НӨМІРІН береміз (ID емес)
    glUseProgram(prog);
    glUniform1i(locTex1, 0);
    glUniform1i(locTex2, 1);
    glUniform1i(locSpecMap, 2);                       // sampler-ге бірлік нөмірі: 2

    // Материал: ambient пен diffuse бірдей (заттың түсін текстура береді), specular ақ
    // Атауы нүктемен жазылады: GLSL құрылым мүшесін бөлек uniform ретінде ұстайды
    glUniform3f(glGetUniformLocation(prog, "material.ambient"),  1.0f, 1.0f, 1.0f);
    glUniform3f(glGetUniformLocation(prog, "material.diffuse"),  1.0f, 1.0f, 1.0f);
    glUniform3f(glGetUniformLocation(prog, "material.specular"), 1.0f, 1.0f, 1.0f);

    // Жарық қозғалмайды, сондықтан бір рет жеткілікті (қозғалса, цикл ішіне көшіру керек)
    glUniform3fv(glGetUniformLocation(prog, "light.position"), 1, glm::value_ptr(gLightPos));
    glUniform3f(glGetUniformLocation(prog, "light.ambient"),  0.2f * gLightColor.x, 0.2f * gLightColor.y, 0.2f * gLightColor.z);
    glUniform3f(glGetUniformLocation(prog, "light.diffuse"),  0.9f * gLightColor.x, 0.9f * gLightColor.y, 0.9f * gLightColor.z);
    glUniform3f(glGetUniformLocation(prog, "light.specular"), gLightColor.x, gLightColor.y, gLightColor.z);
    glUniform1f(glGetUniformLocation(prog, "light.Kc"), ATT_KC);
    glUniform1f(glGetUniformLocation(prog, "light.Kl"), ATT_KL);
    glUniform1f(glGetUniformLocation(prog, "light.Kq"), ATT_KQ);

    // Модель матрицасын және оған сәйкес нормаль матрицасын бірге жібереді
    // Нормаль матрицасы CPU-да есептеледі: шейдерде inverse() әр фрагментте қымбат болар еді
    auto uploadModel = [&](const glm::mat4& m) {
        glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(m));
        glm::mat3 nm = gUseNormalMatrix
                     ? glm::transpose(glm::inverse(glm::mat3(m)))
                     : glm::mat3(m);
        glUniformMatrix3fv(locNormal, 1, GL_FALSE, glm::value_ptr(nm));
    };

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // ---------- бес куб ----------
    const int CUBE_COUNT = 5;
    const glm::vec3 cubePos[CUBE_COUNT] = {
        glm::vec3( 0.0f,  0.0f,  0.0f),
        glm::vec3( 2.0f,  0.5f, -2.0f),
        glm::vec3(-1.8f, -0.3f, -1.0f),
        glm::vec3( 1.2f, -0.8f, -3.5f),
        glm::vec3(-2.2f,  1.0f, -4.0f)
    };

    float clock = 0.0f;                 // кубтардың айналу уақыты (T-мен тоқтайды)
    float prevTime = (float)glfwGetTime();

    while (!glfwWindowShouldClose(win)) {
        float nowT = (float)glfwGetTime();
        float dt = nowT - prevTime;
        prevTime = nowT;

        readInput(win);
        moveCamera(win, dt);

        // blend: үздіксіз әрекет, сондықтан dt-ге көбейтіледі (секундына 0.5 бірлік)
        if (glfwGetKey(win, GLFW_KEY_UP)   == GLFW_PRESS) gBlend += 0.5f * dt;
        if (glfwGetKey(win, GLFW_KEY_DOWN) == GLFW_PRESS) gBlend -= 0.5f * dt;
        gBlend = std::clamp(gBlend, 0.0f, 1.0f);   // шектемесе mix экстраполяцияға кетеді
        if (!gPaused) clock += dt;

        glClearColor(0.07f, 0.08f, 0.13f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(prog);

        // Әр кадр: алдымен glActiveTexture (қай ұя), сосын glBindTexture (нені саламыз)
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, tex2);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, texSpec);
        glUniform1f(locBlend, gBlend);
        glUniform1i(locMode, gMixMode);

        // Камера қозғалады, сондықтан viewPos әр кадр жаңарады (specular соған тәуелді)
        glUniform3fv(locViewPos, 1, glm::value_ptr(gCamera.pos));
        glUniform1f(locShin, gShininess);
        glUniform1i(locBlinn, gBlinn ? 1 : 0);
        glUniform1i(locUseSpec, gUseSpecMap ? 1 : 0);
        glUniform1i(locAtten, gAttenOn ? 1 : 0);

        float aspect = (gHeight > 0) ? (float)gWidth / (float)gHeight : 1.0f;

        glm::mat4 projection;
        if (gView.ortho) {
            projection = glm::ortho(-aspect, aspect, -1.0f, 1.0f,
                                    gView.nearPlane, gView.farPlane);
        } else {
            projection = glm::perspective(glm::radians(gFov), aspect,
                                          gView.nearPlane, gView.farPlane);
        }

        glm::mat4 view = glm::lookAt(gCamera.pos,
                                     gCamera.pos + gCamera.front,
                                     gCamera.up);

        glUniformMatrix4fv(locProj, 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(locView, 1, GL_FALSE, glm::value_ptr(view));

        glBindVertexArray(vao);

        if (!gView.zFightDemo) {
            glUniform3f(locTint, 1.0f, 1.0f, 1.0f);
            for (int i = 0; i < CUBE_COUNT; i++) {
                glm::mat4 model(1.0f);
                model = glm::translate(model, cubePos[i]);
                model = glm::rotate(model, clock * (0.5f + i * 0.3f),
                                    glm::vec3(0.3f, 1.0f, 0.0f));
                if (gScaleDemo) model = glm::scale(model, glm::vec3(1.0f, 2.0f, 1.0f));
                uploadModel(model);
                glDrawArrays(GL_TRIANGLES, 0, VERTEX_COUNT);
            }
        } else {
            // Текстура бірдей болғандықтан жыпылықтау көрінбей қалмас үшін екінші кубты қараңғылаймыз
            glm::mat4 modelA(1.0f);
            glUniform3f(locTint, 1.0f, 1.0f, 1.0f);
            uploadModel(modelA);
            glDrawArrays(GL_TRIANGLES, 0, VERTEX_COUNT);

            glm::mat4 modelB(1.0f);
            modelB = glm::translate(modelB, glm::vec3(0.0f, 0.0f, 0.001f));
            modelB = glm::rotate(modelB, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
            glUniform3f(locTint, 0.4f, 0.4f, 0.4f);
            uploadModel(modelB);
            glDrawArrays(GL_TRIANGLES, 0, VERTEX_COUNT);
        }

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteTextures(1, &tex1);
    glDeleteTextures(1, &tex2);
    glDeleteTextures(1, &texSpec);
    glDeleteProgram(prog);

    glfwTerminate();
    return 0;
}