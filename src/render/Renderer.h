// The rendering subsystem: owns the shader programs and the layers, and
// draws a frame. It has an explicit lifecycle (initialize with a current
// OpenGL 4.5 Core context, render, shutdown with the same context current)
// and knows nothing about scene objects or widgets.
#pragma once

#include "FieldLayer.h"
#include "ScalarMeshLayer.h"
#include "Layers.h"
#include "VolumeLayer.h"

#include <QOpenGLContext>

#include <string>
#include <vector>

namespace resonant::render {

class Renderer {
public:
    Renderer();
    ~Renderer();

    // Requires a current context providing OpenGL 4.5 Core. Returns false
    // and sets lastError() otherwise or when a shader fails to build.
    bool initialize(QOpenGLContext* context);
    bool isInitialized() const { return gl_ != nullptr; }
    void shutdown();

    const std::string& lastError() const { return lastError_; }
    // "OpenGL 4.6 (Core Profile) Mesa ... / renderer / vendor".
    const std::string& contextDescription() const { return contextDescription_; }

    void resize(int width, int height);
    void render(const Camera& camera);

    Eigen::Vector3f background = Eigen::Vector3f(0.13f, 0.14f, 0.16f);

    GridLayer& grid() { return *grid_; }
    const GridLayer& grid() const { return *grid_; }
    MeshLayer& meshes() { return *meshes_; }
    LineLayer& lines() { return *lines_; }
    FieldLayer& field() { return *field_; }
    ScalarMeshLayer& scalarMesh() { return *scalarMesh_; }
    const ScalarMeshLayer& scalarMesh() const { return *scalarMesh_; }
    // Real scalar fields in a box, as a volume and as slices, each with the
    // material it travels through. Two of them, so two results can be shown
    // side by side; drawn after everything else (the volume is blended over
    // the frame and is not hidden by scene objects in front of it).
    static constexpr int kVolumeCount = 2;
    VolumeLayer& volume(int index = 0) { return *volumes_[index == 1 ? 1 : 0]; }
    // Lines drawn after the volumes (markers and outlines that belong to what a volume shows).
    LineLayer& overlayLines() { return *overlayLines_; }

    // Adds a layer drawn after the built-in ones. If the renderer is
    // already initialized the layer is initialized at once (the context
    // must be current).
    RenderLayer* addLayer(std::unique_ptr<RenderLayer> layer);

private:
    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    ShaderLibrary shaders_;
    GridLayer* grid_ = nullptr;
    MeshLayer* meshes_ = nullptr;
    LineLayer* lines_ = nullptr;
    FieldLayer* field_ = nullptr;
    ScalarMeshLayer* scalarMesh_ = nullptr;
    VolumeLayer* volumes_[kVolumeCount] = {nullptr, nullptr};
    LineLayer* overlayLines_ = nullptr;
    std::vector<std::unique_ptr<RenderLayer>> layers_;
    int width_ = 1;
    int height_ = 1;
    std::string lastError_;
    std::string contextDescription_;
};

// The surface format the application must request before creating any
// window: OpenGL 4.5 Core with a depth buffer and multisampling.
QSurfaceFormat requiredSurfaceFormat();
// The samples per pixel of the 3D viewport's antialiasing (MSAA; 0: none) for the windows created from
// now on: a recording profile sets it before the main window opens (RES-DEMO-020). Default 4.
void setViewportSamples(int samples);
int viewportSamples();

}  // namespace resonant::render
