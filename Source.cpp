#include <iostream>
#include <vector>
#include <cmath>
#include <GL/glew.h>
#include <stb_image.h>
#include <SFML/Window.hpp>
#include <windows.h>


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

    GLuint VAO = 0, VBO = 0, EBO = 0;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    CheckGlError("glGenVertexArrays / glGenBuffers");

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, VERTEX_STRIDE, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, VERTEX_STRIDE, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    CheckGlError("setup vertex attributes");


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


        glBindVertexArray(0);
        glUseProgram(0);

        window.display();
    }

    glDeleteBuffers(1, &VBO);
    if (EBO) glDeleteBuffers(1, &EBO);
    glDeleteVertexArrays(1, &VAO);
    glDeleteProgram(shaderProgram);
    CheckGlError("cleanup");

    return 0;
}