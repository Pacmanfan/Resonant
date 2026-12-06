// The reference catalogue of optical materials (REQ-CHAT-20261206-002, RES-COPT-007): see the header.
// The coefficients and tables are those of the refractiveindex.info database (public domain, CC0),
// file by file as named in each entry's `dataset`; the tables are cut to the wavelengths the
// demonstrations use (about 0.25-2 um).
#include "optics/OpticalMaterialData.h"

#include "materials/Material.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {

// {lambda um, n, k}: 27 rows, 0.30996-1.7712 um
const std::vector<std::array<double, 3>> aluminiumRakic = {
    {0.30996, 0.28003, 3.7081}, {0.32628, 0.31474, 3.9165}, {0.36466, 0.39877, 4.3957}, {0.41328, 0.52135, 5.0008},
    {0.4428, 0.6079, 5.3676}, {0.47687, 0.7278, 5.7781}, {0.5166, 0.8734, 6.2418}, {0.56357, 1.0728, 6.7839},
    {0.61993, 1.366, 7.4052}, {0.65225, 1.5724, 7.7354}, {0.68881, 1.8301, 8.0601}, {0.72932, 2.1606, 8.3565},
    {0.77491, 2.6154, 8.4914}, {0.79478, 2.7675, 8.3866}, {0.81569, 2.7668, 8.2573}, {0.83774, 2.6945, 8.1878},
    {0.88561, 2.2802, 8.1134}, {0.91166, 1.9739, 8.3058}, {0.93928, 1.6784, 8.597}, {0.96863, 1.4867, 9.0655},
    {0.99988, 1.4359, 9.4939}, {1.0332, 1.3998, 9.8914}, {1.1271, 1.3281, 10.969}, {1.2399, 1.3157, 12.245},
    {1.3776, 1.3899, 13.784}, {1.5498, 1.5782, 15.656}, {1.7712, 1.9205, 17.991},
};
// {lambda um, n, k}: 35 rows, 0.2551-1.937 um
const std::vector<std::array<double, 3>> goldJohnsonChristy = {
    {0.2551, 1.33, 1.688}, {0.2616, 1.35, 1.749}, {0.2689, 1.38, 1.803}, {0.2761, 1.43, 1.847}, {0.2844, 1.47, 1.869},
    {0.2924, 1.49, 1.878}, {0.3009, 1.53, 1.889}, {0.3107, 1.53, 1.893}, {0.3204, 1.54, 1.898}, {0.3315, 1.48, 1.883},
    {0.3425, 1.48, 1.871}, {0.3542, 1.5, 1.866}, {0.3679, 1.48, 1.895}, {0.3815, 1.46, 1.933}, {0.3974, 1.47, 1.952},
    {0.4133, 1.46, 1.958}, {0.4305, 1.45, 1.948}, {0.4509, 1.38, 1.914}, {0.4714, 1.31, 1.849}, {0.4959, 1.04, 1.833},
    {0.5209, 0.62, 2.081}, {0.5486, 0.43, 2.455}, {0.5821, 0.29, 2.863}, {0.6168, 0.21, 3.272}, {0.6595, 0.14, 3.697},
    {0.7045, 0.13, 4.103}, {0.756, 0.14, 4.542}, {0.8211, 0.16, 5.083}, {0.892, 0.17, 5.663}, {0.984, 0.22, 6.35},
    {1.088, 0.27, 7.15}, {1.216, 0.35, 8.145}, {1.393, 0.43, 9.519}, {1.61, 0.56, 11.21}, {1.937, 0.92, 13.78},
};
// {lambda um, n, k}: 91 rows, 0.2-2.0 um
const std::vector<std::array<double, 3>> stainlessKarlsson = {
    {0.2, 1.1205, 1.5667}, {0.22, 1.1683, 1.6653}, {0.24, 1.2155, 1.768}, {0.26, 1.2614, 1.8785},
    {0.28, 1.3009, 2.0018}, {0.3, 1.3241, 2.1379}, {0.32, 1.3575, 2.2793}, {0.34, 1.395, 2.4165},
    {0.36, 1.4354, 2.5447}, {0.38, 1.4786, 2.6681}, {0.4, 1.5249, 2.7925}, {0.42, 1.5762, 2.924},
    {0.44, 1.6386, 3.0555}, {0.46, 1.7169, 3.1785}, {0.48, 1.7921, 3.2933}, {0.5, 1.8636, 3.401},
    {0.52, 1.9349, 3.5072}, {0.54, 2.0072, 3.6166}, {0.56, 2.0807, 3.7298}, {0.58, 2.1557, 3.8451},
    {0.6, 2.2325, 3.9594}, {0.62, 2.3122, 4.0504}, {0.64, 2.3962, 4.1378}, {0.66, 2.4839, 4.2261},
    {0.68, 2.5731, 4.3155}, {0.7, 2.6617, 4.4066}, {0.72, 2.7486, 4.5036}, {0.74, 2.8331, 4.5851},
    {0.76, 2.9143, 4.6435}, {0.78, 2.9915, 4.7009}, {0.8, 3.0655, 4.7583}, {0.82, 3.1374, 4.816},
    {0.84, 3.2096, 4.8744}, {0.86, 3.2883, 4.936}, {0.88, 3.3564, 4.9894}, {0.9, 3.418, 5.0253},
    {0.92, 3.4782, 5.0605}, {0.94, 3.5383, 5.0956}, {0.96, 3.5995, 5.131}, {0.98, 3.658, 5.1672},
    {1.0, 3.7005, 5.2097}, {1.02, 3.7415, 5.2505}, {1.04, 3.782, 5.2893}, {1.06, 3.822, 5.3277}, {1.08, 3.861, 5.366},
    {1.1, 3.8973, 5.4046}, {1.12, 3.9279, 5.4441}, {1.14, 3.9615, 5.4942}, {1.16, 3.9968, 5.5463},
    {1.18, 4.0326, 5.5958}, {1.2, 4.0685, 5.6451}, {1.22, 4.1043, 5.6946}, {1.24, 4.1397, 5.7452},
    {1.26, 4.1751, 5.8022}, {1.28, 4.211, 5.8669}, {1.3, 4.2476, 5.9162}, {1.32, 4.2852, 5.9638},
    {1.34, 4.3234, 6.0109}, {1.36, 4.3619, 6.0583}, {1.38, 4.4004, 6.1066}, {1.4, 4.4388, 6.156},
    {1.42, 4.4769, 6.2055}, {1.44, 4.5146, 6.2539}, {1.46, 4.5519, 6.3011}, {1.48, 4.5888, 6.3474},
    {1.5, 4.6253, 6.3931}, {1.52, 4.6615, 6.4382}, {1.54, 4.6975, 6.4828}, {1.56, 4.7334, 6.5268},
    {1.58, 4.7692, 6.5704}, {1.6, 4.8048, 6.6135}, {1.62, 4.84, 6.6562}, {1.64, 4.8744, 6.6985},
    {1.66, 4.9076, 6.7405}, {1.68, 4.9392, 6.7822}, {1.7, 4.9689, 6.8236}, {1.72, 4.9969, 6.8647},
    {1.74, 5.0234, 6.9057}, {1.76, 5.049, 6.9464}, {1.78, 5.074, 6.9869}, {1.8, 5.0988, 7.0273},
    {1.82, 5.1239, 7.0675}, {1.84, 5.1493, 7.1076}, {1.86, 5.1749, 7.1476}, {1.88, 5.2008, 7.1876},
    {1.9, 5.227, 7.2277}, {1.92, 5.2534, 7.2679}, {1.94, 5.2799, 7.3084}, {1.96, 5.3065, 7.3494},
    {1.98, 5.333, 7.3911}, {2.0, 5.3593, 7.4336},
};
// {lambda um, k}: 25 rows, 0.3-2.5 um
const std::vector<std::array<double, 2>> nbk7K = {
    {0.3, 2.8607e-06}, {0.31, 1.3679e-06}, {0.32, 6.6608e-07}, {0.334, 2.6415e-07}, {0.35, 9.2894e-08},
    {0.365, 3.4191e-08}, {0.37, 2.7405e-08}, {0.38, 2.074e-08}, {0.39, 1.3731e-08}, {0.4, 1.0227e-08},
    {0.405, 9.0558e-09}, {0.42, 9.3912e-09}, {0.436, 1.1147e-08}, {0.46, 1.0286e-08}, {0.5, 9.5781e-09},
    {0.546, 6.9658e-09}, {0.58, 9.2541e-09}, {0.62, 1.1877e-08}, {0.66, 1.2643e-08}, {0.7, 8.9305e-09},
    {1.06, 1.0137e-08}, {1.53, 9.839e-08}, {1.97, 1.0933e-06}, {2.325, 4.2911e-06}, {2.5, 8.13e-06},
};
// {lambda um, k}: 196 rows, 0.25-1.6 um
const std::vector<std::array<double, 2>> borofloatK = {
    {0.25, 4.374e-05}, {0.252, 4.098e-05}, {0.254, 3.857e-05}, {0.256, 3.619e-05}, {0.258, 3.366e-05},
    {0.26, 3.134e-05}, {0.262, 2.898e-05}, {0.264, 2.642e-05}, {0.266, 2.41e-05}, {0.268, 2.185e-05},
    {0.27, 1.971e-05}, {0.272, 1.766e-05}, {0.274, 1.574e-05}, {0.276, 1.396e-05}, {0.278, 1.228e-05},
    {0.28, 1.079e-05}, {0.282, 9.479e-06}, {0.284, 8.33e-06}, {0.286, 7.289e-06}, {0.288, 6.38e-06},
    {0.29, 5.552e-06}, {0.292, 4.798e-06}, {0.294, 4.138e-06}, {0.296, 3.576e-06}, {0.298, 3.101e-06},
    {0.3, 2.682e-06}, {0.302, 2.42e-06}, {0.304, 2.094e-06}, {0.306, 1.813e-06}, {0.308, 1.565e-06},
    {0.31, 1.345e-06}, {0.312, 1.157e-06}, {0.314, 9.978e-07}, {0.316, 8.61e-07}, {0.318, 7.443e-07},
    {0.32, 6.407e-07}, {0.322, 5.5e-07}, {0.324, 4.727e-07}, {0.326, 4.078e-07}, {0.328, 3.521e-07},
    {0.33, 3.049e-07}, {0.332, 2.647e-07}, {0.334, 2.292e-07}, {0.336, 1.982e-07}, {0.338, 1.718e-07},
    {0.34, 1.497e-07}, {0.342, 1.308e-07}, {0.344, 1.146e-07}, {0.346, 1.008e-07}, {0.348, 8.942e-08},
    {0.35, 7.998e-08}, {0.352, 7.192e-08}, {0.354, 6.491e-08}, {0.356, 5.871e-08}, {0.358, 5.319e-08},
    {0.36, 4.836e-08}, {0.362, 4.44e-08}, {0.364, 4.159e-08}, {0.366, 4.003e-08}, {0.368, 3.973e-08},
    {0.37, 4.086e-08}, {0.372, 4.376e-08}, {0.374, 4.781e-08}, {0.376, 5.117e-08}, {0.378, 5.252e-08},
    {0.38, 5.201e-08}, {0.382, 4.803e-08}, {0.384, 4.312e-08}, {0.386, 3.736e-08}, {0.388, 3.193e-08},
    {0.39, 3.143e-08}, {0.392, 3.237e-08}, {0.394, 3.26e-08}, {0.396, 3.254e-08}, {0.398, 3.293e-08},
    {0.4, 3.356e-08}, {0.41, 3.017e-08}, {0.42, 3.08e-08}, {0.43, 3.154e-08}, {0.44, 3.227e-08}, {0.45, 3.28e-08},
    {0.46, 3.291e-08}, {0.47, 3.235e-08}, {0.48, 3.098e-08}, {0.49, 2.891e-08}, {0.5, 2.621e-08}, {0.51, 2.303e-08},
    {0.52, 1.984e-08}, {0.53, 1.718e-08}, {0.54, 1.506e-08}, {0.55, 1.333e-08}, {0.56, 1.199e-08}, {0.57, 1.124e-08},
    {0.58, 1.131e-08}, {0.59, 1.189e-08}, {0.6, 1.254e-08}, {0.61, 1.323e-08}, {0.62, 1.4e-08}, {0.63, 1.494e-08},
    {0.64, 1.622e-08}, {0.65, 1.795e-08}, {0.66, 2.012e-08}, {0.67, 2.259e-08}, {0.68, 2.528e-08}, {0.69, 2.815e-08},
    {0.7, 3.117e-08}, {0.71, 3.434e-08}, {0.72, 3.765e-08}, {0.73, 4.112e-08}, {0.74, 4.477e-08}, {0.75, 4.859e-08},
    {0.76, 5.26e-08}, {0.77, 5.684e-08}, {0.78, 6.132e-08}, {0.79, 6.611e-08}, {0.8, 7.113e-08}, {0.81, 7.581e-08},
    {0.82, 7.912e-08}, {0.83, 7.953e-08}, {0.84, 7.7e-08}, {0.85, 7.348e-08}, {0.86, 7.111e-08}, {0.87, 7.067e-08},
    {0.88, 7.245e-08}, {0.89, 7.588e-08}, {0.9, 8.028e-08}, {0.91, 8.513e-08}, {0.92, 9.006e-08}, {0.93, 9.469e-08},
    {0.94, 9.876e-08}, {0.95, 1.024e-07}, {0.96, 1.06e-07}, {0.97, 1.095e-07}, {0.98, 1.129e-07}, {0.99, 1.161e-07},
    {1.0, 1.191e-07}, {1.01, 1.215e-07}, {1.02, 1.235e-07}, {1.03, 1.252e-07}, {1.04, 1.267e-07}, {1.05, 1.283e-07},
    {1.06, 1.299e-07}, {1.07, 1.313e-07}, {1.08, 1.325e-07}, {1.09, 1.334e-07}, {1.1, 1.339e-07}, {1.11, 1.342e-07},
    {1.12, 1.346e-07}, {1.13, 1.35e-07}, {1.14, 1.353e-07}, {1.15, 1.355e-07}, {1.16, 1.354e-07}, {1.17, 1.349e-07},
    {1.18, 1.343e-07}, {1.19, 1.336e-07}, {1.2, 1.329e-07}, {1.21, 1.324e-07}, {1.22, 1.319e-07}, {1.23, 1.312e-07},
    {1.24, 1.302e-07}, {1.25, 1.285e-07}, {1.26, 1.258e-07}, {1.27, 1.223e-07}, {1.28, 1.184e-07}, {1.29, 1.147e-07},
    {1.3, 1.114e-07}, {1.31, 1.09e-07}, {1.32, 1.111e-07}, {1.33, 1.256e-07}, {1.34, 1.409e-07}, {1.35, 1.486e-07},
    {1.36, 1.824e-07}, {1.37, 3.948e-07}, {1.38, 5.832e-07}, {1.39, 5.985e-07}, {1.4, 5.102e-07}, {1.41, 4.127e-07},
    {1.42, 3.39e-07}, {1.43, 2.748e-07}, {1.44, 2.272e-07}, {1.45, 1.94e-07}, {1.46, 1.669e-07}, {1.47, 1.463e-07},
    {1.48, 1.335e-07}, {1.49, 1.287e-07}, {1.5, 1.283e-07}, {1.51, 1.285e-07}, {1.52, 1.286e-07}, {1.53, 1.287e-07},
    {1.54, 1.289e-07}, {1.55, 1.294e-07}, {1.56, 1.303e-07}, {1.57, 1.317e-07}, {1.58, 1.33e-07}, {1.59, 1.335e-07},
    {1.6, 1.332e-07},
};


