#define GLM_ENABLE_EXPERIMENTAL

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/norm.hpp>

#include <vector>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <string>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const float WORLD_RADIUS = 10000.0f;
const float VOLCANO_HEIGHT = 3000.0f;
const float VOLCANO_BASE_RADIUS = 4000.0f;
const float VOLCANO_CRATER_RADIUS = 500.0f;
const int SLICES = 128;
const int STACKS = 128;

const float C_VALUE = VOLCANO_HEIGHT / std::sqrt((VOLCANO_BASE_RADIUS / VOLCANO_CRATER_RADIUS) * (VOLCANO_BASE_RADIUS / VOLCANO_CRATER_RADIUS) - 1.0f);

const int NUM_BUBBLES = 150;
const float BUBBLE_MIN_RADIUS = 50.0f;
const float BUBBLE_MAX_RADIUS = 200.0f;
const float BUBBLE_GROWTH_RATE = 20.0f;

const glm::vec3 FOG_COLOR = glm::vec3(0.7f, 0.85f, 0.95f);
const float FOG_DENSITY = 0.00015f;

const float CUT_OFF_INNER = glm::cos(glm::radians(10.0f));
const float CUT_OFF_OUTER = glm::cos(glm::radians(15.0f));
const glm::vec3 SPOT_INTENSITY = glm::vec3(1.0f, 1.0f, 1.0f) * 1.5f;
const float CAMERA_SPEED = 5000.0f; // Szybkoœæ ruchu kamery

struct Bubble {
    glm::vec3 pos;
    float radius;
    float growthRate;
};

struct SortedBubble {
    float distance;
    int index;
};

std::vector<Bubble> bubbles;

const char* vertexShaderSrc = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
out vec3 FragPos;
out vec3 Normal;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main(){
    FragPos = vec3(model * vec4(aPos,1.0));
    Normal = mat3(transpose(inverse(model)))*aNormal;  
    gl_Position = projection * view * vec4(FragPos,1.0);
}
)GLSL";

const char* fragmentShaderSrc = R"GLSL(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
out vec4 FragColor;

uniform vec3 viewPos;
uniform vec3 lightDir; 
uniform vec3 objectColor;
uniform float alpha;

uniform vec3 fogColor;
uniform float fogDensity;

uniform vec3 spotPos;      
uniform vec3 spotDir;      
uniform float cutOffInner; 
uniform float cutOffOuter; 
uniform vec3 spotIntensity; 

void main(){
    vec3 n = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    vec3 l_dir = normalize(-lightDir);
    
    // Ambient
    vec3 ambient = 0.15 * objectColor;
    
    // Diffuse
    float diff_sun = max(dot(n, l_dir), 0.0);
    vec3 diffuse_sun = diff_sun * objectColor;
    
    // Specular
    vec3 reflectDir_sun = reflect(-l_dir, n);
    float spec_sun = pow(max(dot(viewDir, reflectDir_sun), 0.0), 32.0);
    vec3 specular_sun = vec3(0.6) * spec_sun;
    
    vec3 result_directional = ambient + diffuse_sun + specular_sun;
    // --- 2. Oœwietlenie REFLEKTOR (z Kamery) ---
    vec3 lightToFrag = normalize(spotPos - FragPos); 
    
    float theta = dot(lightToFrag, -spotDir); 
    
    vec3 result_spotlight = vec3(0.0);
    
    if (theta > cutOffOuter) {
        float epsilon = cutOffInner - cutOffOuter;
        float intensity = clamp((theta - cutOffOuter) / epsilon, 0.0, 1.0);
        
        float diff_spot = max(dot(n, lightToFrag), 0.0);
        vec3 diffuse_spot = diff_spot * objectColor;
        
        vec3 reflectDir_spot = reflect(-lightToFrag, n);
        float spec_spot = pow(max(dot(viewDir, reflectDir_spot), 0.0), 32.0);
        vec3 specular_spot = vec3(0.8) * spec_spot;

        result_spotlight = intensity * (diffuse_spot + specular_spot) * spotIntensity;
    }
    
    vec3 calculatedColor = result_directional + result_spotlight;
    
    float distance = length(viewPos - FragPos);
    float fogFactor = exp(-fogDensity * distance);
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    
    vec3 finalColor = mix(fogColor, calculatedColor, fogFactor);
    
    FragColor = vec4(finalColor, alpha);
}
)GLSL";

