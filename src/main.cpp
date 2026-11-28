#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <array>

// ============================================================
// MODERN LUXURY VILLA - THREE FLOORS + FIRST PERSON WALKTHROUGH
// OpenGL 3.3 Core | GLFW | GLAD | GLM
// ============================================================

const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

const char* vertexShaderSource = R"GLSL(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 FragPos;
out vec3 Normal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    vec4 worldPos = model * vec4(aPos, 1.0);
    FragPos = worldPos.xyz;
    Normal = mat3(transpose(inverse(model))) * aNormal;
    gl_Position = projection * view * worldPos;
}
)GLSL";

const char* fragmentShaderSource = R"GLSL(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
out vec4 FragColor;

uniform vec3 objectColor;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float emission;

void main()
{
    vec3 N = normalize(Normal);
    vec3 L = normalize(lightPos - FragPos);
    vec3 V = normalize(viewPos - FragPos);
    vec3 R = reflect(-L, N);

    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(V, R), 0.0), 32.0);

    vec3 ambient = 0.32 * objectColor;
    vec3 diffuse = 0.78 * diff * objectColor;
    vec3 specular = vec3(0.22) * spec;
    vec3 color = ambient + diffuse + specular + emission * objectColor;

    FragColor = vec4(color, 1.0);
}
)GLSL";

unsigned int shaderProgram = 0;
unsigned int cubeVAO = 0, cubeVBO = 0;

glm::vec3 cameraPos(0.0f, 1.65f, 4.5f);
float yaw = -90.0f;
float pitch = 0.0f;
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool mouseCaptured = true;
float deltaTime = 0.0f;
float lastFrame = 0.0f;
float cameraFov = 75.0f;

// TAB switches between an exterior orbit camera and first-person walkthrough.
bool orbitMode = true;
float orbitDistance = 23.0f;
glm::vec3 orbitTarget(0.0f, 3.8f, 0.0f);
bool onStairs = false;
int stairLowerFloor = 0;
bool stairAscending = true;
float previousPlayerZ = 0.0f;

glm::vec3 cameraFront(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);

const float WALK_SPEED = 4.2f;
const float PLAYER_RADIUS = 0.28f;
int currentFloor = 0;

// ---------------- SHADER HELPERS ----------------

unsigned int compileShader(GLenum type, const char* source)
{
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int success = 0;
    char log[1024];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "Shader compilation error:\n" << log << std::endl;
    }
    return shader;
}

