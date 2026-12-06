#include "PhysicalComputingController.h"

#include "DocumentController.h"

#include "coupling/ComputingStudio.h"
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
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (!frameLocked_)  // else the recording's frames move it
            showFrame(frameCount() > 0 ? (frame_ + 1) % frameCount() : 0);
    });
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

double PhysicalComputingController::fieldScale(const std::vector<std::vector<float>>& frames)
{
    // One colour scale for the run: the 99.9th percentile of |p| on the plane over every frame
    // (REQ-AUTO-20261206-005). The point source's own cells reach several times the pressure anywhere else
    // - on RAPN-1's plane through the mouths 132 Pa, against 24 Pa for the 99.9th percentile - and with the
    // largest |p| at the top of the scale the waves it makes were drawn at a fifth of it or less, nearly
    // white. The few cells above the percentile are drawn at the end of the scale.
    std::vector<float> magnitudes;
    float largest = 0.0f;
    for (const auto& f : frames)
        for (float v : f) {
            magnitudes.push_back(std::abs(v));
            largest = std::max(largest, std::abs(v));
        }
    double scale = 0.0;
    if (!magnitudes.empty()) {
        const auto at = magnitudes.begin() + static_cast<std::ptrdiff_t>(0.999 * static_cast<double>(magnitudes.size() - 1));
        std::nth_element(magnitudes.begin(), at, magnitudes.end());
        scale = *at;
    }
    if (!(scale > 0.0))
        scale = largest;  // a field nearly everywhere zero
    return scale > 0.0 ? scale : 1.0;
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
            scale_ = fieldScale(planes_[k].frames);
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
    framesPerSecond_ = std::max(1.0, framesPerSecond);
    owedFrames_ = 0.0;
    timer_.start(static_cast<int>(std::lround(1000.0 / framesPerSecond_)));
}

void PhysicalComputingController::setFrameLocked(bool locked)
{
    frameLocked_ = locked;
    owedFrames_ = 0.0;
}

void PhysicalComputingController::advancePlayback(double playbackSeconds)
{
    if (!frameLocked_ || !timer_.isActive() || frameCount() == 0)
        return;
    owedFrames_ += playbackSeconds * framesPerSecond_;
    const int steps = static_cast<int>(std::floor(owedFrames_ + 1e-9));
    if (steps <= 0)
        return;
    owedFrames_ -= steps;
    showFrame((frame_ + steps) % frameCount());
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

Result<json> PhysicalComputingController::createExperiment(const json& spec)
{
    auto m = document_->services().computing.createExperiment(DocumentController::guiContext(), spec);
    if (!m)
        return Result<json>::failure(m.error().message);
    return m.value().result;
}

Result<json> PhysicalComputingController::acquire(const json& spec)
{
    auto m = document_->services().computing.acquire(DocumentController::guiContext(), spec);
    if (!m)
        return Result<json>::failure(m.error().message);
    return m.value().result;
}

Result<json> PhysicalComputingController::workflow(const QString& studyId)
{
    auto r = document_->services().laboratory.computingExperiment(DocumentController::guiContext(), studyId.toStdString());
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> PhysicalComputingController::exportResult(const json& result, const QString& format, const json& design)
{
    json spec = {{"result", result}, {"format", format.toStdString()}};
    if (design.is_object())
        spec["design"] = design;  // its revisions, material revisions and calibration profiles go into the provenance
    auto r = document_->services().computing.exportResult(DocumentController::guiContext(), spec);
    if (!r)
        return Result<QString>::failure(r.error().message);
    return QString::fromStdString(r.value());
}

json PhysicalComputingController::structures() const
{
    auto r = document_->services().programmable.structures(DocumentController::guiContext());
    return r ? r.value().value("structures", json::array()) : json::array();
}

Result<json> PhysicalComputingController::importConfiguration(const json& design, const json& spec)
{
    const std::string structureId = spec.value("structure", std::string());
    for (const json& st : structures())
        if (st.value("id", std::string()) == structureId)
            return resonant::coupling::importProgrammableConfiguration(design, spec.value("device", std::string()), st, spec.value("configuration", std::string()),
                                                                       spec.value("id", std::string()));
    return Result<json>::failure("the project has no programmable structure '" + structureId + "'");
}