glm::vec3 g_camPos = glm::vec3(10000.0f, 0.0f, 2000.0f);
glm::vec3 g_camTarget = glm::vec3(0.0f, 0.0f, VOLCANO_HEIGHT / 2.0f);
glm::vec3 g_camFront = glm::normalize(g_camTarget - g_camPos);
glm::vec3 g_camUp = glm::vec3(0.0f, 0.0f, 1.0f);
bool g_tKeyPressed = false;


void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow* window, float deltaTime, bool& transparencyEnabled) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    float velocity = CAMERA_SPEED * deltaTime;
    glm::vec3 front_flat = glm::normalize(glm::vec3(g_camFront.x, g_camFront.y, 0.0f));
    glm::vec3 right_flat = glm::normalize(glm::cross(front_flat, g_camUp));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        g_camPos += front_flat * velocity; 
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        g_camPos -= front_flat * velocity; 
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        g_camPos -= right_flat * velocity; 
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        g_camPos += right_flat * velocity;

    // brak obracania kamer¹ za pomoc¹ myszy
    g_camFront = glm::normalize(g_camTarget - g_camPos);

    // Prze³¹czanie Przezroczystoœci (T)
    if (glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS && !g_tKeyPressed) {
        transparencyEnabled = !transparencyEnabled;
        g_tKeyPressed = true;
        std::cout << "sortowanie " << (transparencyEnabled ? "Wlaczona" : "Wylaczona") << std::endl;
    }
    else if (glfwGetKey(window, GLFW_KEY_T) == GLFW_RELEASE) {
        g_tKeyPressed = false;
    }
}


struct Mesh {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    GLuint VAO = 0, VBO = 0, EBO = 0;
    void upload() {
        if (VAO == 0) glGenVertexArrays(1, &VAO);
        if (VBO == 0) glGenBuffers(1, &VBO);
        if (EBO == 0) glGenBuffers(1, &EBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }
    void draw() {
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
};

GLuint compileShader(const char* src, GLenum type) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(logLength, ' ');
        glGetShaderInfoLog(shader, logLength, nullptr, &log[0]);
        std::cerr << "Shader compilation error:\n" << log << std::endl;
    }
    return shader;
}

GLuint linkProgram(GLuint v, GLuint f) {
    GLuint program = glCreateProgram();
    glAttachShader(program, v);
    glAttachShader(program, f);
    glLinkProgram(program);
    GLint success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(logLength, ' ');
        glGetProgramInfoLog(program, logLength, nullptr, &log[0]);
        std::cerr << "Program link error:\n" << log << std::endl;
    }
    return program;
}

float compute_c(float a, float baseR, float H) {
    float ratio = baseR / a;
    float val = ratio * ratio - 1.0f;
    if (val <= 0.0f) val = 0.0001f;
    return H / std::sqrt(val);
}

Mesh generateHyperboloid(float H, float baseR, float craterR, int slices, int stacks) {
    Mesh mesh;
    float a = craterR;
    float c = compute_c(a, baseR, H);

    for (int i = 0;i <= stacks;i++) {
        float t = (float)i / (float)stacks;
        float z = t * H;
        float hRem = H - z;

        float r = a * std::sqrt(1.0f + (hRem * hRem) / (c * c));

        float drdhRem = a * hRem / (c * c * std::sqrt(1.0f + (hRem * hRem) / (c * c)));
        float drdz = -drdhRem;

        for (int j = 0;j <= slices;j++) {
            float phi = (float)j / (float)slices * 2.0f * M_PI;
            float x = r * cos(phi);
            float y = r * sin(phi);

            glm::vec3 n_unnorm = glm::vec3(x, y, -r * drdz);
            glm::vec3 n = glm::normalize(n_unnorm);

            mesh.vertices.push_back(x); mesh.vertices.push_back(y); mesh.vertices.push_back(z);
            mesh.vertices.push_back(n.x); mesh.vertices.push_back(n.y); mesh.vertices.push_back(n.z);
        }
    }

    for (int i = 0;i < stacks;i++) {
        for (int j = 0;j < slices;j++) {
            unsigned int a0 = i * (slices + 1) + j;
            unsigned int a1 = a0 + 1;
            unsigned int b0 = (i + 1) * (slices + 1) + j;
            unsigned int b1 = b0 + 1;

            mesh.indices.push_back(a0); mesh.indices.push_back(a1); mesh.indices.push_back(b0);
            mesh.indices.push_back(a1); mesh.indices.push_back(b1); mesh.indices.push_back(b0);
        }
    }

    unsigned int centerIndex = (unsigned int)(mesh.vertices.size() / 6);
    mesh.vertices.push_back(0.0f); mesh.vertices.push_back(0.0f); mesh.vertices.push_back(H);
    mesh.vertices.push_back(0.0f); mesh.vertices.push_back(0.0f); mesh.vertices.push_back(1.0f);

    unsigned int topRingStart = stacks * (slices + 1);

    for (int j = 0;j < slices;j++) {
        unsigned int topVert = topRingStart + j;
        unsigned int nextTop = topRingStart + j + 1;

        mesh.indices.push_back(centerIndex);
        mesh.indices.push_back(topVert);
        mesh.indices.push_back(nextTop);
    }

    mesh.upload();
    return mesh;
}

