#pragma once

#include <string>
#include <vector>
#include <GL/glew.h>

// Результат загрузки OBJ: интривиленный массив вершин
// Формат каждой вершины: [x, y, z, u, v] (5 float)
struct LoadedModel
{
    std::vector<float> vertices;   // x, y, z, u, v, x, y, z, u, v, ...
    unsigned int vertexCount = 0;  // количество вершин (не индексов!)
};

// Загружает OBJ-файл. Поддерживает v, vt, f (квады триангулируются).
// Индексы OBJ (1-based) переводятся в 0-based. Развернутые вершины (без EBO).
LoadedModel LoadOBJ(const std::string& filepath);