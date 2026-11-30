// Tensor glyphs drawn (REQ-CHAT-20261128-019, RES-VIS-041): an ellipsoid is long along its large
// principal axis and short along the small one, and tension and compression take the two ends
// of the diverging map.
#include "VisualizationRenderFixture.h"

#include "render/TensorGlyphLayer.h"

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

class TensorGlyphRender : public VisualizationRender {};

TEST_F(TensorGlyphRender, AnEllipsoidFollowsItsAxesAndSigns)
{
    auto* layer = add<render::TensorGlyphLayer>();
    ASSERT_NE(layer, nullptr);
    vis::TensorGlyphSet set;
    vis::TensorGlyph g;
    g.centre = Vec3::Zero();
    g.axes = Eigen::Matrix3d::Identity();
    g.values = Vec3(2.0, 1.0, -0.5);  // tension along x, compression along z
    g.radii = Vec3(0.8, 0.4, 0.2);
    set.glyphs = {g};
    set.largest = 2.0;
    ASSERT_TRUE(layer->setGlyphs(set));
    ASSERT_TRUE(layer->setScale(2.0, *vis::findColorMap("blue-white-red")));
    draw();
    EXPECT_FALSE(isBackground(at(Vec3(0.7, 0, 0))));   // along the long axis
    EXPECT_TRUE(isBackground(at(Vec3(0, 0.55, 0))));   // beyond the middle axis
    EXPECT_FALSE(isBackground(at(Vec3(0, 0.3, 0))));
    // Near the x tip the normal component is the tension (red end); seen from above the top is
    // near the z axis, compression (blue end).
    const QColor tip = at(Vec3(0.75, 0, 0)), top = at(Vec3(0, 0, 0.2));
    EXPECT_GT(tip.red(), tip.blue());
    EXPECT_GT(top.blue(), top.red());
}
