// The Matter editor (REQ-CHAT-20261128-008, RES-FAM-027) in the real main window: a layer, a
// region's material reference, an interface parameter, a material field, a process and a
// function assignment edited; each Apply one revision (undoable, described, in the audit
// trail); the library's materials never changed; a changed interface value refused without
// its source; an invalid field refused with nothing applied.
#include "DocumentController.h"
#include "MainWindow.h"
#include "MatterController.h"
#include "MatterEditorDialog.h"
#include "MatterPanel.h"
#include "matter/MatterArchitecture.h"
#include "project/ProjectSerializer.h"
#include "services/Session.h"

#include <QComboBox>
#include <QTableWidget>
#include <QTest>

#include <gtest/gtest.h>

#include <filesystem>
#include <random>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

class MatterEditorTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        std::random_device rd;
        dir_ = fs::temp_directory_path() / ("resonant-mattereditor-" + std::to_string(rd()));
        fs::create_directories(dir_);
        const std::string file = "b-energy-converter.resonant";
        fs::copy_file(fs::path(RESONANT_SOURCE_DIR) / "examples" / "matter" / file, dir_ / file);
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        ASSERT_TRUE(window_->openProjectFile(QString::fromStdString((dir_ / file).string())).ok());
        window_->matterPanel().selectArchitecture("arch-bonded");
        editor_ = window_->matterPanel().showEditor();
        ASSERT_NE(editor_, nullptr);
        library_ = libraryJson();
    }
    void TearDown() override
    {
        // The library's materials are never changed by the editor.
        EXPECT_EQ(libraryJson(), library_);
        window_->close();
        window_.reset();
        std::error_code ec;
        fs::remove_all(dir_, ec);
    }
    json libraryJson() const
    {
        json out = json::array();
        for (const auto& m : window_->controller().project().materials.materials())
            out.push_back(resonant::toJson(m));
        return out;
    }
    json architecture() const
    {
        auto w = resonant::matter::workspaceOf(window_->controller().project());
        return w.value().find("arch-bonded")->toJson();
    }
    int row(QTableWidget* t, int column, const QString& text) const
    {
        for (int r = 0; r < t->rowCount(); ++r)
            if (t->item(r, column) && t->item(r, column)->text() == text)
                return r;
        return -1;
    }
    fs::path dir_;
    std::unique_ptr<MainWindow> window_;
    MatterEditorDialog* editor_ = nullptr;
    json library_;
};

}  // namespace

TEST_F(MatterEditorTest, ALayerEditIsOneDescribedUndoableRevision)
{
    DocumentController& doc = window_->controller();
    const std::uint64_t before = doc.session().projectRevision();
    editor_->selectStack("st-beam");
    QTableWidget* layers = editor_->layersTable();
    const int pzt = row(layers, 0, "pzt.0");
    ASSERT_GE(pzt, 0);
    layers->item(pzt, 2)->setText("250");  // 200 um -> 250 um
    ASSERT_EQ(editor_->apply(), QString()) << editor_->message().toStdString();
    EXPECT_NEAR(architecture()["stacks"][0]["layers"][pzt]["thickness"].get<double>(), 250e-6, 1e-15);
    EXPECT_EQ(doc.session().projectRevision(), before + 1) << "one revision";
    const std::string undo = doc.commands().undoText();
    EXPECT_NE(undo.find("Matter: edit"), std::string::npos) << undo;
    EXPECT_NE(undo.find("thickness"), std::string::npos) << undo;
    // In the audit trail with the same description.
    resonant::services::AuditQuery q;
    q.operation = "MatterService.SetArchitecture";
    const auto audit = doc.session().audit(q);
    ASSERT_FALSE(audit.empty());
    // Undo restores it.
    doc.undo();
    EXPECT_NEAR(architecture()["stacks"][0]["layers"][pzt]["thickness"].get<double>(), 200e-6, 1e-15);
    // Applying nothing changes nothing.
    editor_->load("arch-bonded");
    const std::uint64_t now = doc.session().projectRevision();
    EXPECT_EQ(editor_->apply(), QString());
    EXPECT_EQ(doc.session().projectRevision(), now);
}

