#include "MatterEditorDialog.h"

#include "MatterController.h"
#include "materials/MaterialField.h"
#include "matter/Manufacturing.h"
#include "matter/MatterArchitecture.h"

#include "ui_MatterEditorDialog.h"

#include <QComboBox>
#include <QHeaderView>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>

#include <cmath>
#include <sstream>

using nlohmann::json;

namespace {

QString str(const json& j, const char* key)
{
    return j.contains(key) && j[key].is_string() ? QString::fromStdString(j[key].get<std::string>()) : QString();
}

QString number(double v)
{
    return QString::number(v, 'g', 10);
}

void setup(QTableWidget* t, const QStringList& headers)
{
    t->clear();
    t->setColumnCount(static_cast<int>(headers.size()));
    t->setHorizontalHeaderLabels(headers);
    t->setRowCount(0);
    t->horizontalHeader()->setStretchLastSection(true);
    t->verticalHeader()->hide();
}

QTableWidgetItem* cell(const QString& text, bool editable = true)
{
    auto* item = new QTableWidgetItem(text);
    if (!editable)
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

QComboBox* combo(const QStringList& choices, const QString& current)
{
    auto* c = new QComboBox;
    c->addItems(choices);
    if (!current.isEmpty() && c->findText(current) < 0)
        c->addItem(current);
    c->setCurrentText(current);
    return c;
}

QString text(const QTableWidget* t, int row, int column)
{
    if (auto* c = qobject_cast<QComboBox*>(t->cellWidget(row, column)))
        return c->currentText();
    const QTableWidgetItem* item = t->item(row, column);
    return item ? item->text().trimmed() : QString();
}

std::vector<double> numbers(const QString& s, bool* ok)
{
    std::vector<double> out;
    std::istringstream in(s.toStdString());
    std::string token;
    *ok = true;
    while (in >> token) {
        try {
            size_t used = 0;
            out.push_back(std::stod(token, &used));
            if (used != token.size())
                *ok = false;
        } catch (const std::exception&) {
            *ok = false;
        }
    }
    return out;
}

// The number a cell shows, or the original value exactly when the text still shows it
// (so a table round trip changes nothing).
double kept(const QString& shown, double original, double scale = 1.0)
{
    if (shown == QString::number(original * scale, 'g', 10))
        return original;
    return shown.toDouble() / scale;
}

// The architecture as the model writes it, so that only real changes differ.
json normalized(const json& a)
{
    auto parsed = resonant::matter::Architecture::fromJson(a);
    return parsed ? parsed.value().toJson() : a;
}

QString joined(const json& list)
{
    QStringList parts;
    for (const json& v : list)
        parts << (v.is_number() ? number(v.get<double>()) : QString::fromStdString(v.get<std::string>()));
    return parts.join(QLatin1Char(' '));
}

// A short account of what changed: the first few changes (old -> new), then a count.
QString describe(const json& before, const json& after)
{
    const json patch = json::diff(before, after);
    QStringList parts;
    for (const json& op : patch) {
        const std::string path = op.value("path", std::string());
        const std::string kind = op.value("op", std::string());
        QString part = QString::fromStdString(path);
        if (kind == "replace") {
            json old;
            try {
                old = before.at(json::json_pointer(path));
            } catch (const std::exception&) {
            }
            const auto shown = [](const json& v) { return QString::fromStdString(v.is_string() ? v.get<std::string>() : v.dump()).left(40); };
            part += QStringLiteral(": %1 -> %2").arg(shown(old), shown(op["value"]));
        } else {
            part = QString::fromStdString(kind) + QLatin1Char(' ') + part;
        }
        parts << part;
    }
    if (parts.isEmpty())
        return {};
    QString out = parts.mid(0, 3).join(QStringLiteral("; "));
    if (parts.size() > 3)
        out += QStringLiteral(" (and %1 more)").arg(parts.size() - 3);
    return out;
}

}  // namespace

MatterEditorDialog::MatterEditorDialog(MatterController& controller, QWidget* parent)
    : QDialog(parent), ui_(std::make_unique<Ui::MatterEditorDialog>()), controller_(controller)
{
    ui_->setupUi(this);
    connect(ui_->buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] { apply(); });
    connect(ui_->buttonBox->button(QDialogButtonBox::Reset), &QPushButton::clicked, this, &MatterEditorDialog::revert);
    connect(ui_->buttonBox->button(QDialogButtonBox::Close), &QPushButton::clicked, this, &QDialog::close);
    connect(ui_->stackCombo, &QComboBox::currentIndexChanged, this, [this] {
        captureLayers();
        fillLayers();
    });
    connect(ui_->addLayerButton, &QPushButton::clicked, this, &MatterEditorDialog::addLayer);
    connect(ui_->removeLayerButton, &QPushButton::clicked, this, [this] { removeLayer(ui_->layersTable->currentRow()); });
    connect(ui_->upLayerButton, &QPushButton::clicked, this, [this] { moveLayer(ui_->layersTable->currentRow(), -1); });
    connect(ui_->downLayerButton, &QPushButton::clicked, this, [this] { moveLayer(ui_->layersTable->currentRow(), +1); });
    connect(ui_->addFieldButton, &QPushButton::clicked, this, &MatterEditorDialog::addField);
    connect(ui_->removeFieldButton, &QPushButton::clicked, this, [this] { removeField(ui_->fieldsTable->currentRow()); });
    connect(ui_->addProcessButton, &QPushButton::clicked, this, &MatterEditorDialog::addProcess);
    connect(ui_->removeProcessButton, &QPushButton::clicked, this, [this] { removeProcess(ui_->processesTable->currentRow()); });
}

