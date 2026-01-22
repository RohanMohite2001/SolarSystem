#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <iostream>
#include <vector>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "stb_image.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif


// //Vertex Shader for circle
// const char* vertexShaderSource = R"(
// #version 330 core
// layout (location = 0) in vec3 aPos;
//
// uniform vec3 offset;
// uniform float aspect;
// uniform mat4 view;
// uniform mat4 projection;
// uniform mat4 model;
//
// void main(){
//     //vec3 pos = vec3(aPos.x / aspect, aPos.y, aPos.z) + offset;
//     vec3 pos = aPos + offset;
//     gl_Position = projection * view * model * vec4(pos, 1.0);
// }
// )";

//Vertex Shader for sphere
const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoord;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 model;

out vec2 TexCoord;

void main(){
    gl_Position = projection * view * model * vec4(aPos, 1.0);
    TexCoord = aTexCoord;
}
)";

//Fragment Shader
const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
in vec2 TexCoord;

uniform sampler2D textureUniForm;

void main()
{
    //FragColor = vec4(0.2, 0.7, 0.9, 1.0); // nice blue circle
    FragColor = texture(textureUniForm, TexCoord);
}
)";

unsigned int compileShader(GLenum type, const char* source);
void mouse_callback(GLFWwindow* window, double xPos, double yPos);
void scroll_callback(GLFWwindow* window, double xPos, double yPos);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
unsigned int loadTexture(const char* path);

int SCR_WIDTH = 800;
int SCR_HEIGHT = 600;

float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;

float fov = 45.0f;

bool isFirstMove = true;
bool isMouseClick = false;

float aspect = (float)SCR_WIDTH / (float)SCR_HEIGHT;
double G = 1.0;//6.6743f * pow(10.0, -11.0);

//fixed delta time
float accumulator = 0.0f;
const float fixedDeltaTime = 0.01f;

//Camera
// glm::vec3 cameraPos = glm::vec3(0.0f, 0.0f, 3.0f);
// glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
// glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
//
// float yaw = -90.0f;
// float pitch = 0;

glm::vec3 cameraPos = glm::vec3(0.0f, 3.0f, 6.0f); 
glm::vec3 cameraFront = glm::normalize(glm::vec3(0.0f, -0.5f, -1.0f)); 
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

float yaw = -90.0f;
float pitch = -25.0f;

GLFWwindow* startGLFW();
void process_input(GLFWwindow* window, float deltaTime);


class Circle
{
public:
    unsigned int VAO;
    std::vector<float> position;
    std::vector<float> velocity;
    
    float radius;
    float mass;
    int resolution;

    Circle(std::vector<float> position, std::vector<float> velocity, float radius, int resolution, float mass) :
        position(position), velocity(velocity), radius(radius), resolution(resolution), mass(mass)
    
    {
        CreateCircle(position, radius, resolution);
    }

    void update(float deltaTime) {
        //2d circle gravity
        velocity[1] += -9.81f * deltaTime * 0.2f; //gravity
        position[0] += velocity[0] * deltaTime;
        position[1] += velocity[1] * deltaTime;

        // Bounce on Y boundaries (-1 to +1)
        if (position[1] - radius < -1.0f) {
            position[1] = -1.0f + radius;   // keep inside
            velocity[1] *= -0.9f;            // reverse & dampen
        }
        if (position[1] + radius > 1.0f) {
            position[1] = 1.0f - radius;
            velocity[1] *= -0.9f;
        }

        // Bounce on X boundaries (-1 to +1)
        if (position[0] - radius < -1.0f) {
            position[0] = -1.0f + radius;
            velocity[0] *= -0.9f;
        }
        if (position[0] + radius > 1.0f) {
            position[0] = 1.0f - radius;
            velocity[0] *= -0.9f;
        }
    }

