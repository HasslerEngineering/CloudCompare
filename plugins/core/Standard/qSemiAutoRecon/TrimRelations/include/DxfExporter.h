#pragma once

// R13: writes the DXF wireframe (edges/corners/facet outlines) via the vendored `dxflib`
// directly (NOT via qCC_io's DxfFilter -- see session-handoff.md "R13-Kickoff: V50" for why:
// DxfFilter::saveToFile() assigns one auto-numbered layer PER ENTITY, not per category, and
// libs/qCC_io may not be modified, AGENTS.md Regel 7). Same pattern as
// plugins/core/Standard/qSRA/src/dxfProfilesExporter.cpp, which sets the precedent for a plugin
// linking dxflib directly.

#include "DxfCsvBuilder.h"

#include <QString>

namespace DxfExporter
{
	//! Whether this build was compiled with dxflib support (CC_DXF_SUPPORT, OPTION_USE_DXF_LIB).
	//! Callers must check this before WriteDxf() and surface a clear status message if false --
	//! mirrors DxfProfilesExporter::IsEnabled() in qSRA.
	bool IsSupported();

	//! Writes `edges` (layer EDGES, open 3D polylines), `corners` (layer CORNERS, POINT
	//! entities), and -- if non-empty -- `facets` (layer OUTLINES, closed 3D polylines, one per
	//! facet boundary) to `filename`. Layers are only defined/written for non-empty categories.
	//! All coordinates are expected ALREADY in true global/world space (see this header's own
	//! and DxfCsvBuilder.h's doc comments -- R13/V50c), in the project's native unit (METERS).
	//! R19/B33: this function converts to MILLIMETERS internally (the DXF stream is written in mm,
	//! with a `$INSUNITS = 4` header declaration) -- callers must NOT pre-scale; the mm/meter
	//! factor is isolated to a single constant in DxfUnits.h (kept CC-/Qt-free there so a plain
	//! unit test can exercise the conversion). The CSV companion
	//! (DxfCsvBuilder::buildFacetCsv()) is unaffected and stays in meters (documented,
	//! deliberate difference -- CSV is a data grounding, not a CAD drawing). Returns true on
	//! success; on failure, `errorMessage` (if non-null) is set to a human-readable reason (also
	//! used when IsSupported() is false).
	bool WriteDxf(const QString& filename,
	              const std::vector<DxfCsvBuilder::ExportEdge>& edges,
	              const std::vector<DxfCsvBuilder::ExportCorner>& corners,
	              const std::vector<PlanarSurface>& facets,
	              QString* errorMessage);
}