MatterEditorDialog::~MatterEditorDialog() = default;

QTableWidget* MatterEditorDialog::regionsTable() const { return ui_->regionsTable; }
QTableWidget* MatterEditorDialog::layersTable() const { return ui_->layersTable; }
QTableWidget* MatterEditorDialog::interfacesTable() const { return ui_->interfacesTable; }
QTableWidget* MatterEditorDialog::fieldsTable() const { return ui_->fieldsTable; }
QTableWidget* MatterEditorDialog::functionsTable() const { return ui_->functionsTable; }
QTableWidget* MatterEditorDialog::processesTable() const { return ui_->processesTable; }
QString MatterEditorDialog::message() const { return ui_->messageLabel->text(); }

json MatterEditorDialog::clean() const
{
    json a = original_;
    a.erase("revision");
    a.erase("issues");
    return a;
}

void MatterEditorDialog::load(const QString& architectureId)
{
    id_ = architectureId;
    original_ = controller_.architecture(architectureId);
    stacks_ = original_.value("stacks", json::array());
    currentStack_ = -1;
    ui_->titleLabel->setText(tr("%1 (%2), revision %3. Apply makes the edits one revision; Edit > Undo reverts it.")
                                 .arg(str(original_, "name"), architectureId, str(original_, "revision")));
    ui_->messageLabel->clear();
    fill();
}

void MatterEditorDialog::revert()
{
    load(id_);
    ui_->messageLabel->setText(tr("Reverted to the architecture as it is."));
}