    void collisionDetection(Circle& otherCircle) {
        // Vector between circle centers
        float dx = otherCircle.position[0] - position[0];
        float dy = otherCircle.position[1] - position[1];

        float dist = sqrt(dx * dx + dy * dy);
        float minDist = radius + otherCircle.radius;

        if (dist < minDist && dist > 0.0f) {
            // Normalized collision normal
            float nx = dx / dist;
            float ny = dy / dist;

            // Positional correction (80% to reduce jitter)
            float overlap = (minDist - dist) * 0.8f;
            float totalMass = mass + otherCircle.mass;

            position[0] -= overlap * nx * (otherCircle.mass / totalMass);
            position[1] -= overlap * ny * (otherCircle.mass / totalMass);
            otherCircle.position[0] += overlap * nx * (mass / totalMass);
            otherCircle.position[1] += overlap * ny * (mass / totalMass);

            // Relative velocity
            float vx = velocity[0] - otherCircle.velocity[0];
            float vy = velocity[1] - otherCircle.velocity[1];

            float vn = vx * nx + vy * ny;

            // If separating, skip
            if (vn > 0.0f) return;

            // Coefficient of restitution (bounciness)
            float e = 0.9f;

            float invMass1 = 1.0f / mass;
            float invMass2 = 1.0f / otherCircle.mass;

            // Impulse scalar
            float j = -(1.0f + e) * vn / (invMass1 + invMass2);

            // Apply impulse
            velocity[0] -= j * invMass1 * nx;
            velocity[1] -= j * invMass1 * ny;

            otherCircle.velocity[0] += j * invMass2 * nx;
            otherCircle.velocity[1] += j * invMass2 * ny;
        }
    }

    void gravityPull(Circle& other, float deltaTime) {
        if (this == &other) return;

        float dx = other.position[0] - position[0];
        float dy = other.position[1] - position[1];

        float dist = sqrt(dx * dx + dy * dy);

        if (dist < 0.001f) return; // avoid division by zero

        float xn = dx / dist;
        float yn = dy / dist;

        //F = G(m₁m₂)/r²
        float GForce = (G * mass * other.mass) / (dist * dist);

        float acc = GForce / mass;

        float accX = acc * xn;
        float accY = acc * yn;

        velocity[0] += accX * deltaTime;
        velocity[1] += accY * deltaTime;


        /*
        
        Newton’s third law says:
            F1→2=−F2→1
	​        That means the force on this must equal the negative of the force on other.
            thats why we cant do below
        
        other.velocity[0] += accX * deltaTime;
        other.velocity[1] += accY * deltaTime;*/
    }

    void draw(unsigned int program) {
        int offsetLoc = glGetUniformLocation(program, "offset");
        glUniform3f(offsetLoc, position[0], position[1], 0.0f);

        int aspectLoc = glGetUniformLocation(program, "aspect");
        glUniform1f(aspectLoc, aspect);

        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLE_FAN, 0, resolution + 2);
        /*int vertexCount = vertices.size() / 3;
        glDrawArrays(GL_POINTS, 0, vertexCount);*/
    }

private:
    void CreateCircle(std::vector<float> position, float radius, int resolution) {
        std::vector<float> vertices;


        // Circle Logic
        /*vertices.push_back(position[0]);
        vertices.push_back(position[1]);*/

        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);

        for (int i = 0; i <= resolution; i++) {
            float angle = 2.0f * M_PI * i / resolution;

            /*float x = (position[0] + radius * cos(angle)) / aspect;
            float y = position[1] + radius * sin(angle);*/

            float x = (radius * cos(angle));
            float y = radius * sin(angle);
            float z = 0.0f;

            vertices.push_back(x);
            vertices.push_back(y);
            vertices.push_back(z);
        }

        unsigned int VBO;

        glGenBuffers(1, &VBO);
        glGenVertexArrays(1, &VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBindVertexArray(VAO);

        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        //unbind optional
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }
};

class Sphere
{
public:
    const char* name;
    unsigned int VAO, textureId;
    glm::vec3 position;
    glm::vec3 velocity;
    float radius;
    float mass;
    int sectorCount;
    int stackCount;
    unsigned indexCount;
    
    Sphere(const char *name, glm::vec3 pos, glm::vec3 velocity, float r, float m, const char* path) : name(name), position(pos), velocity(velocity), radius(r), mass(m), sectorCount(36), stackCount(18)
    {
        textureId = loadTexture(path);
        CreateSphere();
    }
    
