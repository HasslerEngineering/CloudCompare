#pragma once

// R19/B33: CC-/Qt-free home for the single meter->millimeter conversion factor used by the DXF
// export (DxfExporter::WriteDxf()). Split out of DxfExporter.cpp (which needs dxflib/Qt and is
// therefore NOT part of the CC-free qPlaneRelationsTests executable, see that file's own doc
// comment) so the actual scale-factor arithmetic stays exercisable by a plain unit test, same
// "keep it testable" pattern as RelationEngine.h/DxfCsvBuilder.h. THIS is the one and only place
// the factor is defined -- DxfExporter.cpp must use it rather than a duplicate literal, and any
// future need for the same conversion elsewhere (e.g. a later CAD-format export) should reuse it
// too instead of redefining it.

#include <CCGeom.h>

namespace DxfUnits
{
	//! The project's native unit (used throughout the scene/DB and by DxfCsvBuilder's CSV
	//! companion, R19/B33) is meters; the DXF export writes millimeters instead (paired with an
	//! `$INSUNITS = 4` header declaration) because CAD tools without an explicit import-time scale
	//! prompt (observed: SolidWorks) fall back to a template default unit for unitless DXF files,
	//! silently misinterpreting raw meter coordinates (observed factor ~39, i.e. meters read as
	//! inches).
	constexpr double kMetersToMillimeters = 1000.0;

	//! Scales a single point from meters (the project's native unit) to millimeters (what the DXF
	//! export writes) -- a pure value transformation, never a scene/DB mutation (see
	//! DxfExporter::WriteDxf()'s doc comment and projectPlan.md's Leitplanke 0.4).
	inline CCVector3d toMillimeters(const CCVector3d& metersPoint)
	{
		return CCVector3d(metersPoint.x * kMetersToMillimeters,
		                   metersPoint.y * kMetersToMillimeters,
		                   metersPoint.z * kMetersToMillimeters);
	}
}