void MatterEditorDialog::fill()
{
    const QStringList materials = controller_.materialIds();
    QStringList regionIds, processIds{QString()};
    for (const json& r : original_.value("regions", json::array()))
        regionIds << str(r, "id");
    for (const json& p : original_.value("processes", json::array()))
        processIds << str(p, "id");
    // Regions.
    QTableWidget* t = ui_->regionsTable;
    setup(t, {tr("Region"), tr("Name"), tr("Role"), tr("Material (library)"), tr("Class"), tr("Process")});
    for (const json& r : original_.value("regions", json::array())) {
        const int row = t->rowCount();
        t->insertRow(row);
        t->setItem(row, 0, cell(str(r, "id"), false));
        t->setItem(row, 1, cell(str(r, "name")));
        t->setItem(row, 2, cell(str(r, "role")));
        t->setCellWidget(row, 3, combo(QStringList{QString()} + materials, str(r, "materialId")));
        t->setItem(row, 4, cell(str(r, "materialClass")));
        t->setCellWidget(row, 5, combo(processIds, str(r, "process")));
    }
    // Stacks.
    {
        const QSignalBlocker block(ui_->stackCombo);
        ui_->stackCombo->clear();
        for (const json& s : stacks_)
            ui_->stackCombo->addItem(str(s, "id"));
    }
    fillLayers();
    // Interface parameters.
    t = ui_->interfacesTable;
    setup(t, {tr("Interface"), tr("Model"), tr("Parameter"), tr("Value"), tr("Unit"), tr("Source")});
    for (const json& in : original_.value("interfaces", json::array()))
        for (const json& m : in.value("models", json::array())) {
            const json parameters = m.value("parameters", json::object());  // named: items() of a temporary dangles
            for (const auto& [key, v] : parameters.items()) {
                const int row = t->rowCount();
                t->insertRow(row);
                t->setItem(row, 0, cell(str(in, "id"), false));
                t->setItem(row, 1, cell(str(m, "kind"), false));
                t->setItem(row, 2, cell(QString::fromStdString(key), false));
                t->setItem(row, 3, cell(number(v.value("value", 0.0))));
                t->setItem(row, 4, cell(str(v, "unit"), false));
                t->setItem(row, 5, cell(str(v, "source")));
            }
        }
    // Material fields (analytic fields; sampled ones are shown and kept as they are).
    t = ui_->fieldsTable;
    setup(t, {tr("Field"), tr("Region"), tr("Property"), tr("Rank"), tr("Profile"), tr("Value at q0"), tr("Value at q1"), tr("Coordinate"), tr("q0"), tr("q1"),
              tr("Exponent"), tr("Source"), tr("Provenance")});
    QStringList properties, ranks{QStringLiteral("scalar"), QStringLiteral("symmetric3"), QStringLiteral("stiffness6"), QStringLiteral("coupling36")};
    for (const auto& p : resonant::materials::fieldProperties())
        properties << QString::fromStdString(p.key);
    const QStringList profiles{QStringLiteral("constant"), QStringLiteral("linear"), QStringLiteral("power-law"), QStringLiteral("exponential")};
    for (const json& f : original_.value("materialFields", json::array())) {
        const int row = t->rowCount();
        t->insertRow(row);
        const bool sampled = str(f, "form") == QLatin1String("sampled");
        t->setItem(row, 0, cell(str(f, "id"), !sampled));
        t->setCellWidget(row, 1, combo(regionIds, str(f, "region")));
        t->setCellWidget(row, 2, combo(properties, str(f, "property")));
        t->setCellWidget(row, 3, combo(ranks, str(f, "rank")));
        t->setCellWidget(row, 4, combo(profiles, sampled ? tr("sampled (kept)") : str(f, "profile")));
        t->setItem(row, 5, cell(joined(f.value("value0", json::array())), !sampled));
        t->setItem(row, 6, cell(joined(f.value("value1", json::array())), !sampled));
        t->setItem(row, 7, cell(QString::number(f.value("coordinate", 2)), !sampled));
        t->setItem(row, 8, cell(number(f.value("q0", 0.0)), !sampled));
        t->setItem(row, 9, cell(number(f.value("q1", 1.0)), !sampled));
        t->setItem(row, 10, cell(number(f.value("exponent", 1.0)), !sampled));
        t->setItem(row, 11, cell(str(f, "source")));
        t->setItem(row, 12, cell(str(f, "provenance")));
        if (sampled)
            for (int c = 1; c <= 4; ++c)
                t->cellWidget(row, c)->setEnabled(false);
    }
    // Function assignments.
    t = ui_->functionsTable;
    setup(t, {tr("Function"), tr("Name"), tr("Kind"), tr("Regions")});
    for (const json& f : original_.value("functions", json::array())) {
        const int row = t->rowCount();
        t->insertRow(row);
        t->setItem(row, 0, cell(str(f, "id"), false));
        t->setItem(row, 1, cell(str(f, "name"), false));
        t->setItem(row, 2, cell(str(f, "kind"), false));
        t->setItem(row, 3, cell(joined(f.value("regions", json::array()))));
    }
    // Processes.
    t = ui_->processesTable;
    setup(t, {tr("Process"), tr("Name"), tr("Kind"), tr("Constraints (JSON)")});
    QStringList kinds;
    for (const auto& k : resonant::matter::processKinds())
        kinds << QString::fromStdString(k.id);
    for (const json& p : original_.value("processes", json::array())) {
        const int row = t->rowCount();
        t->insertRow(row);
        t->setItem(row, 0, cell(str(p, "id")));
        t->setItem(row, 1, cell(str(p, "name")));
        t->setCellWidget(row, 2, combo(kinds, str(p, "kind")));
        t->setItem(row, 3, cell(QString::fromStdString(p.value("constraints", json::object()).dump())));
    }
}

