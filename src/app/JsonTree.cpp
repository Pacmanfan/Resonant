#include "JsonTree.h"

#include <QObject>
#include <QTreeWidget>

#include <algorithm>
#include <cmath>

using nlohmann::json;

namespace {

QString number(double v) { return std::isfinite(v) ? QString::number(v, 'g', 6) : QStringLiteral("-"); }

// `item` takes `value`: its text, or its children.
void addJson(QTreeWidgetItem* item, const QString& key, const json& value, int depth)
{
    item->setText(0, key);
    if (value.is_object()) {
        for (const auto& [k, v] : value.items())
            addJson(new QTreeWidgetItem(item), QString::fromStdString(k), v, depth + 1);
    } else if (value.is_array()) {
        const bool numbers = !value.empty() && std::all_of(value.begin(), value.end(), [](const json& x) { return x.is_number() || x.is_null(); });
        if (numbers && value.size() > 3) {
            item->setText(1, QObject::tr("[%1 values]").arg(value.size()));
        } else if (value.size() > 60) {
            item->setText(1, QObject::tr("[%1 entries]").arg(value.size()));
        } else {
            int i = 0;
            for (const auto& v : value) {
                QString label = QString::number(i++);
                if (v.is_object())
                    for (const char* k : {"id", "node", "coupling", "channel", "port", "interface", "from", "name", "property"})
                        if (v.contains(k) && v[k].is_string()) {
                            label = QString::fromStdString(v[k].get<std::string>());
                            break;
                        }
                addJson(new QTreeWidgetItem(item), label, v, depth + 1);
            }
        }
    } else if (value.is_string()) {
        item->setText(1, QString::fromStdString(value.get<std::string>()));
    } else if (value.is_number()) {
        item->setText(1, number(value.get<double>()));
    } else if (value.is_boolean()) {
        item->setText(1, value.get<bool>() ? QStringLiteral("yes") : QStringLiteral("no"));
    } else {
        item->setText(1, QStringLiteral("-"));
    }
    item->setExpanded(depth < 1);
}

}  // namespace

void fillJsonTree(QTreeWidget* tree, const json& value)
{
    tree->clear();
    if (!value.is_object())
        return;
    for (const auto& [k, v] : value.items())
        addJson(new QTreeWidgetItem(tree), QString::fromStdString(k), v, 0);
    tree->resizeColumnToContents(0);
}
