#include <iostream>
#include <vector>
#include <cmath>
#include <array>
#include <GL/glew.h>
#include <stb_image.h>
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

const int VERTEX_STRIDE = 5 * sizeof(float); // 3 pos + 2 texcoord

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    sf::ContextSettings settings;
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
    GLuint shaderProgram = CreateShaderProgram(vertexShader, fragmentShader);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    CheckGlError("shader program creation");

    glEnable(GL_DEPTH_TEST);

    GLint u_modelLoc = glGetUniformLocation(shaderProgram, "u_model");
    GLint u_viewLoc = glGetUniformLocation(shaderProgram, "u_view");
    GLint u_projLoc = glGetUniformLocation(shaderProgram, "u_projection");
    GLint u_texLoc = glGetUniformLocation(shaderProgram, "u_texture");
    GLint u_useTexLoc = glGetUniformLocation(shaderProgram, "u_useTexture");

    Model model;
    if (!model.Load("assets/psx r32.obj", "assets/r32_pixel_art_texture.png"))
    {
        std::cerr << "Не удалось загрузить модель. Выход." << std::endl;
        return -1;
    }
    /*if (!model.Load("assets/motocompo.obj", "assets/motocompo.png"))
    {
        std::cerr << "Не удалось загрузить модель. Выход." << std::endl;
        return -1;
    }*/

    Mat4 projection = Mat4Perspective(45.0f * 3.14159265f / 180.0f, 800.0f / 600.0f, 0.1f, 100.0f);

    float eye[3] = { 0.0f, 1.0f, 3.0f };
    float center[3] = { 0.0f, 0.0f, 0.0f };
    float up[3] = { 0.0f, 1.0f, 0.0f };
    Mat4 view = Mat4LookAt(eye, center, up);

    struct Instance
    {
        float pos[3];
        float scale;
        float rotateY;
    };

    std::vector<Instance> instances = {
        {{ 0.0f,  0.0f,  0.0f }, 0.1f,  0.0f},
        {{ 1.5f,  0.0f, -1.0f }, 0.1f,  0.5f},
        {{-1.5f,  0.2f, -1.5f }, 0.1f,  1.0f},
        {{ 2.0f, -0.2f,  0.5f }, 0.1f,  1.5f},
        {{-2.2f, -0.1f,  1.2f }, 0.1f, -0.8f},
        {{ 0.5f, -0.3f, -2.2f }, 0.1f,  2.0f}
    };

    bool running = true;
    while (running)
    {
        while (auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                running = false;
            if (event->is<sf::Event::KeyPressed>())
            {
                auto key = event->getIf<sf::Event::KeyPressed>();
                if (key && key->code == sf::Keyboard::Key::Escape)
                    running = false;
            }
        }

        glClearColor(0.05f, 0.05f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        CheckGlError("glClear");

        glUseProgram(shaderProgram);

        if (u_viewLoc != -1)   glUniformMatrix4fv(u_viewLoc, 1, GL_FALSE, view.data());
        if (u_projLoc != -1)   glUniformMatrix4fv(u_projLoc, 1, GL_FALSE, projection.data());

        for (size_t i = 0; i < instances.size(); ++i)
        {
            Mat4 modelMat = Mat4Identity();
            modelMat = Mat4Multiply(modelMat, Mat4Translate(instances[i].pos[0], instances[i].pos[1], instances[i].pos[2]));
            modelMat = Mat4Multiply(modelMat, Mat4RotateY(instances[i].rotateY));
            modelMat = Mat4Multiply(modelMat, Mat4Scale(instances[i].scale, instances[i].scale, instances[i].scale));

            model.Draw(shaderProgram, modelMat.data());
        }

        glBindVertexArray(0);
        glUseProgram(0);

        window.display();
    }

    glDeleteProgram(shaderProgram);
    CheckGlError("cleanup");

    return 0;
}