    void draw(unsigned int program)
    {
        //Texture logic
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textureId);
        glUniform1i(glGetUniformLocation(program, "textureUniForm"), 0);
        
        
        
        int modelLoc = glGetUniformLocation(program, "model");
        glm::mat4 model = glm::mat4(1.0f);
        
        model = glm::translate(model, position);
        
        model = glm::rotate(model, (float)glfwGetTime() * 0.5f, glm::vec3(0.0f, 1.0f, 0.0f));
        
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
    }
    
    void update(float deltaTime)
    {
        position += velocity * deltaTime;
        std::cout << name << " : (" 
                  << position.x << ", " 
                  << position.y << ", " 
                  << position.z << ")" << std::endl;
    }
    
    void applyGravity(const Sphere& other, float deltaTime)
    {
        glm::vec3 direction = other.position - position;
        float distance = glm::length(direction);
        
        if (distance < 0.25f)
        {
            std::cout<< "Distance is too short.. Distance : " << distance << std::endl;
            return;
        }
        
        float forceMagnitude = (G * mass * other.mass) / (distance * distance);; // Newtons gravity force formula
        glm::vec3 force = glm::normalize(direction) * forceMagnitude;
        
        glm::vec3 acceleration = force / mass; // F = m.a
        
        velocity += acceleration * deltaTime;
    }
    
private:
    void CreateSphere()
    {
        std::vector<float> vertices;
        std::vector<unsigned int> indices;
        
        float x, y, z, xy;
        
        float sectorStep = 2 * M_PI / sectorCount;
        float stackStep = M_PI / stackCount;
        float sectorAngle, stackAngle;
        
        for (int i = 0; i <= stackCount; i++)
        {
            stackAngle = M_PI / 2 - i * stackStep;
            xy = radius * cosf(stackAngle);
            z = radius * sinf(stackAngle);
            
            for (int j = 0; j <= sectorCount; j++)
            {
                sectorAngle = j * sectorStep;
                x = xy * cosf(sectorAngle);
                y = xy * sinf(sectorAngle);
                
                vertices.push_back(x);
                vertices.push_back(y);
                vertices.push_back(z);
                
                
                //UV co cordinates for texture
                float u = (float)j / sectorCount;
                float v = (float)i / stackCount;
                
                vertices.push_back(u);
                vertices.push_back(v);
            }
        }

        for (int i = 0; i < stackCount; ++i)
        {
            int k1 = i * (sectorCount + 1);
            int k2 = k1 + sectorCount + 1;
            
            for (int j = 0; j < sectorCount; ++j, ++k1, ++k2)
            {
                // My test
                // indices.push_back(k1);
                // indices.push_back(k2);
                // indices.push_back(k1 + 1);
                
                if (i != 0){
                    indices.push_back(k1);
                    indices.push_back(k2);
                    indices.push_back(k1 + 1);
                }
                
                if (i != stackCount - 1)
                {
                    indices.push_back(k1 + 1);
                    indices.push_back(k2);
                    indices.push_back(k2 + 1);
                }
            }
        }
        
        indexCount = indices.size();
        
        unsigned int VBO, EBO;
        
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);
        glGenVertexArrays(1, &VAO);
        
        glBindVertexArray(VAO);
        
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
        
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
};

