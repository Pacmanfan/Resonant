#pragma once

// Touchstone files (.sNp, versions 1.1 and 2.0) are read and written by the
// experiment framework (experiments/Touchstone.h, ADR-000334), so that the
// laboratory's import, which includes no physics domain, uses the same
// reader. The electromagnetic module keeps the names it has always used.
#include "electromagnetics/Conventions.h"
#include "experiments/Touchstone.h"

namespace resonant::em {

using experiments::NetworkParameters;
using experiments::OnePortData;
using experiments::parseTouchstone;
using experiments::parseTouchstone1;
using experiments::portsFromFileName;
using experiments::reflectionOf;
using experiments::writeTouchstone;
using experiments::writeTouchstone1;

}  // namespace resonant::em
