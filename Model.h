#pragma once

#include <string>
#include <GL/glew.h>

// Модель: VAO + VBO + текстура. Данные загружаются один раз.
class Model
{
public:
    Model();
    ~Model();

    // Загружает геометрию из OBJ и текстуру из изображения
    bool Load(const std::string& objPath, const std::string& texturePath);

    // Отрисовать модель с заданной матрицей модели
    void Draw(GLuint shaderProgram, const float* modelMatrix) const;

    unsigned int GetVertexCount() const { return m_vertexCount; }

private:
    GLuint m_vao = 0;
    GLuint m_vbo = 0;
    GLuint m_texture = 0;
    unsigned int m_vertexCount = 0;
    bool m_loaded = false;
};