float getVolcanoRadius(float z) {
    if (z > VOLCANO_HEIGHT) {
        return VOLCANO_CRATER_RADIUS;
    }
    if (z < 0.0f) {
        return VOLCANO_BASE_RADIUS;
    }

    float a = VOLCANO_CRATER_RADIUS;
    float hRem = VOLCANO_HEIGHT - z;

    float r = a * std::sqrt(1.0f + (hRem * hRem) / (C_VALUE * C_VALUE));
    return glm::max(r, VOLCANO_CRATER_RADIUS);
}

Mesh generateGround(float radius, int slices) {
    Mesh mesh;
    mesh.vertices.push_back(0.0f); mesh.vertices.push_back(0.0f); mesh.vertices.push_back(0.0f);
    mesh.vertices.push_back(0.0f); mesh.vertices.push_back(0.0f); mesh.vertices.push_back(1.0f);
    for (int j = 0;j <= slices;j++) {
        float phi = (float)j / (float)slices * 2.0f * M_PI;
        float x = radius * cos(phi);
        float y = radius * sin(phi);
        mesh.vertices.push_back(x); mesh.vertices.push_back(y); mesh.vertices.push_back(0.0f);
        mesh.vertices.push_back(0.0f); mesh.vertices.push_back(0.0f); mesh.vertices.push_back(1.0f);
    }
    for (int j = 0;j < slices;j++) {
        mesh.indices.push_back(0); mesh.indices.push_back(j + 1); mesh.indices.push_back(j + 2);
    }
    mesh.upload();
    return mesh;
}

Mesh generateBox(float sx, float sy, float sz) {
    Mesh m;
    glm::vec3 verts[8] = { {-sx / 2,-sy / 2,-sz / 2},{sx / 2,-sy / 2,-sz / 2},{sx / 2,sy / 2,-sz / 2},{-sx / 2,sy / 2,-sz / 2},
                            {-sx / 2,-sy / 2,sz / 2},{sx / 2,-sy / 2,sz / 2},{sx / 2,sy / 2,sz / 2},{-sx / 2,sy / 2,sz / 2} };
    int faces[6][4] = { {0,1,2,3},{4,5,6,7},{0,1,5,4},{2,3,7,6},{1,2,6,5},{0,3,7,4} };
    glm::vec3 norms[6] = { {0,0,-1},{0,0,1},{0,-1,0},{0,1,0},{1,0,0},{-1,0,0} };
    for (int f = 0;f < 6;f++) {
        for (int v = 0;v < 4;v++) {
            glm::vec3 p = verts[faces[f][v]];
            m.vertices.push_back(p.x); m.vertices.push_back(p.y); m.vertices.push_back(p.z);
            m.vertices.push_back(norms[f].x); m.vertices.push_back(norms[f].y); m.vertices.push_back(norms[f].z);
        }
        unsigned int idx = (unsigned int)(m.vertices.size() / 6) - 4;
        m.indices.push_back(idx); m.indices.push_back(idx + 1); m.indices.push_back(idx + 2);
        m.indices.push_back(idx); m.indices.push_back(idx + 2); m.indices.push_back(idx + 3);
    }
    m.upload();
    return m;
}

Mesh generateSphere(float radius, int slices, int stacks) {
    Mesh mesh;
    for (int i = 0;i <= stacks;i++) {
        float v = (float)i / (float)stacks;
        float z = radius * cos(v * M_PI);
        float r = radius * sin(v * M_PI);
        for (int j = 0;j <= slices;j++) {
            float u = (float)j / (float)slices;
            float phi = u * 2.0f * M_PI;
            float x = r * cos(phi);
            float y = r * sin(phi);
            glm::vec3 n = glm::normalize(glm::vec3(x, y, z));
            mesh.vertices.push_back(x); mesh.vertices.push_back(y); mesh.vertices.push_back(z);
            mesh.vertices.push_back(n.x); mesh.vertices.push_back(n.y); mesh.vertices.push_back(n.z);
        }
    }
    for (int i = 0;i < stacks;i++) {
        for (int j = 0;j < slices;j++) {
            unsigned int a = i * (slices + 1) + j;
            unsigned int b = a + slices + 1;
            mesh.indices.push_back(a); mesh.indices.push_back(b); mesh.indices.push_back(a + 1);
            mesh.indices.push_back(a + 1); mesh.indices.push_back(b); mesh.indices.push_back(b + 1);
        }
    }
    mesh.upload();
    return mesh;
}

