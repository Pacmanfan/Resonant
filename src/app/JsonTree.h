// A JSON result in a two-column tree (REQ-CHAT-20261128-178): sections at the top, objects and short
// arrays opened into their entries (an entry named by its id, node, coupling, channel, port, interface,
// from or name), long number arrays summarized as their count. For the studios' inspectors and analyses.
#pragma once

#include <nlohmann/json.hpp>

class QTreeWidget;

void fillJsonTree(QTreeWidget* tree, const nlohmann::json& value);