void MatterEditorDialog::fillLayers()
{
    currentStack_ = ui_->stackCombo->currentIndex();
    QTableWidget* t = ui_->layersTable;
    setup(t, {tr("Layer"), tr("Region"), tr("Thickness (um)"), tr("Angle (deg)")});
    if (currentStack_ < 0 || currentStack_ >= static_cast<int>(stacks_.size()))
        return;
    QStringList regionIds;
    for (const json& r : original_.value("regions", json::array()))
        regionIds << str(r, "id");
    for (const json& l : stacks_[static_cast<size_t>(currentStack_)].value("layers", json::array())) {
        const int row = t->rowCount();
        t->insertRow(row);
        t->setItem(row, 0, cell(str(l, "id")));
        t->setCellWidget(row, 1, combo(regionIds, str(l, "region")));
        t->setItem(row, 2, cell(number(l.value("thickness", 0.0) * 1e6)));
        t->setItem(row, 3, cell(number(l.value("angle", 0.0) * 180.0 / 3.14159265358979323846)));
    }
}

void MatterEditorDialog::captureLayers()
{
    if (currentStack_ < 0 || currentStack_ >= static_cast<int>(stacks_.size()))
        return;
    json& stack = stacks_[static_cast<size_t>(currentStack_)];
    const json before = stack.value("layers", json::array());
    json layers = json::array();
    const QTableWidget* t = ui_->layersTable;
    for (int row = 0; row < t->rowCount(); ++row) {
        json l = json::object();
        // Keep what the table does not show (pattern, tolerances ...) of a layer with the same id.
        for (const json& old : before)
            if (str(old, "id") == text(t, row, 0))
                l = old;
        l["id"] = text(t, row, 0).toStdString();
        l["region"] = text(t, row, 1).toStdString();
        l["thickness"] = kept(text(t, row, 2), l.value("thickness", 0.0), 1e6);
        l["angle"] = kept(text(t, row, 3), l.value("angle", 0.0), 180.0 / 3.14159265358979323846);
        layers.push_back(l);
    }
    stack["layers"] = layers;
}

void MatterEditorDialog::selectStack(const QString& id)
{
    const int index = ui_->stackCombo->findText(id);
    if (index >= 0)
        ui_->stackCombo->setCurrentIndex(index);
}

void MatterEditorDialog::setRegionMaterial(int row, const QString& materialId)
{
    if (auto* c = qobject_cast<QComboBox*>(ui_->regionsTable->cellWidget(row, 3)))
        c->setCurrentText(materialId);
}

void MatterEditorDialog::setLayerRegion(int row, const QString& regionId)
{
    if (auto* c = qobject_cast<QComboBox*>(ui_->layersTable->cellWidget(row, 1)))
        c->setCurrentText(regionId);
}

void MatterEditorDialog::addLayer()
{
    QTableWidget* t = ui_->layersTable;
    const int at = t->currentRow() >= 0 ? t->currentRow() + 1 : t->rowCount();
    QStringList regionIds;
    for (const json& r : original_.value("regions", json::array()))
        regionIds << str(r, "id");
    const QString region = at > 0 ? text(t, at - 1, 1) : regionIds.value(0);
    QString id;
    for (int k = 0;; ++k) {
        id = region + QLatin1Char('.') + QString::number(k);
        bool used = false;
        for (int row = 0; row < t->rowCount(); ++row)
            used = used || text(t, row, 0) == id;
        if (!used)
            break;
    }
    t->insertRow(at);
    t->setItem(at, 0, cell(id));
    t->setCellWidget(at, 1, combo(regionIds, region));
    t->setItem(at, 2, cell(QStringLiteral("10")));
    t->setItem(at, 3, cell(QStringLiteral("0")));
}

void MatterEditorDialog::removeLayer(int row)
{
    if (row >= 0 && row < ui_->layersTable->rowCount())
        ui_->layersTable->removeRow(row);
}

void MatterEditorDialog::moveLayer(int row, int delta)
{
    QTableWidget* t = ui_->layersTable;
    const int to = row + delta;
    if (row < 0 || to < 0 || row >= t->rowCount() || to >= t->rowCount())
        return;
    captureLayers();
    json& layers = stacks_[static_cast<size_t>(currentStack_)]["layers"];
    std::swap(layers[static_cast<size_t>(row)], layers[static_cast<size_t>(to)]);
    fillLayers();
    t->setCurrentCell(to, 0);
}