int main()
{
    GLFWwindow* window = startGLFW();
    glEnable(GL_DEPTH_TEST);

    unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    

    // std::vector<Circle> circles;
    // circles.emplace_back(std::vector<float>{ 0.3f, 0.0f }, std::vector<float>{ 0.0f, 0.4f }, 0.2f, 50, 5.0f);
    //circles.emplace_back(std::vector<float>{-0.3f, 0.0f }, std::vector<float>{ 0.0f, -0.4f }, 0.08f, 50, 5.0f);

    
    //// Middle (heavy)
    //circles.emplace_back(
    //    std::vector<float>{0.0f, 0.0f},    // center
    //    std::vector<float>{0.0f, 0.0f},    // no initial velocity
    //    0.1f,                              // radius
    //    50,                                // resolution
    //    100.0f                              // heavy mass
    //);

    //// Four corners (lighter)
    //float r = 0.9f;      // distance from center
    //float m = 1.0f;      // small mass
    //float radius = 0.05f;
    //int res = 50;

    //// top-right
    //circles.emplace_back(
    //    std::vector<float>{ r, r },
    //    std::vector<float>{0.0f, 0.0f},
    //    radius, res, m
    //);

    //// top-left
    //circles.emplace_back(
    //    std::vector<float>{ -r, r },
    //    std::vector<float>{0.0f, 0.0f},
    //    radius, res, m
    //);

    //// bottom-left
    //circles.emplace_back(
    //    std::vector<float>{ -r, -r },
    //    std::vector<float>{0.0f, 0.0f},
    //    radius, res, m
    //);

    //// bottom-right
    //circles.emplace_back(
    //    std::vector<float>{ r, -r },
    //    std::vector<float>{0.0f, 0.0f},
    //    radius, res, m
    //);
    
    
    // Spheres
    std::vector<Sphere> solarSystem;
    
    // Sun - Fixed at center
    solarSystem.emplace_back("Sun", glm::vec3(0.0f), glm::vec3(0.0f), 0.2f, 100.0f, "Textures/Sun.jpg");
    
    // Mercury
    solarSystem.emplace_back("Mercury", glm::vec3(0.4f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 15.8f), 0.02f, 0.05f, "Textures/Mercury.jpg");
    
    // Venus
    solarSystem.emplace_back("Venus", glm::vec3(0.7f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 11.9f), 0.04f, 0.1f, "Textures/Venus.jpg");
    
    // Earth
    solarSystem.emplace_back("Earth", glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 10.0f), 0.05f, 0.1f, "Textures/Earth.jpg");
    
    // Mars
    solarSystem.emplace_back("Mars", glm::vec3(1.5f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 8.1f), 0.03f, 0.08f, "Textures/Mars.jpg");
    
    // Jupiter
    solarSystem.emplace_back("Jupiter", glm::vec3(3.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 5.7f), 0.12f, 1.0f, "Textures/Jupiter.jpg");

    // Saturn
    solarSystem.emplace_back("Saturn", glm::vec3(4.5f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 4.7f), 0.10f, 0.8f, "Textures/Saturn.jpg");
    
    // Uranus
    solarSystem.emplace_back("Uranus", glm::vec3(7.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 3.8f), 0.07f, 0.6f, "Textures/Uranus.jpg");
    
    // Neptune
    solarSystem.emplace_back("Neptune", glm::vec3(9.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 3.3f), 0.07f, 0.6f, "Textures/Neptune.jpg");

    float lastFrame = 0;

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    while (!glfwWindowShouldClose(window))
    {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        float currentTime = glfwGetTime();
        float deltaTime = currentTime - lastFrame;
        deltaTime = glm::min(deltaTime, 0.016f); // min 60 fps cap
        lastFrame = currentTime;

        process_input(window, deltaTime);
        
        glUseProgram(program);
        
        /*for (size_t i = 0; i < circles.size(); i++)
        {
            for (size_t j = i + 1; j < circles.size(); j++) {
                circles[i].collisionDetection(circles[j]);
                circles[i].gravityPull(circles[j], deltaTime);
                circles[j].gravityPull(circles[i], deltaTime);
            }
        }

        for (auto& circle : circles) {
            circle.update(deltaTime);
        }*/
        
        //Sphere
         // for (size_t i = 0; i < solarSystem.size(); i++)
         // {
         //     //if (i == 0) continue; // The Sun stays fixed at (0,0,0)
         //     
         //     for (size_t j = 1; j < solarSystem.size(); j++) // skipping the sun , not pulling the sun towards others
         //     {
         //         if (i != j) solarSystem[i].applyGravity(solarSystem[j], deltaTime);
         //     }
         // }


        deltaTime = std::min(deltaTime, 0.25f);
        accumulator += deltaTime;
        
        float timeSpeed = 0.1f; // The planets moving fast , for better visual doing this
        
        while (accumulator >= fixedDeltaTime){
                float scaleDt = fixedDeltaTime * timeSpeed;
            
                for (size_t i = 1; i < solarSystem.size(); i++)
                {
                    solarSystem[i].applyGravity(solarSystem[0], scaleDt);
                }
                
                 for (auto& s : solarSystem)
                 {
                     s.update(scaleDt);
                 }
                 
                 accumulator -= fixedDeltaTime;
         }

        //camera
        const float radius = 3.0f;
        float camX = sin(glfwGetTime()) * radius;
        float camZ = cos(glfwGetTime()) * radius;
        glm::mat4 view = glm::mat4(1.0f);
        //view = glm::lookAt(glm::vec3(camX, 0.0, camZ), glm::vec3(0.0, 0.0, 0.0), glm::vec3(0.0, 1.0, 0.0));
        view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);

        int viewLoc = glGetUniformLocation(program, "view");
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

        glm::mat4 projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);
        int projectionLoc = glGetUniformLocation(program, "projection");
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
       

        // for (auto& circle : circles) {
        //     circle.draw(program);
        // }
        
        for (auto& sphere : solarSystem)
        {
            sphere.draw(program);
        }
        
        glBindVertexArray(0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }


    glDeleteProgram(program);

    glfwTerminate();

    return 0;
}

