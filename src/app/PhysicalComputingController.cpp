#include "PhysicalComputingController.h"

#include "DocumentController.h"

#include "services/Services.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>

using nlohmann::json;
using resonant::Result;

PhysicalComputingController::PhysicalComputingController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &PhysicalComputingController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &PhysicalComputingController::modelChanged);
    connect(&timer_, &QTimer::timeout, this, [this] { showFrame(frameCount() > 0 ? (frame_ + 1) % frameCount() : 0); });
}

bool PhysicalComputingController::setFullWave(const json& run)
{
    setPlaying(false);
    planes_.clear();
    times_.clear();
    auto planes = resonant::coupling::fullWavePlanes(run);
    if (!planes || planes.value().empty() || run["frames"].value("times", json::array()).empty()) {
        clearField();
        return false;
    }
    planes_ = planes.take();
    times_ = run["frames"]["times"].get<std::vector<double>>();
    plane_ = 0;
    selectPlane(QString::fromStdString(planes_[0].id));
    return true;
}

void PhysicalComputingController::clearField()
{
    setPlaying(false);
    planes_.clear();
    times_.clear();
    emit fieldChanged(resonant::render::ComplexFieldGrid{}, resonant::render::FieldDisplay{});
}

QStringList PhysicalComputingController::fieldPlanes() const
{
    QStringList out;
    for (const auto& p : planes_)
        out << QString::fromStdString(p.id);
    return out;
}

bool PhysicalComputingController::selectPlane(const QString& id)
{
    for (size_t k = 0; k < planes_.size(); ++k)
        if (QString::fromStdString(planes_[k].id) == id) {
            plane_ = static_cast<int>(k);
            // One colour scale for the run: the largest |p| on this plane over every frame.
            scale_ = 0.0;
            for (const auto& f : planes_[k].frames)
                for (float v : f)
                    scale_ = std::max(scale_, static_cast<double>(std::abs(v)));
            if (!(scale_ > 0.0))
                scale_ = 1.0;
            showFrame(std::clamp(frame_, 0, frameCount() - 1));
            return true;
        }
    return false;
}

QString PhysicalComputingController::plane() const
{
    return planes_.empty() ? QString() : QString::fromStdString(planes_[static_cast<size_t>(plane_)].id);
}

int PhysicalComputingController::frameCount() const
{
    return planes_.empty() ? 0 : static_cast<int>(planes_[static_cast<size_t>(plane_)].frames.size());
}

double PhysicalComputingController::frameTime() const
{
    return frame_ >= 0 && frame_ < static_cast<int>(times_.size()) ? times_[static_cast<size_t>(frame_)] : 0.0;
}

void PhysicalComputingController::showFrame(int index)
{
    if (planes_.empty() || index < 0 || index >= frameCount())
        return;
    frame_ = index;
    const auto& p = planes_[static_cast<size_t>(plane_)];
    auto samples = std::make_shared<std::vector<std::complex<float>>>();
    samples->reserve(p.frames[static_cast<size_t>(index)].size());
    for (float v : p.frames[static_cast<size_t>(index)])
        samples->push_back({v, 0.0f});  // the solver's instantaneous pressure: real
    resonant::render::ComplexFieldGrid grid;
    grid.origin = p.origin;
    grid.axisU = p.axisU;
    grid.axisV = p.axisV;
    grid.axisW = resonant::Vec3::Zero();
    grid.nu = p.nu;
    grid.nv = p.nv;
    grid.nw = 1;
    grid.samples = samples->data();
    grid.owner = samples;
    resonant::render::FieldDisplay display;
    display.quantity = resonant::render::FieldQuantity::Instantaneous;
    display.scale = scale_;
    display.animationPhase = 0.0;
    emit fieldChanged(grid, display);
    emit frameChanged(frameTime());
}

void PhysicalComputingController::setPlaying(bool playing, double framesPerSecond)
{
    if (!playing || planes_.empty()) {
        timer_.stop();
        return;
    }
    timer_.start(static_cast<int>(std::lround(1000.0 / std::max(1.0, framesPerSecond))));
}

json PhysicalComputingController::catalog() const
{
    auto c = document_->services().computing.describe(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json PhysicalComputingController::designs() const
{
    auto d = document_->services().computing.designs(DocumentController::guiContext());
    return d ? d.value() : json::array();
}

Result<json> PhysicalComputingController::validate(const json& design)
{
    auto r = document_->services().computing.validate(DocumentController::guiContext(), design);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<json> PhysicalComputingController::run(const json& request)
{
    auto r = document_->services().computing.run(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<json> PhysicalComputingController::views(const json& result)
{
    auto r = document_->services().computing.views(DocumentController::guiContext(), result);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> PhysicalComputingController::save(const json& design)
{
    auto m = document_->services().computing.setDesign(DocumentController::guiContext(), design);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(design.value("id", std::string()));
}

Result<QString> PhysicalComputingController::remove(const QString& id)
{
    auto m = document_->services().computing.deleteDesign(DocumentController::guiContext(), id.toStdString());
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return id;
}
