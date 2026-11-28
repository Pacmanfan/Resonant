#include "EssentialChecks.h"

#include "AutomationServer.h"
#include "DocumentController.h"
#include "MainWindow.h"
#include "PythonEnvironment.h"
#include "ResourcePaths.h"

#include "acoustics/FieldGrid.h"
#include "coupling/LaboratoryModels.h"
#include "manipulators/Helmholtz.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"
#include "services/Session.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcess>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>

#include <cmath>
#include <complex>
#include <functional>

using nlohmann::json;
namespace svc = resonant::services;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Ran {
    int code = -1;
    bool started = false, timedOut = false;
    QString out, err;
};

// Runs a helper while the event loop keeps serving (the automation server may need the GUI thread).
Ran run(const QString& program, const QStringList& args, const QProcessEnvironment& env, int timeoutMs = 120000)
{
    Ran r;
    QProcess p;
    p.setProcessEnvironment(env);
    p.setProgram(program);
    p.setArguments(args);
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&p, &QProcess::finished, &loop, &QEventLoop::quit);
    QObject::connect(&p, &QProcess::errorOccurred, &loop, [&loop](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            loop.quit();
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    p.start();
    timer.start(timeoutMs);
    if (p.state() != QProcess::NotRunning || p.error() != QProcess::FailedToStart)
        loop.exec();
    r.started = p.error() != QProcess::FailedToStart;
    if (p.state() != QProcess::NotRunning) {
        p.kill();
        p.waitForFinished(3000);
        r.timedOut = true;
    }
    r.code = p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
    r.out = QString::fromUtf8(p.readAllStandardOutput());
    r.err = QString::fromUtf8(p.readAllStandardError());
    return r;
}

QString tail(const QString& text, int chars = 300)
{
    const QString t = text.trimmed();
    return t.size() > chars ? QStringLiteral("...") + t.right(chars) : t;
}

bool waitUntil(const std::function<bool()>& done, int timeoutMs)
{
    QElapsedTimer t;
    t.start();
    while (!done()) {
        if (t.elapsed() > timeoutMs)
            return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    return true;
}

QByteArray fileDigest(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256).toHex();
}

bool insideOf(const QString& path, const QString& root)
{
    if (path.isEmpty() || root.isEmpty())
        return false;
    const QString p = QFileInfo(path).canonicalFilePath(), r = QFileInfo(root).canonicalFilePath();
    return !p.isEmpty() && (p == r || p.startsWith(r + QLatin1Char('/')));
}

QString automationCli(const ResourcePaths& paths)
{
    QStringList candidates;
    if (const QString env = qEnvironmentVariable("RESONANT_AUTOMATION_HOST"); !env.isEmpty())
        candidates << env;
    candidates << paths.executableDirectory + QStringLiteral("/resonant-automation");
    if (!paths.apiDescriptors.isEmpty())  // a build tree: src/automation_api/ beside src/automation_host/
        candidates << QFileInfo(paths.apiDescriptors).dir().absoluteFilePath(QStringLiteral("../automation_host/resonant-automation"));
    for (const QString& c : candidates)
        if (QFileInfo(c).isExecutable())
            return QFileInfo(c).canonicalFilePath();
    return {};
}

int countFiles(const QString& dir, const QStringList& patterns, bool recursive)
{
    int n = 0;
    for (QDirIterator it(dir, patterns, QDir::Files, recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags); it.hasNext(); it.next())
        ++n;
    return n;
}

// --- the checks -------------------------------------------------------------------------------------

EssentialResult resources(const ResourcePaths& paths, const PythonLaunch& python, const QString& cli)
{
    QStringList found, missing, outside;
    const auto need = [&](const QString& what, const QString& path, bool ok) {
        if (!ok) {
            missing << what;
            return;
        }
        found << what;
        if (paths.isBundle() && !insideOf(path, paths.installRoot))
            outside << what + QStringLiteral(" (") + path + QLatin1Char(')');
    };
    need(QStringLiteral("help"), paths.help, !paths.help.isEmpty() && QFileInfo::exists(paths.help + QStringLiteral("/index.json")));
    const int examples = paths.resourceRoot.isEmpty() ? 0 : countFiles(paths.resourceRoot + QStringLiteral("/examples"), {QStringLiteral("*.resonant")}, true);
    need(QStringLiteral("%1 examples").arg(examples), paths.resourceRoot + QStringLiteral("/examples"), examples > 0);
    const int demos = paths.resourceRoot.isEmpty() ? 0 : countFiles(paths.resourceRoot + QStringLiteral("/demos/profiles"), {QStringLiteral("*.json")}, false);
    need(QStringLiteral("%1 demonstrations").arg(demos), paths.resourceRoot + QStringLiteral("/demos"), demos > 0);
    need(QStringLiteral("API descriptors"), paths.apiDescriptors, !paths.apiDescriptors.isEmpty() && QFileInfo::exists(paths.apiDescriptors));
    need(QStringLiteral("resonant-automation"), cli, !cli.isEmpty());
    if (python.usable())
        need(QStringLiteral("Python (%1)").arg(python.origin), python.program, true);
    else if (paths.isBundle())
        missing << QStringLiteral("Python: ") + python.error;
    const bool ok = missing.isEmpty() && outside.isEmpty();
    QString detail = QStringLiteral("%1 layout; found %2").arg(ResourcePaths::layoutName(paths.layout), found.join(QStringLiteral(", ")));
    if (!missing.isEmpty())
        detail += QStringLiteral("; missing: ") + missing.join(QStringLiteral(", "));
    if (!outside.isEmpty())
        detail += QStringLiteral("; outside the package: ") + outside.join(QStringLiteral(", "));
    else if (paths.isBundle())
        detail += QStringLiteral("; all inside the package");
    return {QStringLiteral("resources"), ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"), detail};
}

EssentialResult closedForms()
{
    const resonant::Project empty;
    QStringList done, failed;
    const auto check = [&](const QString& what, double got, double want, double tolerance) {
        const bool ok = std::isfinite(got) && std::abs(got - want) <= tolerance * std::abs(want);
        (ok ? done : failed) << QStringLiteral("%1 %2 (expected %3)").arg(what).arg(got, 0, 'g', 10).arg(want, 0, 'g', 10);
    };
    // A lumped resonator's receptance: 1 / |k - m w^2 + i c w|.
    {
        auto r = resonant::coupling::predictLaboratoryModel("resonator.lumped", {{"response", "receptance"}}, {{"mass", 0.5}, {"stiffness", 2e5}, {"damping", 6.0}},
                                                           {100.0}, empty, nullptr);
        const double w = 2 * kPi * 100.0;
        check(QStringLiteral("resonator |H| m/N"), r ? std::abs(r.value().values[0]) : NAN, 1.0 / std::hypot(2e5 - 0.5 * w * w, 6.0 * w), 1e-9);
    }
    // A thermoelectric couple: V = Voc R / (R + R_int) with constant properties.
    {
        const json cfg{{"p", {{"seebeck", 2.1e-4}, {"resistivity", 1.2e-5}}}, {"n", {{"seebeck", -2.0e-4}, {"resistivity", 1.0e-5}}}, {"couples", 50},
                       {"hotTemperature", 400.0}, {"coldTemperature", 300.0}, {"axis", "load"}, {"output", "voltage"}};
        auto r = resonant::coupling::predictLaboratoryModel("electrical.thermoelectric-generator", cfg, {}, {0.55}, empty, nullptr);
        check(QStringLiteral("thermoelectric V"), r ? r.value().values[0].real() : NAN, 2.05 * 0.55 / (0.55 + 0.55), 1e-9);
    }
    // A Helmholtz resonator: f0 = c / (2 pi) sqrt(S / (V L_eff)).
    {
        resonant::manipulators::HelmholtzSpec s;
        s.cavityRadius = 0.05, s.cavityLength = 0.1, s.neckRadius = 0.01, s.neckLength = 0.03;
        auto a = resonant::manipulators::analyzeHelmholtz(s);
        const double want = a ? s.soundSpeed / (2 * kPi) * std::sqrt(s.neckArea() / (s.volume() * a.value().effectiveLength)) : NAN;
        check(QStringLiteral("Helmholtz f0 Hz"), a ? a.value().frequencyHz : NAN, want, 1e-6);
    }
    // Layered conduction: T = T_hot - q (t1 / k1 + R_c + x / k2).
    {
        const json cfg{{"layers", json::array({{{"id", "a"}, {"thickness", 0.002}, {"conductivity", 20.0}, {"contactResistance", 1e-4}},
                                               {{"id", "b"}, {"thickness", 0.001}, {"conductivity", 200.0}}})},
                       {"hotTemperature", 350.0}, {"heatFlux", 1e4}};
        auto r = resonant::coupling::predictLaboratoryModel("thermal.layered-conduction", cfg, {}, {0.0025}, empty, nullptr);
        check(QStringLiteral("conduction T K"), r ? r.value().values[0].real() : NAN, 350.0 - 1e4 * (0.002 / 20.0 + 1e-4 + 0.0005 / 200.0), 1e-12);
    }
    QString detail = done.join(QStringLiteral("; "));
    if (!failed.isEmpty())
        detail = QStringLiteral("failed: ") + failed.join(QStringLiteral("; ")) + (done.isEmpty() ? QString() : QStringLiteral("; passed: ") + detail);
    return {QStringLiteral("physics: closed forms"), failed.isEmpty() ? QStringLiteral("PASS") : QStringLiteral("FAIL"), detail};
}

EssentialResult fieldJob(MainWindow& window, const ResourcePaths& paths)
{
    const QString name = QStringLiteral("physics: acoustic field job");
    const QString file = paths.resourceRoot + QStringLiteral("/examples/acoustics/c-focused-planar-array.resonant");
    if (resonant::Status st = window.openProjectFile(file); !st)
        return {name, QStringLiteral("FAIL"), QStringLiteral("the example did not open: ") + QString::fromStdString(st.message())};
    svc::Services& s = window.controller().services();
    const svc::CallContext ctx{};
    auto started = s.simulation.startAcousticField(ctx, resonant::Id("ex-c-region"));
    if (!started)
        return {name, QStringLiteral("FAIL"), QString::fromStdString(started.error().message)};
    const std::string id = started.value().job.id;
    std::string state;
    const bool finished = waitUntil(
        [&] {
            auto j = s.jobs.get(ctx, id);
            state = j ? j.value().state : std::string("unknown");
            return state == "completed" || state == "failed" || state == "cancelled";
        },
        300000);
    if (!finished || state != "completed")
        return {name, QStringLiteral("FAIL"), QStringLiteral("the job ended %1").arg(QString::fromStdString(finished ? state : std::string("timed out")))};
    auto job = s.jobs.get(ctx, id);
    if (!job || job.value().resultIds.empty())
        return {name, QStringLiteral("FAIL"), QStringLiteral("the job completed without a result")};
    auto entry = s.results.get(ctx, job.value().resultIds.front());
    if (!entry || !entry.value()->field)
        return {name, QStringLiteral("FAIL"), QStringLiteral("the result is not a field")};
    const auto& field = *entry.value()->field;
    size_t bad = 0;
    for (const auto& p : field.pressure)
        if (!std::isfinite(p.real()) || !std::isfinite(p.imag()))
            ++bad;
    const resonant::SceneObject* target = window.controller().project().scene.find(resonant::Id("ex-c-target"));
    if (!target)
        return {name, QStringLiteral("FAIL"), QStringLiteral("the example has no focus target")};
    const resonant::Vec3 focus = target->state.local.position;
    const double wavelength = 343.0 / field.frequencyHz;
    // Lateral focusing: across the plane at the target's depth, the largest pressure lies at the
    // target. (The overall peak lies nearer the array: the focal shift of a finite aperture.)
    const auto& f = field.frame;
    int row = 0;
    double nearest = 1e300;
    for (int iv = 0; iv < f.nv; ++iv)
        if (const double dz = std::abs(f.point(0, iv, 0).z() - focus.z()); dz < nearest)
            nearest = dz, row = iv;
    int best = 0;
    for (int iu = 1; iu < f.nu; ++iu)
        if (std::abs(field.pressure[f.index(iu, row, 0)]) > std::abs(field.pressure[f.index(best, row, 0)]))
            best = iu;
    const resonant::Vec3 at = f.point(best, row, 0);
    const double lateral = std::hypot(at.x() - focus.x(), at.y() - focus.y());
    const double gain = field.statistics.meanMagnitude > 0.0 ? std::abs(field.pressure[f.index(best, row, 0)]) / field.statistics.meanMagnitude : 0.0;
    const double axial = field.statistics.maxPoint.z() - focus.z();
    const bool ok = bad == 0 && lateral <= 0.5 * wavelength && gain > 3.0;
    return {name, ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
            QStringLiteral("%1 samples, %2 not finite; at the target's depth the beam peaks %3 mm from it laterally (half a wavelength: %4 mm), "
                           "%5 times the plane's mean; the overall peak lies %6 mm along the axis (the focal shift)")
                .arg(field.pressure.size())
                .arg(bad)
                .arg(1e3 * lateral, 0, 'f', 2)
                .arg(0.5e3 * wavelength, 0, 'f', 2)
                .arg(gain, 0, 'f', 1)
                .arg(1e3 * axial, 0, 'f', 1)};
}

struct ImportOutcome {
    EssentialResult result;
    std::string dataset;
    QString project;
};

ImportOutcome dataImport(MainWindow& window, const ResourcePaths& paths, const QString& folder)
{
    ImportOutcome o;
    o.result.name = QStringLiteral("data import");
    const QString source = paths.resourceRoot + QStringLiteral("/examples/laboratory");
    const QString dir = folder + QStringLiteral("/import");
    QDir().mkpath(dir + QStringLiteral("/data"));
    o.project = dir + QStringLiteral("/a-resonator-frf.resonant");
    const QString csv = dir + QStringLiteral("/data/a-frf-run1.csv");
    QFile::remove(o.project);
    QFile::remove(csv);
    if (!QFile::copy(source + QStringLiteral("/a-resonator-frf.resonant"), o.project) || !QFile::copy(source + QStringLiteral("/data/a-frf-run1.csv"), csv)) {
        o.result.status = QStringLiteral("FAIL");
        o.result.detail = QStringLiteral("the laboratory example could not be copied from ") + source;
        return o;
    }
    QFile::setPermissions(o.project, QFile::ReadOwner | QFile::WriteOwner);
    QFile::setPermissions(csv, QFile::ReadOwner | QFile::WriteOwner);
    const QByteArray before = fileDigest(csv);
    if (resonant::Status st = window.openProjectFile(o.project); !st) {
        o.result.status = QStringLiteral("FAIL");
        o.result.detail = QStringLiteral("the copy did not open: ") + QString::fromStdString(st.message());
        return o;
    }
    svc::Services& s = window.controller().services();
    const svc::CallContext ctx{};
    auto r = s.laboratory.importDataset(ctx, {{"path", "data/a-frf-run1.csv"}, {"study", "st-resonator"}, {"role", "calibration"}});
    if (!r) {
        o.result.status = QStringLiteral("FAIL");
        o.result.detail = QString::fromStdString(r.error().message);
        return o;
    }
    const json report = r.value().result;
    const auto datasets = report.value("datasets", json::array());
    if (datasets.empty()) {
        o.result.status = QStringLiteral("FAIL");
        o.result.detail = QStringLiteral("no dataset: ") + QString::fromStdString(report.dump().substr(0, 300));
        return o;
    }
    o.dataset = datasets[0].get<std::string>();
    auto d = s.laboratory.dataset(ctx, o.dataset, 0);
    const int points = d ? d.value()["data"].value("points", 0) : 0;
    const QByteArray after = fileDigest(csv);
    const bool same = !before.isEmpty() && before == after && QString::fromStdString(report.value("sha256", std::string())) == QString::fromLatin1(before);
    const bool ok = report.value("accepted", false) && points == 161 && same;
    o.result.status = ok ? QStringLiteral("PASS") : QStringLiteral("FAIL");
    o.result.detail = QStringLiteral("%1 points imported as %2; the original's SHA-256 %3 the report's and unchanged by the import")
                          .arg(points)
                          .arg(QString::fromStdString(o.dataset), same ? QStringLiteral("matches") : QStringLiteral("does NOT match"));
    return o;
}

EssentialResult saveAndReopen(MainWindow& window, const ImportOutcome& imported)
{
    const QString name = QStringLiteral("save and reopen");
    if (imported.dataset.empty())
        return {name, QStringLiteral("SKIP"), QStringLiteral("nothing imported to save")};
    if (resonant::Status st = window.saveProjectToFile(imported.project); !st)
        return {name, QStringLiteral("FAIL"), QStringLiteral("not saved: ") + QString::fromStdString(st.message())};
    json saved = resonant::serializeProject(window.controller().project());
    if (resonant::Status st = window.openProjectFile(imported.project); !st)
        return {name, QStringLiteral("FAIL"), QStringLiteral("not reopened: ") + QString::fromStdString(st.message())};
    json reopened = resonant::serializeProject(window.controller().project());
    for (json* j : {&saved, &reopened})
        if (j->contains("project"))
            (*j)["project"].erase("modifiedUtc");
    svc::Services& s = window.controller().services();
    auto d = s.laboratory.dataset(svc::CallContext{}, imported.dataset, 0);
    const int points = d ? d.value()["data"].value("points", 0) : 0;
    const bool same = saved == reopened;
    return {name, same && points == 161 ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
            QStringLiteral("the reopened project %1 the saved one (%2 bytes); the imported dataset reads %3 points")
                .arg(same ? QStringLiteral("equals") : QStringLiteral("DIFFERS from"))
                .arg(saved.dump().size())
                .arg(points)};
}

}  // namespace

std::vector<EssentialResult> runEssentialChecks(MainWindow& window, const ResourcePaths& paths, const QString& folder)
{
    std::vector<EssentialResult> out;
    QDir().mkpath(folder);
    window.unsavedChangesPrompt = [] { return QMessageBox::Discard; };
    const PythonLaunch python = pythonLaunch(paths);
    const QString cli = automationCli(paths);
    out.push_back(resources(paths, python, cli));
    out.push_back(closedForms());
    out.push_back(fieldJob(window, paths));
    const ImportOutcome imported = dataImport(window, paths, folder);
    out.push_back(imported.result);
    out.push_back(saveAndReopen(window, imported));

    // The automation server on a short private socket, answering the bundled clients.
    QTemporaryDir socketDir(QDir::tempPath() + QStringLiteral("/resonant-essentials-XXXXXX"));
    AutomationServer::Options o;
    o.socketPath = socketDir.path() + QStringLiteral("/automation.sock");
    o.discoveryDirectory = socketDir.path() + QStringLiteral("/servers");
    AutomationServer& server = window.automationServer();
    const QString error = socketDir.isValid() ? server.start(o) : QStringLiteral("no temporary directory");
    QProcessEnvironment env = python.environment;
    if (!paths.apiDescriptors.isEmpty())
        env.insert(QStringLiteral("RESONANT_API_DESCRIPTORS"), paths.apiDescriptors);
    const QString models = QString::number(resonant::coupling::laboratoryModels().size());
    if (!error.isEmpty()) {
        out.push_back({QStringLiteral("automation server"), QStringLiteral("FAIL"), error});
    } else if (!python.usable()) {
        const QString status = paths.isBundle() ? QStringLiteral("FAIL") : QStringLiteral("SKIP");
        out.push_back({QStringLiteral("automation server"), status, QStringLiteral("no Python client: ") + python.error});
        out.push_back({QStringLiteral("MCP"), status, QStringLiteral("no Python: ") + python.error});
    } else {
        const QString script = QStringLiteral(
            "import json, sys\n"
            "from resonant_api import connect\n"
            "api = connect(socket_path=sys.argv[1], token_file=sys.argv[2], client_name='essentials')\n"
            "project = api.ProjectService.GetProject().project\n"
            "models = api.LaboratoryService.ListLaboratoryModels().models\n"
            "print(json.dumps({'project': project.name, 'models': len(models)}))\n");
        const Ran c = run(python.program, {QStringLiteral("-c"), script, server.socketPath(), server.tokenFile()}, env);
        const QStringList lines = c.out.trimmed().split(QLatin1Char('\n'));
        const QJsonObject reply = QJsonDocument::fromJson(lines.isEmpty() ? QByteArray() : lines.last().toUtf8()).object();
        const bool ok = c.code == 0 && reply.value(QStringLiteral("models")).toInt() == models.toInt();
        out.push_back({QStringLiteral("automation server"), ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
                       ok ? QStringLiteral("the %1 Python client read the project '%2' and %3 laboratory models through %4")
                                .arg(python.origin, reply.value(QStringLiteral("project")).toString(), models, QStringLiteral("the Unix socket"))
                          : QStringLiteral("exit %1: %2").arg(c.code).arg(tail(c.err + c.out))});
        const Ran m = run(python.program, {QStringLiteral("-m"), QStringLiteral("resonant_api.mcp"), QStringLiteral("--socket"), server.socketPath(),
                                           QStringLiteral("--token-file"), server.tokenFile(), QStringLiteral("--list-tools")},
                          env);
        const QJsonDocument tools = QJsonDocument::fromJson(m.out.toUtf8());
        const int count = tools.isArray() ? static_cast<int>(tools.array().size()) : tools.isObject() ? static_cast<int>(tools.object().size()) : 0;
        out.push_back({QStringLiteral("MCP"), m.code == 0 && count > 0 ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
                       m.code == 0 ? QStringLiteral("the MCP adapter offers %1 tools through the server").arg(count)
                                   : QStringLiteral("exit %1: %2").arg(m.code).arg(tail(m.err + m.out))});
    }
    server.stop();

    // The command line: the contract and one call in its own process.
    if (cli.isEmpty()) {
        out.push_back({QStringLiteral("command line"), QStringLiteral("FAIL"), QStringLiteral("resonant-automation not found")});
    } else {
        const QProcessEnvironment base = QProcessEnvironment::systemEnvironment();
        const Ran list = run(cli, {QStringLiteral("methods")}, base);
        const int methods = static_cast<int>(list.out.split(QLatin1Char('\n'), Qt::SkipEmptyParts).size());
        const Ran call = run(cli, {QStringLiteral("call"), QStringLiteral("LaboratoryService/ListLaboratoryModels")}, base);
        const QJsonObject reply = QJsonDocument::fromJson(call.out.toUtf8()).object();
        const int listed = static_cast<int>(reply.value(QStringLiteral("models")).toArray().size());
        const bool ok = list.code == 0 && methods > 50 && call.code == 0 && listed == models.toInt();
        out.push_back({QStringLiteral("command line"), ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
                       ok ? QStringLiteral("resonant-automation lists %1 methods and answered ListLaboratoryModels with %2 models").arg(methods).arg(listed)
                          : QStringLiteral("methods exit %1 (%2 lines), call exit %3: %4").arg(list.code).arg(methods).arg(call.code).arg(tail(call.err + list.err))});
    }
    return out;
}