double interpolate(const std::vector<std::array<double, 2>>& t, double x)
{
    if (t.empty())
        return 0.0;
    if (x <= t.front()[0])
        return t.front()[1];
    if (x >= t.back()[0])
        return t.back()[1];
    const auto hi = std::lower_bound(t.begin(), t.end(), x, [](const auto& row, double v) { return row[0] < v; });
    const auto lo = hi - 1;
    const double s = (x - (*lo)[0]) / ((*hi)[0] - (*lo)[0]);
    return (*lo)[1] + s * ((*hi)[1] - (*lo)[1]);
}

ReferenceOpticalMaterial formula(std::string id, std::string name, std::string category, DispersionKind kind, std::vector<double> c, double minUm,
                                 double maxUm, std::string source, std::string dataset, std::string conditions,
                                 std::vector<std::array<double, 2>> k = {})
{
    ReferenceOpticalMaterial m;
    m.id = std::move(id);
    m.name = std::move(name);
    m.category = std::move(category);
    m.model.kind = kind;
    m.model.coefficients = std::move(c);
    m.model.k = std::move(k);
    m.model.minWavelength = minUm * 1e-6;
    m.model.maxWavelength = maxUm * 1e-6;
    m.source = std::move(source);
    m.dataset = std::move(dataset);
    m.conditions = std::move(conditions);
    return m;
}

