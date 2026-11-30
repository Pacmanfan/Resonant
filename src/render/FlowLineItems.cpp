#include "FlowLineItems.h"

namespace resonant::render {

std::vector<LineItem> flowLineItems(const visualization::FlowLineSet& set, const visualization::ColorScale& scale, const visualization::ColorMap& map,
                                    FlowColour by, std::optional<Eigen::Vector4f> constant)
{
    std::vector<LineItem> items;
    for (const visualization::FlowLine& line : set.lines)
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            LineItem item;
            item.from = line.points[i - 1];
            item.to = line.points[i];
            if (constant) {
                item.color = *constant;
            } else {
                const double value = by == FlowColour::Speed ? line.speed[i - 1] : line.timeOfFlight[i - 1];
                const auto c = visualization::colorOf(scale, map, value);
                if (!c)
                    continue;  // outside the scale's thresholds: not drawn
                item.color = Eigen::Vector4f(static_cast<float>((*c)[0]), static_cast<float>((*c)[1]), static_cast<float>((*c)[2]), static_cast<float>((*c)[3]));
            }
            items.push_back(item);
        }
    return items;
}

}  // namespace resonant::render
