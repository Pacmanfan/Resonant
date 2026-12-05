#include "coupling/OptimizationRegistry.h"

#include "acoustic_optimization/AcousticOptimization.h"
#include "coupling/ElectricBellOptimization.h"
#include "coupling/AdaptiveOptimization.h"
#include "coupling/ComputingInverseDesign.h"
#include "coupling/FpcmOptimization.h"
#include "coupling/FunctionalAdapter.h"
#include "coupling/HarvesterOptimization.h"
#include "coupling/MatterAdapter.h"
#include "coupling/ProgrammableOptimization.h"
#include "coupling/TrappingOptimization.h"
#include "electromagnetics/EmOptimization.h"
#include "mechanics/MechanicalOptimization.h"

namespace resonant::coupling {

void registerOptimizationAdapters(optimization::AdapterRegistry& registry)
{
    acoustics::registerAcousticOptimization(registry);
    mechanics::registerMechanicalOptimization(registry);
    em::registerEmOptimization(registry);
    registerFunctionalOptimization(registry);
    registerMatterOptimization(registry);
    registerAdaptiveOptimization(registry);
    registerBellOptimization(registry);
    registerFpcmOptimization(registry);
    registerProgrammableOptimization(registry);
    registerHarvesterOptimization(registry);
    registerInverseDesignOptimization(registry);
    registerTrappingOptimization(registry);
}

}  // namespace resonant::coupling

namespace resonant::optimization {

AdapterRegistry& AdapterRegistry::instance()
{
    static AdapterRegistry registry = [] {
        AdapterRegistry created;
        coupling::registerOptimizationAdapters(created);
        return created;
    }();
    return registry;
}

}  // namespace resonant::optimization
