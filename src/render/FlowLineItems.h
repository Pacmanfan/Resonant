// Flow lines as render line items (REQ-CHAT-20261128-017, RES-VIS-034): every segment of every
// streamline, pathline or streakline, coloured through a colour scale by the speed or the time of
// flight at its start, or in one colour - drawn by the line layer like any marker line.
#pragma once

#include "Layers.h"

#include "visualization/ColorMap.h"
#include "visualization/FlowLines.h"

#include <optional>
#include <vector>

namespace resonant::render {

enum class FlowColour { Speed, TimeOfFlight };

std::vector<LineItem> flowLineItems(const visualization::FlowLineSet& lines, const visualization::ColorScale& resolved,
                                    const visualization::ColorMap& map, FlowColour by = FlowColour::Speed,
                                    std::optional<Eigen::Vector4f> constant = std::nullopt);

}  // namespace resonant::render
