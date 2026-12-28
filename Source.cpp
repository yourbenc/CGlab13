#include <iostream>
#include <vector>
#include <cmath>
#include <array>
#include <algorithm>
#include <filesystem>
#include <GL/glew.h>
#include <SFML/System/Clock.hpp>
#include <SFML/Window.hpp>
#include <windows.h>

#include "Model.h"

using Mat4 = std::array<float, 16>;

static Mat4 Mat4Identity()
{
    Mat4 m{};
    m[0] = 1.0f; m[5] = 1.0f; m[10] = 1.0f; m[15] = 1.0f;
    return m;
}

static Mat4 Mat4Multiply(const Mat4& a, const Mat4& b)
{
    Mat4 r{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
        {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += a[k * 4 + row] * b[col * 4 + k];
            r[col * 4 + row] = sum;
        }
    return r;
}

static Mat4 Mat4Translate(float x, float y, float z)
{
    Mat4 m = Mat4Identity();
    m[12] = x; m[13] = y; m[14] = z;
    return m;
}

static Mat4 Mat4Scale(float x, float y, float z)
{
    Mat4 m = Mat4Identity();
    m[0] = x; m[5] = y; m[10] = z;
    return m;
}

static Mat4 Mat4RotateX(float angleRad)
{
    Mat4 m = Mat4Identity();
    float c = std::cos(angleRad);
    float s = std::sin(angleRad);
    m[5] = c; m[6] = -s;
    m[9] = s; m[10] = c;
    return m;
}

static Mat4 Mat4RotateY(float angleRad)
{
    Mat4 m = Mat4Identity();
    float c = std::cos(angleRad);
    float s = std::sin(angleRad);
    m[0] = c; m[2] = s;
    m[8] = -s; m[10] = c;
    return m;
}

static Mat4 Mat4Perspective(float fovRad, float aspect, float nearZ, float farZ)
{
    Mat4 m{};
    float f = 1.0f / std::tan(fovRad * 0.5f);
    m[0] = f / aspect;
    m[5] = f;
    m[10] = (farZ + nearZ) / (nearZ - farZ);
    m[11] = -1.0f;
    m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
    return m;
}

static Mat4 Mat4LookAt(const float eye[3], const float center[3], const float up[3])
{
    float f[3] = { center[0] - eye[0], center[1] - eye[1], center[2] - eye[2] };
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (fl > 0.0f) { f[0] /= fl; f[1] /= fl; f[2] /= fl; }

    float s[3] = {
        f[1] * up[2] - f[2] * up[1],
        f[2] * up[0] - f[0] * up[2],
        f[0] * up[1] - f[1] * up[0]
    };
    float sl = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (sl > 0.0f) { s[0] /= sl; s[1] /= sl; s[2] /= sl; }

    float u[3] = {
        s[1] * f[2] - s[2] * f[1],
        s[2] * f[0] - s[0] * f[2],
        s[0] * f[1] - s[1] * f[0]
    };

    Mat4 m = Mat4Identity();
    m[0] = s[0]; m[4] = s[1]; m[8] = s[2]; m[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    m[1] = u[0]; m[5] = u[1]; m[9] = u[2]; m[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    m[2] = -f[0]; m[6] = -f[1]; m[10] = -f[2]; m[14] = (f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2]);
    return m;
}


void CheckGlError(const char* operation)
{
    GLenum err = glGetError();
    while (err != GL_NO_ERROR)
    {
        std::cerr << "[OpenGL Error]  " << operation
            << ": 0x" << std::hex << err << std::dec << std::endl;
        err = glGetError();
    }
}

void ShaderLog(unsigned int shader)
{
    int infologLen = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &infologLen);
    if (infologLen > 1)
    {
        std::vector<char> infoLog(infologLen);
        int charsWritten = 0;
        glGetShaderInfoLog(shader, infologLen, &charsWritten, infoLog.data());
        std::cerr << "[Shader]: " << infoLog.data() << std::endl;
    }
}

void ProgramLog(unsigned int program)
{
    int infologLen = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infologLen);
    if (infologLen > 1)
    {
        std::vector<char> infoLog(infologLen);
        int charsWritten = 0;
        glGetProgramInfoLog(program, infologLen, &charsWritten, infoLog.data());
        std::cerr << "[Program]: " << infoLog.data() << std::endl;
    }
}