TEST_F(MatterEditorTest, ARegionRefersToAnotherLibraryMaterialAndTheLibraryStaysAsItWas)
{
    const int encapsulation = row(editor_->regionsTable(), 0, "encapsulation");
    ASSERT_GE(encapsulation, 0);
    editor_->setRegionMaterial(encapsulation, "mat-fam-epoxy");
    ASSERT_EQ(editor_->apply(), QString()) << editor_->message().toStdString();
    for (const json& r : architecture()["regions"])
        if (r["id"] == "encapsulation")
            EXPECT_EQ(r["materialId"], "mat-fam-epoxy");
    EXPECT_NE(editor_->lastDescription().indexOf("mat-fam-epoxy"), -1) << editor_->lastDescription().toStdString();
}

TEST_F(MatterEditorTest, AChangedInterfaceValueNeedsItsSource)
{
    QTableWidget* t = editor_->interfacesTable();
    int strength = -1;
    for (int r = 0; r < t->rowCount(); ++r)
        if (t->item(r, 0)->text() == "i-substrate-bond" && t->item(r, 2)->text() == "strength")
            strength = r;
    ASSERT_GE(strength, 0);
    const json before = architecture();
    t->item(strength, 3)->setText("25000000");
    EXPECT_NE(editor_->apply(), QString());
    EXPECT_TRUE(editor_->message().contains("give its source")) << editor_->message().toStdString();
    EXPECT_EQ(architecture(), before) << "nothing applied";
    t->item(strength, 5)->setText("a lap-shear test of our own bond (2026)");
    ASSERT_EQ(editor_->apply(), QString()) << editor_->message().toStdString();
    for (const json& in : architecture()["interfaces"])
        if (in["id"] == "i-substrate-bond")
            EXPECT_DOUBLE_EQ(in["models"][0]["parameters"]["strength"]["value"].get<double>(), 25e6);
}

TEST_F(MatterEditorTest, AnInvalidMaterialFieldIsRefusedAndNothingChanges)
{
    const json before = architecture();
    editor_->addField();
    QTableWidget* f = editor_->fieldsTable();
    const int r = f->rowCount() - 1;
    f->item(r, 5)->setText("-5");  // a negative density
    EXPECT_NE(editor_->apply(), QString());
    EXPECT_TRUE(editor_->message().contains("Not applied")) << editor_->message().toStdString();
    EXPECT_EQ(architecture(), before);
    // A valid graded density is accepted.
    f->item(r, 5)->setText("1500");
    qobject_cast<QComboBox*>(f->cellWidget(r, 1))->setCurrentText("encapsulation");
    ASSERT_EQ(editor_->apply(), QString()) << editor_->message().toStdString();
    ASSERT_TRUE(architecture().contains("materialFields"));
    EXPECT_EQ(architecture()["materialFields"].size(), 1u);
}

TEST_F(MatterEditorTest, LayersProcessesAndFunctionAssignments)
{
    editor_->selectStack("st-beam");
    QTableWidget* layers = editor_->layersTable();
    const int count = layers->rowCount();
    layers->setCurrentCell(count - 1, 0);
    editor_->addLayer();  // above the encapsulation, of the same region
    ASSERT_EQ(layers->rowCount(), count + 1);
    editor_->moveLayer(count, -1);  // now below it
    editor_->addProcess();
    QTableWidget* p = editor_->processesTable();
    p->item(p->rowCount() - 1, 1)->setText("Spray coating");
    p->item(p->rowCount() - 1, 3)->setText("{\"minLayerThickness\": 1e-6, \"source\": \"illustrative\"}");
    QTableWidget* fn = editor_->functionsTable();
    ASSERT_GT(fn->rowCount(), 0);
    fn->item(0, 3)->setText("pzt");
    ASSERT_EQ(editor_->apply(), QString()) << editor_->message().toStdString();
    const json a = architecture();
    EXPECT_EQ(a["stacks"][0]["layers"].size(), static_cast<size_t>(count + 1));
    EXPECT_EQ(a["processes"].back()["name"], "Spray coating");
    EXPECT_EQ(a["functions"][0]["regions"], json::array({"pzt"}));
    // Constraints that are not JSON are refused.
    editor_->processesTable()->item(0, 3)->setText("{not json");
    EXPECT_NE(editor_->apply(), QString());
}
