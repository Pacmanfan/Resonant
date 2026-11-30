#include "IsosurfaceMesh.h"

namespace resonant::render {

std::shared_ptr<const TriangleMesh> isosurfaceMesh(const visualization::Isosurface& s)
{
    auto mesh = std::make_shared<TriangleMesh>();
    mesh->positions.reserve(s.positions.size());
    mesh->normals.reserve(s.positions.size());
    for (std::size_t i = 0; i < s.positions.size(); ++i) {
        mesh->positions.push_back(s.positions[i].cast<float>());
        const Vec3 n = s.normals[i].squaredNorm() > 0.0 ? s.normals[i] : Vec3::UnitZ();
        mesh->normals.push_back(n.cast<float>());
    }
    // The triangles as extracted: their winding is already the orientation (above the level to below).
    for (const auto& t : s.triangles)
        mesh->indices.insert(mesh->indices.end(), {t[0], t[1], t[2]});
    return mesh;
}

std::vector<DrawItem> isosurfaceItems(const visualization::IsosurfaceSet& set, const visualization::ColorScale& scale, const visualization::ColorMap& map,
                                      float opacity)
{
    std::vector<DrawItem> items;
    for (const visualization::Isosurface& s : set.surfaces) {
        if (s.triangles.empty())
            continue;
        DrawItem item;
        item.mesh = isosurfaceMesh(s);
        const auto t = visualization::normalized(scale, map, s.level).value_or(0.5);
        const visualization::Rgb c = map.at(t);
        item.color = Eigen::Vector4f(static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b), opacity);
        items.push_back(std::move(item));
    }
    return items;
}

}  // namespace resonant::render