unsigned int createShaderProgram()
{
    unsigned int vs = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);

    unsigned int program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    int success = 0;
    char log[1024];
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success)
    {
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "Program link error:\n" << log << std::endl;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

// ---------------- CUBE GEOMETRY ----------------

void setupCube()
{
    // 36 vertices: position + face normal for each triangle.
    const float vertices[] = {
        // back
        -0.5f,-0.5f,-0.5f,  0,0,-1,  0.5f,0.5f,-0.5f,  0,0,-1,  0.5f,-0.5f,-0.5f,  0,0,-1,
         0.5f,0.5f,-0.5f,  0,0,-1, -0.5f,-0.5f,-0.5f,  0,0,-1, -0.5f,0.5f,-0.5f,  0,0,-1,
        // front
        -0.5f,-0.5f,0.5f,  0,0,1,  0.5f,-0.5f,0.5f,  0,0,1,  0.5f,0.5f,0.5f,  0,0,1,
         0.5f,0.5f,0.5f,  0,0,1, -0.5f,0.5f,0.5f,  0,0,1, -0.5f,-0.5f,0.5f,  0,0,1,
        // left
        -0.5f,0.5f,0.5f, -1,0,0, -0.5f,0.5f,-0.5f, -1,0,0, -0.5f,-0.5f,-0.5f, -1,0,0,
        -0.5f,-0.5f,-0.5f, -1,0,0, -0.5f,-0.5f,0.5f, -1,0,0, -0.5f,0.5f,0.5f, -1,0,0,
        // right
         0.5f,0.5f,0.5f, 1,0,0,  0.5f,-0.5f,-0.5f, 1,0,0,  0.5f,0.5f,-0.5f, 1,0,0,
         0.5f,-0.5f,-0.5f, 1,0,0,  0.5f,0.5f,0.5f, 1,0,0,  0.5f,-0.5f,0.5f, 1,0,0,
        // bottom
        -0.5f,-0.5f,-0.5f, 0,-1,0,  0.5f,-0.5f,-0.5f, 0,-1,0,  0.5f,-0.5f,0.5f, 0,-1,0,
         0.5f,-0.5f,0.5f, 0,-1,0, -0.5f,-0.5f,0.5f, 0,-1,0, -0.5f,-0.5f,-0.5f, 0,-1,0,
        // top
        -0.5f,0.5f,-0.5f, 0,1,0,  0.5f,0.5f,0.5f, 0,1,0,  0.5f,0.5f,-0.5f, 0,1,0,
         0.5f,0.5f,0.5f, 0,1,0, -0.5f,0.5f,-0.5f, 0,1,0, -0.5f,0.5f,0.5f, 0,1,0
    };

    glGenVertexArrays(1, &cubeVAO);
    glGenBuffers(1, &cubeVBO);
    glBindVertexArray(cubeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void cube(glm::vec3 position, glm::vec3 size, glm::vec3 color, float emission = 0.0f)
{
    glm::mat4 model(1.0f);
    model = glm::translate(model, position);
    model = glm::scale(model, size);

    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1,
                       GL_FALSE, glm::value_ptr(model));
    glUniform3fv(glGetUniformLocation(shaderProgram, "objectColor"), 1,
                 glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(shaderProgram, "emission"), emission);

    glBindVertexArray(cubeVAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);
}

// ---------------- MATERIAL PALETTE ----------------

const glm::vec3 WALL       (0.83f, 0.81f, 0.76f);
const glm::vec3 WHITE      (0.94f, 0.93f, 0.89f);
const glm::vec3 FLOOR      (0.48f, 0.34f, 0.23f);
const glm::vec3 WOOD       (0.30f, 0.15f, 0.075f);
const glm::vec3 DARK       (0.075f, 0.085f, 0.10f);
const glm::vec3 GLASS      (0.20f, 0.55f, 0.68f);
const glm::vec3 SOFA       (0.55f, 0.52f, 0.46f);
const glm::vec3 BED        (0.78f, 0.75f, 0.68f);
const glm::vec3 GOLD       (0.72f, 0.48f, 0.19f);
const glm::vec3 GREEN      (0.12f, 0.32f, 0.16f);

// ---------------- FURNITURE HELPERS ----------------

void sofa(glm::vec3 p)
{
    cube(p + glm::vec3(0,0.38f,0), glm::vec3(2.5f,0.55f,0.9f), SOFA);
    cube(p + glm::vec3(0,0.78f,-0.36f), glm::vec3(2.5f,0.75f,0.18f), SOFA);
    for (int i = -1; i <= 1; ++i)
        cube(p + glm::vec3(i*0.78f,0.75f,0.05f),
             glm::vec3(0.68f,0.20f,0.65f), BED);
    for (int i : {-1,1})
        cube(p + glm::vec3(i*1.12f,0.45f,0), glm::vec3(0.22f,0.75f,0.95f), SOFA);
}

void bed(glm::vec3 p)
{
    cube(p + glm::vec3(0,0.28f,0), glm::vec3(2.1f,0.35f,2.7f), WOOD);
    cube(p + glm::vec3(0,0.52f,0.05f), glm::vec3(2.0f,0.18f,2.55f), BED);
    cube(p + glm::vec3(0,0.88f,-1.22f), glm::vec3(2.15f,1.0f,0.16f), WOOD);
    cube(p + glm::vec3(-0.48f,0.68f,-0.82f), glm::vec3(0.72f,0.18f,0.48f), WHITE);
    cube(p + glm::vec3(0.48f,0.68f,-0.82f), glm::vec3(0.72f,0.18f,0.48f), WHITE);
    cube(p + glm::vec3(-1.35f,0.35f,-0.8f), glm::vec3(0.45f,0.7f,0.55f), WOOD);
    cube(p + glm::vec3(1.35f,0.35f,-0.8f), glm::vec3(0.45f,0.7f,0.55f), WOOD);
}

void table(glm::vec3 p, glm::vec3 size, glm::vec3 color)
{
    cube(p, glm::vec3(size.x,0.12f,size.z), color);
    float legH = size.y;
    for (int x : {-1,1})
        for (int z : {-1,1})
            cube(p + glm::vec3(x*(size.x/2-0.08f),-legH/2,z*(size.z/2-0.08f)),
                 glm::vec3(0.10f,legH,0.10f), color);
}

void plant(glm::vec3 p)
{
    cube(p + glm::vec3(0,0.28f,0), glm::vec3(0.48f,0.55f,0.48f), WOOD);
    cube(p + glm::vec3(0,0.95f,0), glm::vec3(0.85f,1.0f,0.85f), GREEN);
    cube(p + glm::vec3(0.25f,1.35f,0.12f), glm::vec3(0.55f,0.65f,0.55f), GREEN);
}

// Extra architectural details used throughout the villa.
void wallPanel(glm::vec3 p, float width, float height, glm::vec3 color)
{
    cube(p, glm::vec3(width, height, 0.10f), color);
    for (int i = 0; i < 5; ++i)
        cube(p + glm::vec3(-width * 0.42f + i * width * 0.21f, 0, 0.08f),
             glm::vec3(0.035f, height * 0.92f, 0.035f), GOLD, 0.12f);
}

void ceilingFeature(float x, float y, float z)
{
    cube(glm::vec3(x, y, z), glm::vec3(1.15f, 0.07f, 0.42f), DARK);
    cube(glm::vec3(x, y - 0.055f, z), glm::vec3(0.78f, 0.035f, 0.12f), GOLD, 0.9f);
}

void kitchenDetails()
{
    // Sink, hob, oven and pendant lights.
    cube(glm::vec3(4.8f, 1.10f, 1.0f), glm::vec3(0.72f, 0.035f, 0.42f), GLASS);
    cube(glm::vec3(3.35f, 1.105f, 1.0f), glm::vec3(0.78f, 0.04f, 0.48f), DARK);
    cube(glm::vec3(5.7f, 0.78f, -0.5f), glm::vec3(0.82f, 0.62f, 0.05f), GLASS);
    for (int x = 2; x <= 5; x += 3)
    {
        cube(glm::vec3((float)x, 2.45f, 1.0f), glm::vec3(0.06f, 0.65f, 0.06f), DARK);
        cube(glm::vec3((float)x, 2.10f, 1.0f), glm::vec3(0.38f, 0.08f, 0.38f), GOLD, 0.45f);
    }
}

void bathroomSet(glm::vec3 p)
{
    cube(p + glm::vec3(0, 0.42f, 0), glm::vec3(1.25f, 0.82f, 0.78f), WHITE);
    cube(p + glm::vec3(0, 0.88f, 0), glm::vec3(1.30f, 0.08f, 0.82f), GLASS);
    cube(p + glm::vec3(0.65f, 0.42f, -0.95f), glm::vec3(0.95f, 0.82f, 1.35f), WHITE);
    cube(p + glm::vec3(0.65f, 0.88f, -0.95f), glm::vec3(1.0f, 0.06f, 1.4f), GLASS);
    cube(p + glm::vec3(-0.85f, 0.25f, -0.95f), glm::vec3(0.48f, 0.5f, 0.62f), WHITE);
}

void wardrobe(glm::vec3 p)
{
    cube(p, glm::vec3(1.8f, 2.35f, 0.62f), WOOD);
    cube(p + glm::vec3(-0.43f, 0, 0.33f), glm::vec3(0.035f, 2.15f, 0.025f), GOLD);
    cube(p + glm::vec3(0.43f, 0, 0.33f), glm::vec3(0.035f, 2.15f, 0.025f), GOLD);
}

void roomShell(float floorY, bool upper)
{
    // Four slab sections leave a real stairwell opening (x 1.2..3.1,
    // z -4.5..-0.6) so the stair flights can be seen and entered.
    cube(glm::vec3(-2.85f, floorY-0.12f, 0.0f), glm::vec3(8.1f,0.24f,12.0f), FLOOR);
    cube(glm::vec3(5.00f, floorY-0.12f, 0.0f), glm::vec3(3.8f,0.24f,12.0f), FLOOR);
    cube(glm::vec3(2.15f, floorY-0.12f, -5.25f), glm::vec3(1.9f,0.24f,1.5f), FLOOR);
    cube(glm::vec3(2.15f, floorY-0.12f, 2.70f), glm::vec3(1.9f,0.24f,6.6f), FLOOR);
    cube(glm::vec3(-6.9f,floorY+1.5f,0), glm::vec3(0.20f,3.0f,12.0f), WALL);
    cube(glm::vec3(6.9f,floorY+1.5f,0), glm::vec3(0.20f,3.0f,12.0f), WALL);
    cube(glm::vec3(0,floorY+1.5f,-5.9f), glm::vec3(14.0f,3.0f,0.20f), WALL);
    // Front facade split into two wings, leaving a wide entry opening.
    cube(glm::vec3(-4.6f,floorY+1.5f,5.9f), glm::vec3(4.6f,3.0f,0.20f), WALL);
    cube(glm::vec3(4.6f,floorY+1.5f,5.9f), glm::vec3(4.6f,3.0f,0.20f), WALL);

    // Interior divider walls leave broad door openings.
    cube(glm::vec3(0.0f,floorY+1.5f,-1.2f), glm::vec3(0.16f,3.0f,5.8f), WHITE);
    cube(glm::vec3(-3.0f,floorY+1.5f,2.8f), glm::vec3(7.8f,3.0f,0.16f), WHITE);
    cube(glm::vec3(3.8f,floorY+1.5f,2.8f), glm::vec3(6.0f,3.0f,0.16f), WHITE);

    // Ceiling edge beams; central area stays visually open for navigation.
    cube(glm::vec3(0,floorY+3.05f,0), glm::vec3(14.0f,0.12f,12.0f), WHITE);

    // Tall front windows flanking the entrance.
    cube(glm::vec3(-4.5f,floorY+1.45f,5.78f), glm::vec3(3.5f,2.45f,0.05f), GLASS);
    cube(glm::vec3(4.5f,floorY+1.45f,5.78f), glm::vec3(3.5f,2.45f,0.05f), GLASS);

    // Warm recessed ceiling lights.
    for (int x = -5; x <= 5; x += 5)
        for (int z = -4; z <= 4; z += 4)
            cube(glm::vec3((float)x,floorY+2.97f,(float)z),
                 glm::vec3(0.55f,0.06f,0.55f), GOLD, 0.8f);

    ceilingFeature(-4.7f, floorY + 2.90f, 0.0f);
    ceilingFeature(4.7f, floorY + 2.90f, 0.0f);
    (void)upper;
}

void groundFloor()
{
    roomShell(0.0f, false);

    // Living room: front-left.
    sofa(glm::vec3(-4.5f,0.0f,1.3f));
    table(glm::vec3(-4.5f,0.48f,-0.7f), glm::vec3(1.8f,0.9f,1.1f), WOOD);
    cube(glm::vec3(-6.55f,1.45f,-2.8f), glm::vec3(0.18f,2.2f,2.8f), DARK);
    cube(glm::vec3(-6.40f,1.5f,-2.8f), glm::vec3(0.05f,1.4f,2.3f), GLASS);

    // Dining table and six chairs.
    table(glm::vec3(3.7f,0.82f,-3.3f), glm::vec3(2.5f,0.78f,1.25f), WOOD);
    for (int i=-1; i<=1; ++i)
    {
        cube(glm::vec3(2.7f+i*0.9f,0.45f,-4.25f), glm::vec3(0.55f,0.9f,0.55f), DARK);
        cube(glm::vec3(2.7f+i*0.9f,0.45f,-2.35f), glm::vec3(0.55f,0.9f,0.55f), DARK);
    }

    // Kitchen island, counters and cabinets.
    cube(glm::vec3(4.0f,0.95f,1.0f), glm::vec3(3.4f,0.25f,1.1f), WHITE);
    cube(glm::vec3(4.0f,0.43f,1.0f), glm::vec3(3.2f,0.85f,0.95f), WOOD);
    cube(glm::vec3(5.7f,1.65f,-0.5f), glm::vec3(1.5f,1.0f,0.55f), DARK);
    cube(glm::vec3(5.7f,2.2f,-0.5f), glm::vec3(1.5f,0.08f,0.58f), WHITE);
    kitchenDetails();
    bathroomSet(glm::vec3(5.2f, 0.0f, 3.8f));
    wallPanel(glm::vec3(-4.5f, 1.65f, -5.48f), 2.6f, 2.5f, DARK);

    // Guest bedroom in rear-left zone.
    bed(glm::vec3(-4.3f,0.0f,-3.0f));
    cube(glm::vec3(-6.0f,1.2f,-5.55f), glm::vec3(1.3f,2.2f,0.12f), DARK);

    // Plants and entrance feature.
    plant(glm::vec3(-6.0f,0.0f,4.5f));
    plant(glm::vec3(6.0f,0.0f,4.5f));
    cube(glm::vec3(0,0.08f,6.9f), glm::vec3(5.2f,0.16f,2.0f), DARK);
}

void firstFloor()
{
    roomShell(3.25f, true);

    // Master suite left side.
    bed(glm::vec3(-4.1f,3.25f,-2.8f));
    cube(glm::vec3(-6.0f,4.5f,-5.5f), glm::vec3(1.4f,2.1f,0.12f), DARK);
    cube(glm::vec3(-2.0f,4.0f,-4.9f), glm::vec3(1.3f,1.5f,0.65f), WOOD);
    wardrobe(glm::vec3(-5.8f, 4.55f, 0.8f));
    bathroomSet(glm::vec3(-5.4f, 3.25f, 3.7f));

    // Bedroom right side.
    bed(glm::vec3(4.1f,3.25f,-2.8f));
    cube(glm::vec3(6.0f,4.5f,-5.5f), glm::vec3(1.4f,2.1f,0.12f), DARK);
    wardrobe(glm::vec3(5.7f, 4.55f, 0.8f));

    // Family lounge at front.
    sofa(glm::vec3(0.0f,3.25f,3.7f));
    table(glm::vec3(0.0f,3.72f,1.8f), glm::vec3(1.7f,0.8f,1.0f), WOOD);

    // Balcony outside the front facade.
    cube(glm::vec3(0,3.22f,7.0f), glm::vec3(8.0f,0.20f,2.2f), FLOOR);
    cube(glm::vec3(0,4.0f,8.0f), glm::vec3(8.0f,1.35f,0.08f), GLASS);
    cube(glm::vec3(-4.0f,4.0f,7.0f), glm::vec3(0.08f,1.35f,2.0f), GLASS);
    cube(glm::vec3(4.0f,4.0f,7.0f), glm::vec3(0.08f,1.35f,2.0f), GLASS);
}

void secondFloor()
{
    roomShell(6.5f, true);

    // Home theatre screen and tiered seating.
    cube(glm::vec3(0,8.1f,-5.55f), glm::vec3(5.0f,2.2f,0.12f), DARK);
    cube(glm::vec3(0,8.1f,-5.46f), glm::vec3(4.2f,1.5f,0.03f), GLASS);
    sofa(glm::vec3(0,6.5f,-1.5f));
    sofa(glm::vec3(0,6.5f,1.0f));

    // Gym equipment: bench, weights and treadmill.
    cube(glm::vec3(-4.3f,7.1f,-2.0f), glm::vec3(2.0f,0.25f,0.55f), DARK);
    cube(glm::vec3(-4.3f,7.45f,-2.0f), glm::vec3(1.4f,0.22f,0.45f), SOFA);
    cube(glm::vec3(-5.5f,6.9f,1.0f), glm::vec3(0.25f,0.9f,1.8f), DARK);
    cube(glm::vec3(-5.5f,7.4f,1.0f), glm::vec3(0.6f,0.08f,1.8f), GOLD);

    // Gaming / work desk.
    table(glm::vec3(4.2f,7.3f,1.8f), glm::vec3(2.8f,0.75f,0.9f), WOOD);
    cube(glm::vec3(4.2f,8.1f,1.45f), glm::vec3(1.4f,0.9f,0.08f), DARK);
    cube(glm::vec3(4.2f,8.1f,1.39f), glm::vec3(1.2f,0.7f,0.02f), GLASS);
    // Gaming PC tower, speakers and wall display.
    cube(glm::vec3(5.45f,7.75f,1.8f), glm::vec3(0.42f,0.82f,0.62f), DARK);
    cube(glm::vec3(5.45f,7.78f,1.47f), glm::vec3(0.24f,0.55f,0.025f), GLASS, 0.35f);
    cube(glm::vec3(3.1f,7.75f,1.8f), glm::vec3(0.22f,0.5f,0.22f), DARK);
    cube(glm::vec3(5.3f,7.75f,1.8f), glm::vec3(0.22f,0.5f,0.22f), DARK);

    // Rooftop terrace garden.
    cube(glm::vec3(0,6.65f,7.2f), glm::vec3(12.0f,0.18f,2.5f), FLOOR);
    plant(glm::vec3(-4.8f,6.75f,7.0f));
    plant(glm::vec3(4.8f,6.75f,7.0f));
}

void exterior()
{
    // Site ground, driveway and landscaped garden.
    cube(glm::vec3(0,-0.55f,0), glm::vec3(40.0f,0.7f,35.0f),
         glm::vec3(0.20f,0.30f,0.18f));
    cube(glm::vec3(0,-0.15f,13.0f), glm::vec3(8.0f,0.12f,12.0f),
         glm::vec3(0.35f,0.36f,0.37f));

    // Modern entrance canopy.
    cube(glm::vec3(0,3.25f,7.0f), glm::vec3(5.8f,0.25f,3.2f), DARK);
    cube(glm::vec3(-2.6f,1.6f,7.8f), glm::vec3(0.18f,3.2f,0.18f), GOLD);
    cube(glm::vec3(2.6f,1.6f,7.8f), glm::vec3(0.18f,3.2f,0.18f), GOLD);

    // Reflective blue swimming pool and coping on the garden's right side.
    cube(glm::vec3(11.0f, -0.12f, -1.0f), glm::vec3(7.0f, 0.22f, 10.0f), WHITE);
    cube(glm::vec3(11.0f, -0.005f, -1.0f), glm::vec3(6.55f, 0.035f, 9.55f), GLASS, 0.12f);
    for (int i = 0; i < 5; ++i)
        cube(glm::vec3(8.2f + i * 1.4f, 0.04f, -1.0f), glm::vec3(0.035f, 0.025f, 8.8f), WHITE, 0.1f);

    // Front garden planters and low boundary.
    for (int x : {-1,1})
    {
        cube(glm::vec3(x*8.0f,0.35f,5.0f), glm::vec3(2.0f,0.7f,2.0f), DARK);
        plant(glm::vec3(x*8.0f,0.7f,5.0f));
    }
}


// ---------------- STAIRCASE ----------------

// A compact U-turn staircase in the central-right part of the villa.
// Each flight has individual wooden treads and a dark supporting stringer.
// The same geometry is repeated between ground/first and first/second floors.
void staircaseFlight(float baseY, float startZ, bool reverse)
{
    const float stepRise = 0.255f;
    const float stepRun = 0.29f;
    const float stairX = 2.15f;
    const float stairWidth = 1.45f;
    const int steps = 12;

    for (int i = 0; i < steps; ++i)
    {
        float direction = reverse ? -1.0f : 1.0f;
        float z = startZ + direction * (i * stepRun);
        float y = baseY + (i + 0.5f) * stepRise;

        cube(glm::vec3(stairX, y, z),
             glm::vec3(stairWidth, 0.12f, stepRun + 0.035f), WOOD);

        // Slim golden nosing makes each tread easier to read visually.
        cube(glm::vec3(stairX, y + 0.065f, z + direction * stepRun * 0.46f),
             glm::vec3(stairWidth, 0.035f, 0.045f), GOLD);
    }

    // Sloping side supports.
    float endZ = startZ + (reverse ? -1.0f : 1.0f) * (steps - 1) * stepRun;
    float endY = baseY + (steps - 0.5f) * stepRise;
    glm::vec3 center((stairX - stairWidth * 0.48f), (baseY + endY) * 0.5f,
                     (startZ + endZ) * 0.5f);
    float length = glm::length(glm::vec2(endZ - startZ, endY - baseY));
    float angle = glm::degrees(atan2(endY - baseY, endZ - startZ));

    // Build the stringer as a sequence of dark support blocks under the treads.
    for (int i = 0; i < steps; ++i)
    {
        float direction = reverse ? -1.0f : 1.0f;
        float z = startZ + direction * (i * stepRun);
        float y = baseY + (i + 0.5f) * stepRise - 0.18f;
        cube(glm::vec3(stairX - stairWidth * 0.43f, y, z),
             glm::vec3(0.12f, 0.28f, 0.34f), DARK);
        cube(glm::vec3(stairX + stairWidth * 0.43f, y, z),
             glm::vec3(0.12f, 0.28f, 0.34f), DARK);
    }

    (void)center;
    (void)length;
    (void)angle;
}

void staircases()
{
    // Flight A rises from the ground floor toward the first-floor landing.
    staircaseFlight(0.0f, -4.25f, false);
    cube(glm::vec3(2.15f, 3.12f, -0.55f),
         glm::vec3(1.8f, 0.18f, 1.0f), FLOOR);

    // Flight B rises from the first floor toward the second-floor landing.
    staircaseFlight(3.25f, -4.25f, false);
    cube(glm::vec3(2.15f, 6.37f, -0.55f),
         glm::vec3(1.8f, 0.18f, 1.0f), FLOOR);

    // Glass-like guard rails around the stairwell edges.
    for (float floorY : {3.25f, 6.5f})
    {
        cube(glm::vec3(1.30f, floorY + 0.55f, -2.55f),
             glm::vec3(0.06f, 1.1f, 3.2f), GLASS);
        cube(glm::vec3(3.00f, floorY + 0.55f, -2.55f),
             glm::vec3(0.06f, 1.1f, 3.2f), GLASS);
    }

    // Warm vertical feature lights beside the stair flights.
    for (int i = 0; i < 6; ++i)
    {
        cube(glm::vec3(3.12f, 0.55f + i * 0.48f, -4.45f),
             glm::vec3(0.08f, 0.22f, 0.08f), GOLD, 0.65f);
        cube(glm::vec3(3.12f, 3.80f + i * 0.48f, -4.45f),
             glm::vec3(0.08f, 0.22f, 0.08f), GOLD, 0.65f);
    }
}

// ---------------- INPUT / CAMERA ----------------

void updateCameraVectors()
{
    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
    if (!mouseCaptured) return;

    if (firstMouse)
    {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;
    lastX = (float)xpos;
    lastY = (float)ypos;

    const float sensitivity = 0.10f;
    yaw += xoffset * sensitivity;
    pitch += yoffset * sensitivity;
    pitch = glm::clamp(pitch, -80.0f, 80.0f);
    updateCameraVectors();
}

void scrollCallback(GLFWwindow* window, double xoffset, double yoffset)
{
    if (orbitMode)
    {
        // In exterior mode, the wheel changes camera distance so the whole
        // building can fit on screen or be inspected close-up.
        orbitDistance -= static_cast<float>(yoffset) * 1.4f;
        orbitDistance = glm::clamp(orbitDistance, 9.0f, 48.0f);
    }
    else
    {
        cameraFov -= static_cast<float>(yoffset) * 3.0f;
        cameraFov = glm::clamp(cameraFov, 35.0f, 90.0f);
    }
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    // After pressing ESC to release the cursor, left-click the window to capture it again.
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && !mouseCaptured)
    {
        mouseCaptured = true;
        firstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
    {
        mouseCaptured = !mouseCaptured;
        glfwSetInputMode(window, GLFW_CURSOR,
                         mouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        firstMouse = true;
    }
    if (key == GLFW_KEY_TAB && action == GLFW_PRESS)
    {
        orbitMode = !orbitMode;
        firstMouse = true;
        if (orbitMode)
        {
            // Orbit mode is independent of the player's interior position.
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
        else
        {
            // Start the walkthrough at the front path, facing the entrance.
            cameraPos = glm::vec3(0.0f, 1.65f, 9.8f);
            yaw = -90.0f; pitch = 0.0f; currentFloor = 0;
            onStairs = false;
            updateCameraVectors();
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
    }

    // Floor teleport keys are retained as debugging shortcuts.
    if (action == GLFW_PRESS)
    {
        if (key == GLFW_KEY_1) { cameraPos = glm::vec3(0.0f, 1.65f, 4.5f); currentFloor = 0; onStairs = false; }
        if (key == GLFW_KEY_2) { cameraPos = glm::vec3(0.0f, 4.90f, 4.5f); currentFloor = 1; onStairs = false; }
        if (key == GLFW_KEY_3) { cameraPos = glm::vec3(0.0f, 8.15f, 4.5f); currentFloor = 2; onStairs = false; }
    }
}

struct CollisionBox { float minX, maxX, minZ, maxZ; };

bool blockedAt(float x, float z)
{
    // Villa perimeter. The central front doorway is kept open so the player
    // can walk from the garden/driveway into the house and back outside.
    // The outdoor site is walkable. Only collide with the actual villa walls;
    // this lets the player leave the entrance and walk around the exterior.
    if (x < -18.0f || x > 18.0f || z < -18.0f || z > 18.0f)
        return true;
    if (z < -5.45f && x > -7.1f && x < 7.1f)
        return true;
    if (z > 5.45f && (x < -2.25f || x > 2.25f) && x > -7.1f && x < 7.1f)
        return true;

    // Major interior partitions and large furniture footprints.
    const CollisionBox obstacles[] = {
        {-0.18f, 0.18f, -4.15f, 1.65f},
        {-6.9f, -6.55f, -5.8f, 5.8f}, {6.55f, 6.9f, -5.8f, 5.8f},
        {-6.8f, -2.2f, 2.62f, 2.98f}, {0.75f, 6.8f, 2.62f, 2.98f},
        {-5.9f, -3.0f, 0.4f, 2.3f},
        {-5.4f, -3.2f, -4.3f, -1.8f},
        {2.8f, 5.5f, -4.2f, -2.4f},
        {3.0f, 5.8f, 0.3f, 1.8f}
    };
    for (const auto& b : obstacles)
        if (x > b.minX - PLAYER_RADIUS && x < b.maxX + PLAYER_RADIUS &&
            z > b.minZ - PLAYER_RADIUS && z < b.maxZ + PLAYER_RADIUS)
            return true;
    return false;
}

float stairHeightAt(float z)
{
    // Stair treads rise from z=-4.35 (lower landing) toward z=-0.87 (upper).
    const float progress = glm::clamp((z + 4.35f) / 3.48f, 0.0f, 1.0f);
    return stairLowerFloor * 3.25f + progress * 3.06f;
}

void processMovement(GLFWwindow* window)
{
    if (orbitMode) return;

    float speed = WALK_SPEED * std::min(deltaTime, 0.04f);
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 1.8f;

    glm::vec3 forward = glm::normalize(glm::vec3(cameraFront.x, 0.0f, cameraFront.z));
    glm::vec3 right = glm::normalize(glm::cross(forward, cameraUp));
    glm::vec3 movement(0.0f);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) movement += forward;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) movement -= forward;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) movement -= right;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) movement += right;

    previousPlayerZ = cameraPos.z;
    if (glm::length(movement) > 0.001f)
    {
        movement = glm::normalize(movement) * speed;
        glm::vec3 candidate = cameraPos + movement;
        if (!blockedAt(candidate.x, cameraPos.z)) cameraPos.x = candidate.x;
        if (!blockedAt(cameraPos.x, candidate.z)) cameraPos.z = candidate.z;
    }

    // Stairwell occupies x=1.25..3.05 and z=-4.35..-0.87.
    const bool insideStairwell = cameraPos.x > 1.25f && cameraPos.x < 3.05f &&
                                 cameraPos.z > -4.42f && cameraPos.z < -0.78f;
    if (!onStairs && insideStairwell)
    {
        // Enter at the lower end to climb, or at the upper end to descend.
        if (cameraPos.z < -3.65f && currentFloor < 2)
        {
            onStairs = true; stairAscending = true; stairLowerFloor = currentFloor;
        }
        else if (cameraPos.z > -1.45f && currentFloor > 0)
        {
            onStairs = true; stairAscending = false; stairLowerFloor = currentFloor - 1;
        }
    }

    if (onStairs)
    {
        float progress = glm::clamp((cameraPos.z + 4.35f) / 3.48f, 0.0f, 1.0f);
        cameraPos.y = stairHeightAt(cameraPos.z) + 1.65f;
        if (stairAscending && progress >= 0.985f)
        {
            currentFloor = stairLowerFloor + 1;
            cameraPos.y = currentFloor * 3.25f + 1.65f;
            onStairs = false;
        }
        else if (!stairAscending && progress <= 0.015f)
        {
            currentFloor = stairLowerFloor;
            cameraPos.y = currentFloor * 3.25f + 1.65f;
            onStairs = false;
        }
    }
    else
    {
        float base = currentFloor * 3.25f + 1.65f;
        cameraPos.y += (base - cameraPos.y) * std::min(1.0f, deltaTime * 10.0f);
    }
}

// ---------------- MAIN ----------------

int main()

{
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        SCR_WIDTH, SCR_HEIGHT, "MODERN LUXURY VILLA - WALKTHROUGH", nullptr, nullptr
    );
    if (!window)
    {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    setupCube();
    shaderProgram = createShaderProgram();

    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    updateCameraVectors();

    std::cout << "\n============================================\n";
    std::cout << "       MODERN LUXURY VILLA WALKTHROUGH\n";
    std::cout << "============================================\n";
    std::cout << "TAB : Toggle exterior orbit / first-person walkthrough\n";
    std::cout << "Orbit: mouse rotates around villa, wheel zooms whole building\n";
    std::cout << "Walk: W/A/S/D move, mouse looks, wheel changes view zoom\n";
    std::cout << "SHIFT   : Sprint | SPACE : Move up\n";
    std::cout << "CTRL    : Move down | ESC : Release cursor, left-click to recapture\n";
    std::cout << "Walk mode starts outside the front entrance; walk in or back out\n";
    std::cout << "1 / 2 / 3 : Ground / First / Second floor\n";
    std::cout << "Stairs: enter at the lower/upper landing and walk along the steps\n";
    std::cout << "Collision : Perimeter, partitions and selected furniture\n";
    std::cout << "Villa : Pool, kitchen details, bathrooms, wardrobes and gaming setup\n";
    std::cout << "============================================\n";

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processMovement(window);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0)
        {
            glfwPollEvents();
            continue;
        }

        glViewport(0, 0, width, height);
        glClearColor(0.42f, 0.60f, 0.72f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::vec3 renderCameraPos = cameraPos;
        glm::vec3 renderTarget = cameraPos + cameraFront;
        float renderFov = cameraFov;
        if (orbitMode)
        {
            // Spherical orbit around the centre of the entire three-storey villa.
            glm::vec3 orbitDirection;
            orbitDirection.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
            orbitDirection.y = sin(glm::radians(pitch));
            orbitDirection.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
            renderCameraPos = orbitTarget - glm::normalize(orbitDirection) * orbitDistance;
            renderTarget = orbitTarget;
            renderFov = 55.0f;
        }
        glm::mat4 view = glm::lookAt(renderCameraPos, renderTarget, cameraUp);
        glm::mat4 projection = glm::perspective(
            glm::radians(renderFov), (float)width / (float)height, 0.1f, 150.0f
        );

        glUseProgram(shaderProgram);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1,
                           GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1,
                           GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(glGetUniformLocation(shaderProgram, "lightPos"), 1,
                     glm::value_ptr(glm::vec3(-8.0f, 15.0f, 8.0f)));
        glUniform3fv(glGetUniformLocation(shaderProgram, "viewPos"), 1,
                     glm::value_ptr(renderCameraPos));

        exterior();
        groundFloor();
        firstFloor();
        secondFloor();
        staircases();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteProgram(shaderProgram);
    glDeleteVertexArrays(1, &cubeVAO);
    glDeleteBuffers(1, &cubeVBO);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
