#include "ModelLoader.h"
#include <fstream>
#include <sstream>
#include <iostream>


struct ObjVertex
{
    float x, y, z;
};

struct ObjTexCoord
{
    float u, v;
};

struct FaceVertexRef
{
    int posIndex;   // индекс позиции (0-based)
    int texIndex;   // индекс текстурной координаты (0-based)
};

static std::vector<std::string> SplitLine(const std::string& line)
{
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string token;
    while (iss >> token)
        tokens.push_back(token);
    return tokens;
}

static int ParseIndex(const std::string& token, int baseCount)
{

    size_t slash = token.find('/');
    if (slash == std::string::npos)
    {
        int idx = std::stoi(token);
        if (idx < 0) idx = baseCount + idx + 1;
        return idx - 1; 
    }

    std::string posStr = token.substr(0, slash);
    int posIdx = std::stoi(posStr);
    if (posIdx < 0) posIdx = baseCount + posIdx + 1;
    return posIdx - 1;
}

LoadedModel LoadOBJ(const std::string& filepath)
{
    LoadedModel result;

    std::vector<ObjVertex> positions;
    std::vector<ObjTexCoord> texCoords;
    std::vector<std::vector<FaceVertexRef>> faces;

    std::ifstream file(filepath);
    if (!file.is_open())
    {
        std::cerr << "[OBJ Loader] Не удалось открыть файл: " << filepath << std::endl;
        return result;
    }

    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty()) continue;
        if (line[0] == '#') continue;

        auto tokens = SplitLine(line);
        if (tokens.empty()) continue;

        if (tokens[0] == "v" && tokens.size() >= 4)
        {
            ObjVertex v;
            v.x = std::stof(tokens[1]);
            v.y = std::stof(tokens[2]);
            v.z = std::stof(tokens[3]);
            positions.push_back(v);
        }
        else if (tokens[0] == "vt" && tokens.size() >= 3)
        {
            ObjTexCoord t;
            t.u = std::stof(tokens[1]);
            t.v = std::stof(tokens[2]);
            texCoords.push_back(t);
        }
        else if (tokens[0] == "f" && tokens.size() >= 4)
        {
            std::vector<FaceVertexRef> face;
            for (size_t i = 1; i < tokens.size(); ++i)
            {
                FaceVertexRef ref;
                ref.posIndex = ParseIndex(tokens[i], static_cast<int>(positions.size()));
                ref.texIndex = 0;
                face.push_back(ref);
            }


            for (size_t i = 1; i < tokens.size(); ++i)
            {
                const std::string& tok = tokens[i];
                size_t firstSlash = tok.find('/');
                if (firstSlash != std::string::npos)
                {
                    size_t secondSlash = tok.find('/', firstSlash + 1);
                    std::string vtStr;
                    if (secondSlash != std::string::npos)
                        vtStr = tok.substr(firstSlash + 1, secondSlash - firstSlash - 1);
                    else
                        vtStr = tok.substr(firstSlash + 1);

                    if (!vtStr.empty())
                    {
                        int vtIdx = std::stoi(vtStr);
                        if (vtIdx < 0) vtIdx = static_cast<int>(texCoords.size()) + vtIdx + 1;
                        face[i - 1].texIndex = vtIdx - 1;
                    }
                }
            }

            faces.push_back(face);
        }
    }
    file.close();

    for (const auto& face : faces)
    {
        if (face.size() < 3) continue;

        for (size_t i = 1; i + 1 < face.size(); ++i)
        {
            const FaceVertexRef& v0 = face[0];
            const FaceVertexRef& v1 = face[i];
            const FaceVertexRef& v2 = face[i + 1];

            auto AddVertex = [&](const FaceVertexRef& ref)
            {
                if (ref.posIndex < 0 || ref.posIndex >= static_cast<int>(positions.size()))
                    return;
                const ObjVertex& p = positions[ref.posIndex];

                float u = 0.0f, v = 0.0f;
                if (ref.texIndex >= 0 && ref.texIndex < static_cast<int>(texCoords.size()))
                {
                    u = texCoords[ref.texIndex].u;
                    v = texCoords[ref.texIndex].v;
                }

                result.vertices.push_back(p.x);
                result.vertices.push_back(p.y);
                result.vertices.push_back(p.z);
                result.vertices.push_back(u);
                result.vertices.push_back(v);
            };

            AddVertex(v0);
            AddVertex(v1);
            AddVertex(v2);
        }
    }

    result.vertexCount = static_cast<unsigned int>(result.vertices.size() / 5);

    std::cout << "[OBJ Loader] Загружено: " << filepath << std::endl
              << "  Вершин: " << result.vertexCount << std::endl
              << "  Треугольников: " << result.vertexCount / 3 << std::endl;

    return result;
}