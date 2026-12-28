#include "prism/model/pmd.hpp"
#include <fstream>
#include <sstream>

namespace prism::model {

Result<Model> ImportObj(std::string_view objSource, std::string_view defaultName) {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;

    Model model;
    model.AddMaterial(Material{});
    Mesh mesh;
    mesh.name = std::string(defaultName);

    std::istringstream iss{std::string(objSource)};
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "v") {
            Vec3 p;
            ls >> p.x >> p.y >> p.z;
            positions.push_back(p);
        } else if (tag == "vn") {
            Vec3 n;
            ls >> n.x >> n.y >> n.z;
            normals.push_back(n);
        } else if (tag == "vt") {
            Vec2 t;
            ls >> t.x >> t.y;
            uvs.push_back(t);
        } else if (tag == "f") {
            std::vector<uint32_t> faceVerts;
            std::string tok;
            while (ls >> tok) {
                int vi = 0, ti = 0, ni = 0;
                size_t s1 = tok.find('/');
                if (s1 == std::string::npos) {
                    vi = std::stoi(tok);
                } else {
                    vi = std::stoi(tok.substr(0, s1));
                    size_t s2 = tok.find('/', s1 + 1);
                    if (s2 == std::string::npos) {
                        if (s1 + 1 < tok.size()) ti = std::stoi(tok.substr(s1 + 1));
                    } else {
                        if (s2 > s1 + 1) ti = std::stoi(tok.substr(s1 + 1, s2 - s1 - 1));
                        if (s2 + 1 < tok.size()) ni = std::stoi(tok.substr(s2 + 1));
                    }
                }
                Vertex v;
                if (vi > 0 && static_cast<size_t>(vi) <= positions.size()) {
                    v.position = positions[static_cast<size_t>(vi - 1)];
                }
                if (ti > 0 && static_cast<size_t>(ti) <= uvs.size()) {
                    v.uv = uvs[static_cast<size_t>(ti - 1)];
                }
                if (ni > 0 && static_cast<size_t>(ni) <= normals.size()) {
                    v.normal = normals[static_cast<size_t>(ni - 1)];
                }
                uint32_t outIdx = static_cast<uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back(v);
                faceVerts.push_back(outIdx);
            }
            // Fan-triangulate polygon faces
            for (size_t i = 1; i + 1 < faceVerts.size(); ++i) {
                mesh.indices.push_back(faceVerts[0]);
                mesh.indices.push_back(faceVerts[i]);
                mesh.indices.push_back(faceVerts[i + 1]);
            }
        }
    }

    model.AddMesh(std::move(mesh));
    return model;
}

Result<Model> ImportObjFile(std::string_view path) {
    std::ifstream ifs{std::string(path)};
    if (!ifs) return std::unexpected(Error{"Failed to open OBJ file: " + std::string(path)});
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ImportObj(ss.str());
}

} // namespace prism::model