void initBubbles() {
    bubbles.clear();
    for (int i = 0;i < NUM_BUBBLES;i++) {
        float x, y, z;
        float r_bubble;
        float dist_sq;

        do {
            x = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * WORLD_RADIUS;
            y = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * WORLD_RADIUS;
            z = -500.0f;
            dist_sq = x * x + y * y;
        } while (dist_sq < (VOLCANO_BASE_RADIUS + BUBBLE_MAX_RADIUS) * (VOLCANO_BASE_RADIUS + BUBBLE_MAX_RADIUS));

        r_bubble = BUBBLE_MIN_RADIUS + ((float)rand() / RAND_MAX) * (BUBBLE_MAX_RADIUS - BUBBLE_MIN_RADIUS);
        bubbles.push_back({ glm::vec3(x,y,z), r_bubble, BUBBLE_GROWTH_RATE });
    }
}

void updateBubbles(float deltaTime) {
    for (auto& b : bubbles) {
        b.pos.z += 200.0f * deltaTime;
        b.radius += b.growthRate * deltaTime;

        if (b.pos.z > 0.0f && b.pos.z <= VOLCANO_HEIGHT) {
            float required_r = getVolcanoRadius(b.pos.z);
            float current_dist_sq = b.pos.x * b.pos.x + b.pos.y * b.pos.y;

            if (current_dist_sq < (required_r + b.radius) * (required_r + b.radius)) {
                b.pos.z = 0.0f;
            }
        }

        if (b.pos.z > 1.5f * VOLCANO_HEIGHT || b.radius > 2.0f * BUBBLE_MAX_RADIUS) {
            float x, y;
            float dist_sq;
            do {
                x = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * WORLD_RADIUS;
                y = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * WORLD_RADIUS;
                dist_sq = x * x + y * y;
            } while (dist_sq < (VOLCANO_BASE_RADIUS + BUBBLE_MAX_RADIUS) * (VOLCANO_BASE_RADIUS + BUBBLE_MAX_RADIUS));

            b.pos.x = x;
            b.pos.y = y;
            b.pos.z = -500.0f;
            b.radius = BUBBLE_MIN_RADIUS + ((float)rand() / RAND_MAX) * (BUBBLE_MAX_RADIUS - BUBBLE_MIN_RADIUS);
        }
    }
}

void drawBubbles(GLuint prog, Mesh& sphere, const glm::vec3& camPos, bool transparencyEnabled) {
    GLint locModel = glGetUniformLocation(prog, "model");
    GLint locColor = glGetUniformLocation(prog, "objectColor");
    GLint locAlpha = glGetUniformLocation(prog, "alpha");

    std::vector<SortedBubble> sortedBubbles;
    sortedBubbles.reserve(NUM_BUBBLES);
    for (size_t i = 0; i < bubbles.size(); ++i) {
        float distSq = glm::length2(bubbles[i].pos - camPos);
        sortedBubbles.push_back({ distSq, (int)i });
    }

    if (transparencyEnabled) {
        std::sort(sortedBubbles.begin(), sortedBubbles.end(),
            [](const SortedBubble& a, const SortedBubble& b) {
                return a.distance > b.distance;
            });
    }

    for (const auto& sb : sortedBubbles) {
        const Bubble& b = bubbles[sb.index];
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, b.pos);
        model = glm::scale(model, glm::vec3(b.radius));
        glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(model));
        glUniform3f(locColor, 0.6f, 0.8f, 1.0f);
        glUniform1f(locAlpha, 0.4f);
        sphere.draw();
    }
}