ReferenceOpticalMaterial table(std::string id, std::string name, const std::vector<std::array<double, 3>>& nk, std::string source,
                               std::string dataset, std::string conditions)
{
    ReferenceOpticalMaterial m;
    m.id = std::move(id);
    m.name = std::move(name);
    m.category = "metal";
    m.model.kind = DispersionKind::TabulatedNK;
    m.model.nk = nk;
    m.model.minWavelength = nk.front()[0] * 1e-6;
    m.model.maxWavelength = nk.back()[0] * 1e-6;
    m.source = std::move(source);
    m.dataset = std::move(dataset);
    m.conditions = std::move(conditions);
    return m;
}

}  // namespace

std::complex<double> DispersionModel::index(double wavelength) const
{
    const double um = wavelength * 1e6;
    const double l2 = um * um;
    const auto& c = coefficients;
    double n = 1.0;
    switch (kind) {
    case DispersionKind::Constant:
        return {c.size() > 0 ? c[0] : 1.0, c.size() > 1 ? c[1] : 0.0};
    case DispersionKind::Sellmeier1:
    case DispersionKind::Sellmeier2: {
        double n2 = 1.0 + (c.empty() ? 0.0 : c[0]);
        for (std::size_t i = 1; i + 1 < c.size(); i += 2) {
            const double ci = kind == DispersionKind::Sellmeier1 ? c[i + 1] * c[i + 1] : c[i + 1];
            n2 += c[i] * l2 / (l2 - ci);
        }
        n = std::sqrt(std::max(n2, 0.0));
        break;
    }
    case DispersionKind::Gas6: {
        double nm1 = c.empty() ? 0.0 : c[0];
        for (std::size_t i = 1; i + 1 < c.size(); i += 2)
            nm1 += c[i] / (c[i + 1] - 1.0 / l2);
        n = 1.0 + nm1;
        break;
    }
    case DispersionKind::TabulatedNK: {
        if (nk.empty())
            return {1.0, 0.0};
        if (um <= nk.front()[0])
            return {nk.front()[1], nk.front()[2]};
        if (um >= nk.back()[0])
            return {nk.back()[1], nk.back()[2]};
        const auto hi = std::lower_bound(nk.begin(), nk.end(), um, [](const auto& row, double v) { return row[0] < v; });
        const auto lo = hi - 1;
        const double s = (um - (*lo)[0]) / ((*hi)[0] - (*lo)[0]);
        return {(*lo)[1] + s * ((*hi)[1] - (*lo)[1]), (*lo)[2] + s * ((*hi)[2] - (*lo)[2])};
    }
    }
    return {n, k.empty() ? 0.0 : interpolate(k, um)};
}

