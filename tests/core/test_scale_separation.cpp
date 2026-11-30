// The validity of a homogenized description (REQ-CHAT-20261128-102, RES-FAM-045): each
// criterion of the scale-separation assessment with its ratio, thresholds and status.
#include "matter/ScaleSeparation.h"

#include <gtest/gtest.h>

using namespace resonant::matter;

TEST(ScaleSeparation, AStaticPeriodicStructureOfManyCellsIsValid)
{
    ScaleInputs in;
    in.cellSize = 1e-3;
    in.componentSize = 20e-3;
    in.periodic = true;
    const ScaleAssessment a = assessScaleSeparation(in);
    EXPECT_EQ(a.verdict, "valid");
    ASSERT_NE(a.criterion("component"), nullptr);
    EXPECT_NEAR(*a.criterion("component")->value, 20.0, 1e-12);
    EXPECT_EQ(a.criterion("component")->status, "satisfied");
    EXPECT_EQ(a.criterion("wavelength")->status, "satisfied");
    // Even a valid assessment says what an infinite periodic model leaves out.
    ASSERT_FALSE(a.notes.empty());
    EXPECT_NE(a.notes.back().find("finite"), std::string::npos);
    // Nothing can be assessed without the cell size.
    EXPECT_EQ(assessScaleSeparation(ScaleInputs{}).verdict, "not-assessed");
}

TEST(ScaleSeparation, TheWavelengthAgainstTheCell)
{
    // 10 kHz at 5000 m/s: a wavelength of 0.5 m.
    ScaleInputs in;
    in.componentSize = 10.0;
    in.frequency = 1e4;
    in.waveSpeed = 5000.0;
    in.firstResonance = 1e6;
    in.cellSize = 1e-3;   // lambda / a = 500
    EXPECT_EQ(assessScaleSeparation(in).criterion("wavelength")->status, "satisfied");
    EXPECT_EQ(assessScaleSeparation(in).verdict, "valid");
    in.cellSize = 0.1;    // 5: dispersion begins
    EXPECT_EQ(assessScaleSeparation(in).criterion("wavelength")->status, "marginal");
    EXPECT_NEAR(*assessScaleSeparation(in).criterion("wavelength")->value, 5.0, 1e-12);
    EXPECT_EQ(assessScaleSeparation(in).verdict, "marginal");
    in.cellSize = 0.2;    // 2.5: the wave resolves the cell
    const ScaleAssessment bragg = assessScaleSeparation(in);
    EXPECT_EQ(bragg.criterion("wavelength")->status, "violated");
    EXPECT_NE(bragg.criterion("wavelength")->message.find("lambda = 2a"), std::string::npos);
    EXPECT_EQ(bragg.verdict, "invalid");
    // A frequency without a wave speed: the wavelength is not known, and that is said.
    in.cellSize = 1e-3;
    in.waveSpeed.reset();
    EXPECT_EQ(assessScaleSeparation(in).criterion("wavelength")->status, "not-assessed");
    EXPECT_EQ(assessScaleSeparation(in).verdict, "not-assessed");
}

TEST(ScaleSeparation, HomogenizationIsNotAssumedValidNearAResonanceOfTheCell)
{
    ScaleInputs in;
    in.cellSize = 1e-3;
    in.componentSize = 0.1;
    in.frequency = 900.0;
    in.waveSpeed = 3000.0;  // lambda / a = 3333: the wavelength alone would allow it
    in.firstResonance = 1000.0;
    const ScaleAssessment near = assessScaleSeparation(in);
    EXPECT_EQ(near.criterion("wavelength")->status, "satisfied");
    EXPECT_EQ(near.criterion("resonance")->status, "violated");
    EXPECT_NE(near.criterion("resonance")->message.find("does not apply"), std::string::npos);
    EXPECT_EQ(near.verdict, "invalid");
    in.frequency = 500.0;
    EXPECT_EQ(assessScaleSeparation(in).criterion("resonance")->status, "marginal");
    in.frequency = 200.0;
    EXPECT_EQ(assessScaleSeparation(in).criterion("resonance")->status, "satisfied");
    EXPECT_EQ(assessScaleSeparation(in).verdict, "valid");
    // The resonance not known: the validity is not established, whatever the wavelength.
    in.firstResonance.reset();
    const ScaleAssessment unknown = assessScaleSeparation(in);
    EXPECT_EQ(unknown.criterion("resonance")->status, "not-assessed");
    EXPECT_EQ(unknown.verdict, "not-assessed");
}

TEST(ScaleSeparation, FewCellsGradingContrastAnisotropyAndPeriodicity)
{
    ScaleInputs in;
    in.cellSize = 2e-3;
    in.componentSize = 6e-3;  // three cells
    const ScaleAssessment few = assessScaleSeparation(in);
    EXPECT_EQ(few.criterion("component")->status, "violated");
    EXPECT_EQ(few.verdict, "invalid");
    // The share of cells at a surface: 1 - (n - 2) / n in one dimension, 1 - prod (n - 2) / prod n in several.
    EXPECT_NEAR(surfaceCellShare({5}), 0.4, 1e-12);
    EXPECT_NEAR(surfaceCellShare({4, 4, 4}), 1.0 - 8.0 / 64.0, 1e-12);
    EXPECT_NEAR(surfaceCellShare({2}), 1.0, 1e-12);
    EXPECT_NEAR(surfaceCellShare({100, 100, 100}), 1.0 - 0.98 * 0.98 * 0.98, 1e-12);

    in.componentSize = 0.1;
    in.gradingLength = 4e-3;  // the properties change by their own size over two cells
    EXPECT_EQ(assessScaleSeparation(in).criterion("grading")->status, "violated");
    in.gradingLength = 10e-3;
    EXPECT_EQ(assessScaleSeparation(in).criterion("grading")->status, "marginal");
    in.gradingLength = 1.0;
    EXPECT_EQ(assessScaleSeparation(in).criterion("grading")->status, "satisfied");

    in.contrast = 1e4;
    EXPECT_EQ(assessScaleSeparation(in).criterion("contrast")->status, "marginal");
    EXPECT_NE(assessScaleSeparation(in).criterion("contrast")->message.find("connectivity"), std::string::npos);
    in.contrast = 5.0;
    in.anisotropy = 3.0;
    const ScaleAssessment anisotropic = assessScaleSeparation(in);
    EXPECT_EQ(anisotropic.criterion("anisotropy")->status, "information");
    EXPECT_NE(anisotropic.criterion("anisotropy")->message.find("tensor"), std::string::npos);
    EXPECT_EQ(anisotropic.verdict, "valid");  // information does not decide the validity
    in.periodic = false;
    EXPECT_EQ(assessScaleSeparation(in).criterion("periodicity")->status, "marginal");
    EXPECT_EQ(assessScaleSeparation(in).verdict, "marginal");
    // Every criterion states its thresholds in the report.
    const nlohmann::json j = assessScaleSeparation(in).toJson();
    EXPECT_EQ(j["criteria"][1]["satisfiedFrom"], 10.0);
    EXPECT_EQ(j["criteria"][1]["violatedBelow"], 4.0);
}
