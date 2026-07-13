#pragma once

// R13: CC-/Qt-free export helpers (same "keep it testable" pattern as RelationEngine.h/
// PlanarSurface) -- pure data in, std::string out. All coordinates passed in here are assumed
// to ALREADY be true global/world coordinates (Global-Shift already applied by the caller, see
// qPlaneRelations.cpp's export gathering code and session-handoff.md V50c) -- this module never
// touches qCC_db/Qt/dxflib itself, so it can be exercised by the CC-free qPlaneRelationsTests
// executable.

#include "RelationEngine.h" // PlanarSurface

#include <string>
#include <vector>

namespace DxfCsvBuilder
{
	//! One exported edge (an "EDGES"-layer open 3D polyline in the DXF).
	struct ExportEdge
	{
		std::string name;
		CCVector3d start;
		CCVector3d end;
	};

	//! One exported corner point (a "CORNERS"-layer POINT entity in the DXF).
	struct ExportCorner
	{
		std::string name;
		CCVector3d position;
	};

	//! Builds the CSV companion (R13 point 4): one row per facet -- name, a support point on the
	//! plane (the facet's first boundary vertex, guaranteed on-plane), the unit normal, the
	//! [a,b,c,d] plane equation (d RECOMPUTED against that support point so it is internally
	//! consistent in the caller's coordinate frame, regardless of what `PlanarSurface::d` was
	//! computed against -- see R13/V50c doc note), the boundary point count, then every boundary
	//! point in polygon-winding order. Row width therefore varies with the facet's vertex count;
	//! the header row documents the fixed columns only. Facets with fewer than 3 boundary points
	//! are skipped (nothing meaningful to export). Names are CSV-quoted (RFC 4180: wrapped in
	//! double quotes, internal quotes doubled) since facet names can contain commas (auto
	//! " (trimmed)" suffixes, source names).
	//! R19/B33: all coordinates here stay in the project's native unit (METERS), deliberately NOT
	//! converted to millimeters like the sibling DXF export (DxfExporter::WriteDxf()) -- this CSV
	//! is a data grounding companion (support point/normal/plane equation/boundary for downstream
	//! tooling), not a CAD drawing, so there is no equivalent risk of an implicit-unit CAD import
	//! misreading it. No column/comment-row documents this inline (no such convention in this CSV
	//! format, and this is not the place to introduce one) -- see session-handoff.md's R19 entry
	//! and the export status message for user-facing clarification.
	std::string buildFacetCsv(const std::vector<PlanarSurface>& facets);
}
