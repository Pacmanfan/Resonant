// The shared optical engine's headers, as LumaForge includes them (REQ-CHAT-20261206-014).
//
// The engine's OpticalSource has a member function named `emit`, which is also one of Qt's
// keyword macros (defined empty by <QObject>). Code that includes Qt first and the engine
// afterwards would see `Ray (std::uint64_t index, ...)`. LumaForge therefore reads the engine's
// headers through this file, which sets the macro aside while they are read and restores it
// afterwards. The model library itself has no Qt; the guard matters to the windows and tests
// that include the model after Qt.
#pragma once

#if defined(emit)
#pragma push_macro("emit")
#undef emit
#define LUMAFORGE_EMIT_MACRO_PUSHED
#endif

#include "optics/CausticDesign.h"
#include "optics/ChromaticAnalysis.h"
#include "optics/MultiConditionDesign.h"
#include "optics/OpticalAssembly.h"
#include "optics/OpticalScene.h"
#include "optics/OpticalSource.h"
#include "optics/OpticsJob.h"
#include "optics/Tracer.h"

#if defined(LUMAFORGE_EMIT_MACRO_PUSHED)
#pragma pop_macro("emit")
#undef LUMAFORGE_EMIT_MACRO_PUSHED
#endif