GLuint CompileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        ShaderLog(shader);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint CreateShaderProgram(GLuint vert, GLuint frag)
{
    GLuint program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);

    GLint success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        ProgramLog(program);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}


const char* vertexShaderSource = R"glsl(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aTexCoord;

out vec2 vTexCoord;

uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_projection;

void main()
{
    vTexCoord = aTexCoord;
    gl_Position = u_projection * u_view * u_model * vec4(aPos, 1.0);
}
)glsl";

const char* fragmentShaderSource = R"glsl(
#version 330 core
in vec2 vTexCoord;
out vec4 FragColor;

uniform sampler2D u_texture;
uniform int u_useTexture;

void main()
{
    if (u_useTexture == 1)
        FragColor = texture(u_texture, vTexCoord);
    else
        FragColor = vec4(0.8, 0.8, 0.8, 1.0);
}
)glsl";

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    settings.attributeFlags = sf::ContextSettings::Core;

    sf::Window window(sf::VideoMode({ 800, 600 }, 32), "Solar System",
        sf::State::Windowed, settings);

    window.setVerticalSyncEnabled(true);
    CheckGlError("SFML window creation");

    glewExperimental = GL_TRUE;
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK)
    {
        std::cerr << "GLEW Error: "
            << glewGetErrorString(glewErr) << std::endl;
        return -1;
    }
    CheckGlError("glewInit");

    GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vertexShaderSource);
    GLuint fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    GLuint shaderProgram = vertexShader && fragmentShader
        ? CreateShaderProgram(vertexShader, fragmentShader) : 0;

    if (vertexShader) glDeleteShader(vertexShader);
    if (fragmentShader) glDeleteShader(fragmentShader);
    CheckGlError("shader program creation");
    if (!shaderProgram)
        return -1;

    glEnable(GL_DEPTH_TEST);

    GLint u_viewLoc = glGetUniformLocation(shaderProgram, "u_view");
    GLint u_projLoc = glGetUniformLocation(shaderProgram, "u_projection");

    struct SceneModel
    {
        const char* objPath;
        const char* texturePath;
        float center[3];
        float scale;
        Model model;
    };

    SceneModel models[] = {
        { "assets/keytruck.obj", "assets/keytruck.png", { 0.0f, 0.0f, 0.0f }, 1.0f, {} },
        { "assets/moon.obj", "assets/moon.png", { 0.0f, 0.0f, 0.0f }, 1.725f, {} },
        { "assets/motocompo.obj", "assets/motocompo.png", { 0.0f, 0.0f, 0.0f }, 0.1f, {} },
        { "assets/psx r32.obj", "assets/r32_pixel_art_texture.png", { 0.0f, 0.1942f, 0.4346f }, 1.0f, {} }
    };

    for (SceneModel& sceneModel : models)
    {
        if (!std::filesystem::exists(sceneModel.texturePath) ||
            !sceneModel.model.Load(sceneModel.objPath, sceneModel.texturePath))
        {
            std::cerr << "Проверьте файлы " << sceneModel.objPath
                << " и " << sceneModel.texturePath << std::endl;
            glDeleteProgram(shaderProgram);
            return -1;
        }
    }

    constexpr float pi = 3.14159265f;
    constexpr float moveSpeed = 2.5f;
    constexpr float turnSpeed = 1.3f;
    float eye[3] = { 0.0f, 5.0f, 9.0f };
    const float up[3] = { 0.0f, 1.0f, 0.0f };
    float yaw = 0.0f;
    float pitch = -std::atan2(eye[1], eye[2]);
    auto windowSize = window.getSize();

    struct Instance
    {
        const SceneModel& sceneModel;
        float orbitRadius;
        float orbitPhase;
        float orbitSpeed;
        float scale;
        float spinSpeed;
    };

    const Instance instances[] = {
        { models[1], 0.00f, 0.0f, 0.00f, 0.26f, 0.50f },

        { models[0], 2.5f, 0.0f, 1.20f, 0.15f, 1.00f },

        { models[2], 4.0f, 1.5f, 0.90f, 0.12f, 1.50f },

        { models[3], 5.5f, 3.0f, 0.70f, 0.10f, 1.20f },
        { models[3], 7.0f, 4.5f, 0.55f, 0.08f, 1.60f },
        { models[3], 8.5f, 6.0f, 0.45f, 0.06f, 2.00f }
    };

    sf::Clock frameClock;
    float time = 0.0f;
    bool running = true;
    while (running)
    {
        while (auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                running = false;
            if (const auto* resized = event->getIf<sf::Event::Resized>())
                windowSize = resized->size;
            if (event->is<sf::Event::KeyPressed>())
            {
                auto key = event->getIf<sf::Event::KeyPressed>();
                if (key && key->code == sf::Keyboard::Key::Escape)
                    running = false;
            }
        }
        if (!running)
            break;

        const float deltaTime = std::clamp(frameClock.restart().asSeconds(), 0.0f, 0.1f);
        time += deltaTime;
        if (windowSize.x == 0 || windowSize.y == 0)
            continue;

        using Key = sf::Keyboard::Scancode;
        const bool focused = window.hasFocus();
        if (focused)
        {
            if (sf::Keyboard::isKeyPressed(Key::Left))  yaw -= turnSpeed * deltaTime;
            if (sf::Keyboard::isKeyPressed(Key::Right)) yaw += turnSpeed * deltaTime;
            if (sf::Keyboard::isKeyPressed(Key::Up))    pitch += turnSpeed * deltaTime;
            if (sf::Keyboard::isKeyPressed(Key::Down))  pitch -= turnSpeed * deltaTime;
            pitch = std::clamp(pitch, -1.55f, 1.55f);
        }

        const float forward[3] = {
            std::cos(pitch) * std::sin(yaw),
            std::sin(pitch),
            -std::cos(pitch) * std::cos(yaw)
        };
        if (focused)
        {
            float distance = 0.0f;
            if (sf::Keyboard::isKeyPressed(Key::W)) distance += moveSpeed * deltaTime;
            if (sf::Keyboard::isKeyPressed(Key::S)) distance -= moveSpeed * deltaTime;
            for (int axis = 0; axis < 3; ++axis)
                eye[axis] += forward[axis] * distance;

            if (sf::Keyboard::isKeyPressed(Key::E)) eye[1] += moveSpeed * deltaTime;
            if (sf::Keyboard::isKeyPressed(Key::Q)) eye[1] -= moveSpeed * deltaTime;
        }

        const float center[3] = { eye[0] + forward[0], eye[1] + forward[1], eye[2] + forward[2] };
        Mat4 view = Mat4LookAt(eye, center, up);
        const float aspect = static_cast<float>(windowSize.x) / static_cast<float>(windowSize.y);
        Mat4 projection = Mat4Perspective(45.0f * pi / 180.0f, aspect, 0.1f, 100.0f);
        glViewport(0, 0, windowSize.x, windowSize.y);

        glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        CheckGlError("glClear");

        glUseProgram(shaderProgram);

        if (u_viewLoc != -1)   glUniformMatrix4fv(u_viewLoc, 1, GL_FALSE, view.data());
        if (u_projLoc != -1)   glUniformMatrix4fv(u_projLoc, 1, GL_FALSE, projection.data());

        for (const Instance& instance : instances)
        {
            const SceneModel& sceneModel = instance.sceneModel;
            const float angle = instance.orbitPhase + instance.orbitSpeed * time;
            const float x = instance.orbitRadius * std::cos(angle);
            const float z = instance.orbitRadius * std::sin(angle);
            const float scale = instance.scale * sceneModel.scale;

            // Сначала переносим центр модели в начало координат, затем масштабируем и вращаем.
            Mat4 modelMat = Mat4Translate(x, 0.0f, z);
            modelMat = Mat4Multiply(modelMat, Mat4RotateY(instance.spinSpeed * time));
            modelMat = Mat4Multiply(modelMat, Mat4Scale(scale, scale, scale));
            modelMat = Mat4Multiply(modelMat,
                Mat4Translate(-sceneModel.center[0], -sceneModel.center[1], -sceneModel.center[2]));

            sceneModel.model.Draw(shaderProgram, modelMat.data());
        }

        glBindVertexArray(0);
        glUseProgram(0);

        window.display();
    }

    glDeleteProgram(shaderProgram);
    CheckGlError("cleanup");

    return 0;
}