int main() {
    srand((unsigned int)time(0));
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 600, "Volcano", NULL, NULL);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    // Ustawienie funkcji zwrotnej dla rozmiaru okna
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);

    GLuint v = compileShader(vertexShaderSrc, GL_VERTEX_SHADER);
    GLuint f = compileShader(fragmentShaderSrc, GL_FRAGMENT_SHADER);
    GLuint prog = linkProgram(v, f);
    glDeleteShader(v); glDeleteShader(f);

    Mesh volcano = generateHyperboloid(VOLCANO_HEIGHT, VOLCANO_BASE_RADIUS, VOLCANO_CRATER_RADIUS, SLICES, STACKS);
    Mesh ground = generateGround(WORLD_RADIUS, 64);
    Mesh heliBody = generateBox(500.0f, 250.0f, 150.0f);
    Mesh sphere = generateSphere(1.0f, 16, 16);

    glm::vec3 lightDir = glm::normalize(glm::vec3(-1.0f, -0.5f, -0.5f));
    glm::vec3 heliPos = glm::vec3(8000.0f, 8000.0f, 1000.0f);

    initBubbles();

    float lastFrame = 0.0f;
    bool transparencyEnabled = true;

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = (float)glfwGetTime();
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window, deltaTime, transparencyEnabled);

        updateBubbles(deltaTime);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);

        glClearColor(FOG_COLOR.x, FOG_COLOR.y, FOG_COLOR.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(prog);

        glm::vec3 camPos = g_camPos;
        glm::vec3 camFront = g_camFront;
        glm::mat4 view = glm::lookAt(camPos, g_camTarget, g_camUp); // Kamera zawsze patrzy na cel
        glm::mat4 projection = glm::perspective(glm::radians(60.0f), (float)width / (float)height, 0.1f, 50000.0f);

        GLint locModel = glGetUniformLocation(prog, "model");
        GLint locView = glGetUniformLocation(prog, "view");
        GLint locProj = glGetUniformLocation(prog, "projection");
        GLint locViewPos = glGetUniformLocation(prog, "viewPos");
        GLint locLightDir = glGetUniformLocation(prog, "lightDir");
        GLint locColor = glGetUniformLocation(prog, "objectColor");
        GLint locAlpha = glGetUniformLocation(prog, "alpha");
        GLint locFogColor = glGetUniformLocation(prog, "fogColor");
        GLint locFogDensity = glGetUniformLocation(prog, "fogDensity");
        GLint locSpotPos = glGetUniformLocation(prog, "spotPos");
        GLint locSpotDir = glGetUniformLocation(prog, "spotDir");
        GLint locCutOffInner = glGetUniformLocation(prog, "cutOffInner");
        GLint locCutOffOuter = glGetUniformLocation(prog, "cutOffOuter");
        GLint locSpotIntensity = glGetUniformLocation(prog, "spotIntensity");

        glUniformMatrix4fv(locView, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(locProj, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(locViewPos, 1, glm::value_ptr(camPos));
        glUniform3fv(locLightDir, 1, glm::value_ptr(lightDir));

        // Mg³a
        glUniform3fv(locFogColor, 1, glm::value_ptr(FOG_COLOR));
        glUniform1f(locFogDensity, FOG_DENSITY);

        glUniform3fv(locSpotPos, 1, glm::value_ptr(camPos));
        glUniform3fv(locSpotDir, 1, glm::value_ptr(camFront));
        glUniform1f(locCutOffInner, CUT_OFF_INNER);
        glUniform1f(locCutOffOuter, CUT_OFF_OUTER);
        glUniform3fv(locSpotIntensity, 1, glm::value_ptr(SPOT_INTENSITY));

        glDisable(GL_BLEND);

        // Teren
        glm::mat4 modelGround = glm::mat4(1.0f);
        modelGround = glm::translate(modelGround, glm::vec3(0.0f, 0.0f, -0.1f));
        glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(modelGround));
        glUniform3f(locColor, 0.3f, 0.7f, 0.3f);
        glUniform1f(locAlpha, 1.0f);
        ground.draw();

        // Wulkan
        glm::mat4 modelVolcano = glm::mat4(1.0f);
        glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(modelVolcano));
        glUniform3f(locColor, 0.45f, 0.2f, 0.12f);
        glUniform1f(locAlpha, 1.0f);
        volcano.draw();

        // Helikopter
        glm::mat4 modelHeli = glm::mat4(1.0f);
        modelHeli = glm::translate(modelHeli, heliPos);
        glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(modelHeli));
        glUniform3f(locColor, 0.8f, 0.1f, 0.1f);
        glUniform1f(locAlpha, 1.0f);
        heliBody.draw();

        // --- Rysowanie obiektów przezroczystych (SORTOWANIE I MIESZANIE W£¥CZONE) ---
        glEnable(GL_BLEND);
        drawBubbles(prog, sphere, camPos, transparencyEnabled);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}