void MatterEditorDialog::addField()
{
    QTableWidget* t = ui_->fieldsTable;
    const int row = t->rowCount();
    t->insertRow(row);
    QStringList regionIds, properties;
    for (const json& r : original_.value("regions", json::array()))
        regionIds << str(r, "id");
    for (const auto& p : resonant::materials::fieldProperties())
        properties << QString::fromStdString(p.key);
    t->setItem(row, 0, cell(QStringLiteral("field-%1").arg(row + 1)));
    t->setCellWidget(row, 1, combo(regionIds, regionIds.value(0)));
    t->setCellWidget(row, 2, combo(properties, QStringLiteral("mechanical.density")));
    t->setCellWidget(row, 3, combo({QStringLiteral("scalar"), QStringLiteral("symmetric3"), QStringLiteral("stiffness6"), QStringLiteral("coupling36")}, QStringLiteral("scalar")));
    t->setCellWidget(row, 4, combo({QStringLiteral("constant"), QStringLiteral("linear"), QStringLiteral("power-law"), QStringLiteral("exponential")}, QStringLiteral("constant")));
    for (int c = 5; c <= 12; ++c)
        t->setItem(row, c, cell(QString()));
    t->item(row, 7)->setText(QStringLiteral("2"));
    t->item(row, 8)->setText(QStringLiteral("0"));
    t->item(row, 9)->setText(QStringLiteral("1"));
    t->item(row, 10)->setText(QStringLiteral("1"));
}

void MatterEditorDialog::removeField(int row)
{
    if (row >= 0 && row < ui_->fieldsTable->rowCount())
        ui_->fieldsTable->removeRow(row);
}

void MatterEditorDialog::addProcess()
{
    QTableWidget* t = ui_->processesTable;
    const int row = t->rowCount();
    t->insertRow(row);
    QStringList kinds;
    for (const auto& k : resonant::matter::processKinds())
        kinds << QString::fromStdString(k.id);
    t->setItem(row, 0, cell(QStringLiteral("proc-%1").arg(row + 1)));
    t->setItem(row, 1, cell(QString()));
    t->setCellWidget(row, 2, combo(kinds, kinds.value(0)));
    t->setItem(row, 3, cell(QStringLiteral("{}")));
}

void MatterEditorDialog::removeProcess(int row)
{
    if (row >= 0 && row < ui_->processesTable->rowCount())
        ui_->processesTable->removeRow(row);
}