const std::vector<ReferenceOpticalMaterial>& referenceOpticalMaterials()
{
    static const std::vector<ReferenceOpticalMaterial> all = {
        formula("air", "Air (standard: dry, 15 degC, 101.325 kPa, 450 ppm CO2)", "gas", DispersionKind::Gas6,
                {0, 0.05792105, 238.0185, 0.00167917, 57.362}, 0.23, 1.690,
                "P. E. Ciddor, Refractive index of air: new equations for the visible and near infrared, Appl. Opt. 35, 1566-1573 (1996)",
                "refractiveindex.info: other/mixed gases/air/nk/Ciddor.yml", "15 degC, 101325 Pa"),
        formula("water", "Water (distilled)", "liquid", DispersionKind::Sellmeier2,
                {0, 5.684027565e-1, 5.101829712e-3, 1.726177391e-1, 1.821153936e-2, 2.086189578e-2, 2.620722293e-2, 1.130748688e-1,
                 1.069792721e1},
                0.182, 1.129,
                "M. Daimon and A. Masumura, Measurement of the refractive index of distilled water from the near-infrared region to the "
                "ultraviolet region, Appl. Opt. 46, 3811-3820 (2007)",
                "refractiveindex.info: main/H2O/nk/Daimon-20.0C.yml", "20.0 degC; absorption not modelled"),
        formula("fused-silica", "Fused silica (SiO2 glass)", "glass", DispersionKind::Sellmeier1,
                {0, 0.6961663, 0.0684043, 0.4079426, 0.1162414, 0.8974794, 9.896161}, 0.21, 6.7,
                "I. H. Malitson, Interspecimen comparison of the refractive index of fused silica, J. Opt. Soc. Am. 55, 1205-1208 (1965)",
                "refractiveindex.info: main/SiO2/nk/Malitson.yml", "20 degC; absorption not modelled"),
        formula("borosilicate", "Borosilicate glass (SCHOTT BOROFLOAT 33)", "glass", DispersionKind::Sellmeier1,
                {0.3542, 0.78657, 0.10856, 0.18285, 4.427}, 0.240, 1.55,
                "SCHOTT, BOROFLOAT 33 - Optical Properties (June 2021); Sellmeier fit of the data sheet by M. Polyanskiy",
                "refractiveindex.info: specs/schott/misc/BOROFLOAT33.yml", "room temperature", borofloatK),
        formula("n-bk7", "Optical glass (SCHOTT N-BK7)", "glass", DispersionKind::Sellmeier2,
                {0, 1.03961212, 0.00600069867, 0.231792344, 0.0200179144, 1.01046945, 103.560653}, 0.3, 2.5,
                "SCHOTT Zemax catalog 2017-01-20b (N-BK7 data sheet)", "refractiveindex.info: specs/schott/optical/N-BK7.yml",
                "20 degC", nbk7K),
        formula("pmma", "PMMA (poly(methyl methacrylate), acrylic)", "polymer", DispersionKind::Sellmeier2, {0, 1.1819, 0.011313}, 0.4368,
                1.052,
                "N. Sultanova, S. Kasarova, I. Nikolov, Dispersion properties of optical polymers, Acta Physica Polonica A 116, 585-587 "
                "(2009); Sellmeier fit by M. Polyanskiy",
                "refractiveindex.info: organic/(C5H8O2)n - poly(methyl methacrylate)/nk/Sultanova.yml", "20 degC; absorption not modelled"),
        formula("polycarbonate", "Polycarbonate", "polymer", DispersionKind::Sellmeier2, {0, 1.4182, 0.021304}, 0.4368, 1.052,
                "N. Sultanova, S. Kasarova, I. Nikolov, Dispersion properties of optical polymers, Acta Physica Polonica A 116, 585-587 "
                "(2009); Sellmeier fit by M. Polyanskiy",
                "refractiveindex.info: organic/(C16H14O3)n - polycarbonate/nk/Sultanova.yml", "20 degC; absorption not modelled"),
        formula("sapphire", "Sapphire (Al2O3, ordinary ray)", "crystal", DispersionKind::Sellmeier1,
                {0, 1.4313493, 0.0726631, 0.65054713, 0.1193242, 5.3414021, 18.028251}, 0.20, 5.0,
                "I. H. Malitson and M. J. Dodge, Refractive index and birefringence of synthetic sapphire, J. Opt. Soc. Am. 62, 1405 (1972); "
                "M. J. Dodge, Handbook of Laser Science and Technology IV, CRC Press (1986)",
                "refractiveindex.info: main/Al2O3/nk/Malitson-o.yml",
                "20 degC; ordinary ray only (birefringence not modelled); absorption not modelled"),
        table("aluminium", "Aluminium (evaporated film)", aluminiumRakic,
              "A. D. Rakic, Algorithm for the determination of intrinsic optical constants of metal films: application to aluminum, "
              "Appl. Opt. 34, 4755-4767 (1995)",
              "refractiveindex.info: main/Al/nk/Rakic.yml", "room temperature; a clean, smooth surface"),
        table("stainless-steel", "Stainless steel (austenitic, polished)", stainlessKarlsson,
              "B. Karlsson and C. G. Ribbing, Optical constants and spectral selectivity of stainless steel and its oxides, J. Appl. Phys. "
              "53, 6340-6346 (1982); data extracted from a figure",
              "refractiveindex.info: other/alloys/stainless steel/nk/Karlsson-austenitic.yml",
              "Avesta 832 MV (similar to SS316); a polished surface without oxide"),
        table("gold", "Gold", goldJohnsonChristy,
              "P. B. Johnson and R. W. Christy, Optical constants of the noble metals, Phys. Rev. B 6, 4370-4379 (1972)",
              "refractiveindex.info: main/Au/nk/Johnson.yml", "room temperature; evaporated film"),
    };
    return all;
}