GLFWwindow* startGLFW() {
    if (!glfwInit()) {
        std::cout << "failed to initialize glfw, panic!" << std::endl;
        return nullptr;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "My Solar System", NULL, NULL);

    if (!window) {
        std::cout << "Failed to create window" << std::endl;
        glfwTerminate();
        return nullptr;
    }

    glfwMakeContextCurrent(window); 

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialze glad!" << std::endl;
        return nullptr;
    }

    return window;
}


unsigned int compileShader(GLenum type, const char* source) {
    unsigned int shader;
    shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    int success;
    char infoLog[512];

    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cout << "Failed to create shader - " << infoLog << std::endl;
    }

    return shader;
}

void process_input(GLFWwindow* window, float deltaTime) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE)) {
        glfwSetWindowShouldClose(window, true);
    }

    const float cameraSpeed = 2.5f * deltaTime;

    if (glfwGetKey(window, GLFW_KEY_W)) {
        cameraPos += cameraFront * cameraSpeed;
    }
    if (glfwGetKey(window, GLFW_KEY_S)) {
        cameraPos -= cameraFront * cameraSpeed;
    }
    if (glfwGetKey(window, GLFW_KEY_A)) {
        cameraPos -= glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
    }
    if (glfwGetKey(window, GLFW_KEY_D)) {
        cameraPos += glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
    }
}


void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            isMouseClick = true;
        }
        else if (action == GLFW_RELEASE) {
            isMouseClick = false;
        }
    }
}

void mouse_callback(GLFWwindow* window, double xPos, double yPos) {

    if (!isMouseClick) {
        isFirstMove = true;
        return;
    }

    if (isFirstMove) {
        lastX = xPos;
        lastY = yPos;
        isFirstMove = false;
    }

    float xOffset = lastX - xPos;
    float yOffset = yPos - lastY;

    lastX = xPos;
    lastY = yPos;

    float sensitivity = 0.1f;
    xOffset *= sensitivity;
    yOffset *= sensitivity;

    yaw += xOffset;
    pitch += yOffset;

    /*if (pitch > 89.0f) {
        pitch = 89.0f;
    }
    if (pitch < -89.0f) {
        pitch = -89.0f;
    }*/

    glm::vec3 direction;

    direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.y = sin(glm::radians(pitch));

    cameraFront = glm::normalize(direction);
}

void scroll_callback(GLFWwindow* window, double xPos, double yPos) {
    fov -= (float)yPos;

    if (fov < 1.0f) {
        fov = 1.0f;
    }

    if (fov > 45.0f) {
        fov = 45.0f;
    }
}

unsigned int loadTexture(const char* path)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    int width, height, nrChannels;  
    // stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path, &width, &height, &nrChannels, 0);
    
    if (data)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else
    {
        std::cout << "Failed to load texture" << std::endl;
        std::cout << "Reason : " << stbi_failure_reason() << std::endl; 
    }
    
    stbi_image_free(data);
    
    return textureID;
}