json MatterEditorDialog::edited(QString* error) const
{
    const auto fail = [&](const QString& why) {
        if (error)
            *error = why;
        return json();
    };
    json a = clean();
    // Regions: names, roles, which library material, class, process.
    const QTableWidget* t = ui_->regionsTable;
    for (int row = 0; row < t->rowCount(); ++row)
        for (json& r : a["regions"])
            if (str(r, "id") == text(t, row, 0)) {
                // Only what the table changed.
                const auto set = [&](const char* key, const QString& value) {
                    if (value == str(r, key))
                        return;
                    if (value.isEmpty())
                        r.erase(key);
                    else
                        r[key] = value.toStdString();
                };
                set("name", text(t, row, 1));
                set("role", text(t, row, 2));
                set("materialId", text(t, row, 3));
                set("materialClass", text(t, row, 4));
                set("process", text(t, row, 5));
            }
    // Stacks (the current table included).
    const_cast<MatterEditorDialog*>(this)->captureLayers();
    a["stacks"] = stacks_;
    // Interface parameters: a changed value needs a source.
    t = ui_->interfacesTable;
    for (int row = 0; row < t->rowCount(); ++row)
        for (json& in : a["interfaces"])
            if (str(in, "id") == text(t, row, 0))
                for (json& m : in["models"])
                    if (str(m, "kind") == text(t, row, 1)) {
                        json& p = m["parameters"][text(t, row, 2).toStdString()];
                        bool ok = false;
                        text(t, row, 3).toDouble(&ok);
                        if (!ok)
                            return fail(tr("The %1 of %2 is not a number.").arg(text(t, row, 2), text(t, row, 0)));
                        const double v = kept(text(t, row, 3), p.value("value", 0.0));
                        const QString source = text(t, row, 5);
                        if (std::abs(v - p.value("value", 0.0)) > 1e-12 * std::max(1.0, std::abs(v)) && source == str(p, "source"))
                            return fail(tr("The %1 of %2 changed: give its source.").arg(text(t, row, 2), text(t, row, 0)));
                        p["value"] = v;
                        p["source"] = source.toStdString();
                    }
    // Material fields.
    t = ui_->fieldsTable;
    json fields = json::array();
    const json before = a.value("materialFields", json::array());
    for (int row = 0; row < t->rowCount(); ++row) {
        json f = json::object();
        for (const json& old : before)
            if (str(old, "id") == text(t, row, 0))
                f = old;
        if (str(f, "form") == QLatin1String("sampled")) {
            fields.push_back(f);  // kept as it is
            continue;
        }
        bool ok0 = true, ok1 = true;
        auto v0 = numbers(text(t, row, 5), &ok0), v1 = numbers(text(t, row, 6), &ok1);
        if (text(t, row, 5) == joined(f.value("value0", json::array())))
            v0 = f.value("value0", std::vector<double>());
        if (text(t, row, 6) == joined(f.value("value1", json::array())))
            v1 = f.value("value1", std::vector<double>());
        if (!ok0 || !ok1 || v0.empty())
            return fail(tr("The field %1 needs its components as numbers (value at q0; and at q1 unless constant).").arg(text(t, row, 0)));
        f["id"] = text(t, row, 0).toStdString();
        f["region"] = text(t, row, 1).toStdString();
        f["property"] = text(t, row, 2).toStdString();
        f["rank"] = text(t, row, 3).toStdString();
        f["form"] = "analytic";
        f["profile"] = text(t, row, 4).toStdString();
        f["value0"] = v0;
        if (!v1.empty())
            f["value1"] = v1;
        else
            f.erase("value1");
        f["coordinate"] = text(t, row, 7).toInt();
        f["q0"] = kept(text(t, row, 8), f.value("q0", 0.0));
        f["q1"] = kept(text(t, row, 9), f.value("q1", 1.0));
        f["exponent"] = kept(text(t, row, 10), f.value("exponent", 1.0));
        f["source"] = text(t, row, 11).isEmpty() ? std::string("analytic") : text(t, row, 11).toStdString();
        f["provenance"] = text(t, row, 12).isEmpty() ? std::string("unstated") : text(t, row, 12).toStdString();
        fields.push_back(f);
    }
    if (fields.empty())
        a.erase("materialFields");
    else
        a["materialFields"] = fields;
    // Function assignments.
    t = ui_->functionsTable;
    for (int row = 0; row < t->rowCount(); ++row)
        for (json& f : a["functions"])
            if (str(f, "id") == text(t, row, 0)) {
                json regions = json::array();
                for (const QString& r : text(t, row, 3).split(QLatin1Char(' '), Qt::SkipEmptyParts))
                    regions.push_back(r.toStdString());
                f["regions"] = regions;
            }
    // Processes.
    t = ui_->processesTable;
    json processes = json::array();
    const json oldProcesses = a.value("processes", json::array());
    for (int row = 0; row < t->rowCount(); ++row) {
        json p = json::object();
        for (const json& old : oldProcesses)
            if (str(old, "id") == text(t, row, 0))
                p = old;
        json constraints;
        try {
            constraints = json::parse(text(t, row, 3).toStdString());
        } catch (const std::exception&) {
            return fail(tr("The constraints of %1 are not JSON.").arg(text(t, row, 0)));
        }
        p["id"] = text(t, row, 0).toStdString();
        p["name"] = text(t, row, 1).toStdString();
        p["kind"] = text(t, row, 2).toStdString();
        if (constraints != p.value("constraints", json::object()))
            p["constraints"] = constraints;
        if (!p.contains("parameters"))
            p["parameters"] = json::object();
        processes.push_back(p);
    }
    a["processes"] = processes;
    return a;
}

QString MatterEditorDialog::apply()
{
    QString error;
    const json doc = edited(&error);
    if (!error.isEmpty()) {
        ui_->messageLabel->setText(tr("Not applied: %1").arg(error));
        return error;
    }
    const QString changes = describe(normalized(clean()), normalized(doc));
    if (changes.isEmpty()) {
        ui_->messageLabel->setText(tr("Nothing to apply: no change."));
        return {};
    }
    const QString description = tr("Matter: edit %1 - %2").arg(str(doc, "name").isEmpty() ? id_ : str(doc, "name"), changes);
    auto r = controller_.setArchitecture(doc, description);
    if (!r) {
        ui_->messageLabel->setText(tr("Not applied (nothing changed): %1").arg(QString::fromStdString(r.message())));
        return QString::fromStdString(r.message());
    }
    lastDescription_ = description;
    load(id_);
    ui_->messageLabel->setText(tr("Applied as one revision: %1. Edit > Undo reverts it.").arg(changes));
    return {};
}
