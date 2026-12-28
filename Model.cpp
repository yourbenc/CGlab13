#define STB_IMAGE_IMPLEMENTATION
#include "Model.h"
#include "ModelLoader.h"
#include <iostream>
#include <stb_image.h>


static GLuint LoadTexture(const std::string& filepath)
{

    stbi_set_flip_vertically_on_load(true); // в OpenGL Y направлен вверх

    int width, height, channels;
    unsigned char* data = stbi_load(filepath.c_str(), &width, &height, &channels, 4);
    if (!data)
    {
        std::cerr << "Не удалось загрузить текстуру: " << filepath << std::endl;
        return 0;
    }

    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); // вот это уточнить
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(data);
    glBindTexture(GL_TEXTURE_2D, 0);

    std::cout << "Загружена: " << filepath << " (" << width << "x" << height << ")" << std::endl;
    return textureID;
}

Model::Model() = default;

Model::~Model()
{
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_texture) glDeleteTextures(1, &m_texture);
}

bool Model::Load(const std::string& objPath, const std::string& texturePath)
{
    LoadedModel loaded = LoadOBJ(objPath);
    if (loaded.vertexCount == 0)
    {
        std::cerr << "Не удалось загрузить геометрию из: " << objPath << std::endl;
        return false;
    }

    m_texture = LoadTexture(texturePath);
    if (m_texture == 0)
    {
        std::cerr << "Не удалось загрузить текстуру: " << texturePath << std::endl;
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 loaded.vertices.size() * sizeof(float),
                 loaded.vertices.data(),
                 GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    m_vertexCount = loaded.vertexCount;
    m_loaded = true;

    std::cout << "Готова к отрисовке: " << m_vertexCount << " вершин" << std::endl;
    return true;
}

void Model::Draw(GLuint shaderProgram, const float* modelMatrix) const
{
    if (!m_loaded) return;

    glUseProgram(shaderProgram);

    GLint u_model = glGetUniformLocation(shaderProgram, "u_model");
    if (u_model != -1)
        glUniformMatrix4fv(u_model, 1, GL_FALSE, modelMatrix);

    GLint u_useTex = glGetUniformLocation(shaderProgram, "u_useTexture");
    if (u_useTex != -1)
    {
        if (m_texture != 0)
        {
            glUniform1i(u_useTex, 1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_texture);
            GLint u_tex = glGetUniformLocation(shaderProgram, "u_texture");
            if (u_tex != -1) glUniform1i(u_tex, 0);
        }
        else
        {
            glUniform1i(u_useTex, 0);
        }
    }

    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_vertexCount));
    glBindVertexArray(0);
}