const ReferenceOpticalMaterial* findReferenceOpticalMaterial(std::string_view id)
{
    for (const auto& m : referenceOpticalMaterials())
        if (m.id == id)
            return &m;
    return nullptr;
}

Status applyOpticalProperties(Material& material, const ReferenceOpticalMaterial& reference, double minWavelength, double maxWavelength,
                              double step)
{
    const double lo = std::max(minWavelength, reference.model.minWavelength);
    const double hi = std::min(maxWavelength, reference.model.maxWavelength);
    if (!(hi > lo) || !(step > 0))
        return Status::failure("the wavelengths asked for (" + std::to_string(minWavelength * 1e9) + "-" + std::to_string(maxWavelength * 1e9) +
                               " nm) lie outside the data of '" + reference.id + "'");
    PropertyValue n, k;
    for (PropertyValue* v : {&n, &k}) {
        v->provenance = Provenance::Database;
        v->source = reference.source + " (" + reference.dataset + "; " + reference.conditions + ")";
        v->validity.minFrequencyHz = kSpeedOfLight / hi;
        v->validity.maxFrequencyHz = kSpeedOfLight / lo;
    }
    // Ascending in frequency: from the longest wavelength down.
    const int count = static_cast<int>(std::floor((hi - lo) / step + 1e-9)) + 1;
    for (int i = count - 1; i >= 0; --i) {
        const double lambda = std::min(lo + i * step, hi);
        const std::complex<double> idx = reference.model.index(lambda);
        n.frequencyTable.push_back({kSpeedOfLight / lambda, idx.real()});
        k.frequencyTable.push_back({kSpeedOfLight / lambda, std::max(idx.imag(), 0.0)});
    }
    const std::complex<double> nominal = reference.model.index(std::clamp(587.6e-9, lo, hi));
    n.value = nominal.real();
    k.value = std::max(nominal.imag(), 0.0);
    if (Status s = material.setProperty(PhysicsDomain::Optical, "refractiveIndex", n); !s)
        return s;
    return material.setProperty(PhysicsDomain::Optical, "extinctionCoefficient", k);
}

}  // namespace resonant::optics
