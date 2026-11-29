// The application side of adaptive resonant systems (REQ-CHAT-20261128-131, RES-ADS-029):
// the Adaptive Systems panel's access to AdaptiveSystemsService through the GUI's own
// session. No physics and no control here.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>

#include <nlohmann/json.hpp>

class DocumentController;

class AdaptiveController : public QObject {
    Q_OBJECT
public:
    explicit AdaptiveController(DocumentController* document, QObject* parent = nullptr);

    // The catalog of study kinds (each with a runnable example), components and limitations.
    nlohmann::json catalog() const;
    // The studies stored in the project.
    nlohmann::json studies() const;
    // Runs a study in the calling thread and returns its result (the models are lumped; the
    // reference study at full depth takes about a minute).
    resonant::Result<nlohmann::json> run(const nlohmann::json& study);
    // Stores the study in the project (one undoable step); the study needs an id.
    resonant::Result<QString> save(const nlohmann::json& study);
    resonant::Result<QString> remove(const QString& id);

signals:
    void modelChanged();

private:
    DocumentController* document_;
};
