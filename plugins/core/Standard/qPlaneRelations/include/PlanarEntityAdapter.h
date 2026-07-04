#pragma once

// The only qCC_db boundary layer of the plugin: converts CloudCompare planar entities
// (ccPlane, ccFacet) into the CC-free PlanarSurface consumed by the RelationEngine.
// Source-agnostic by design: geometry is the contract, metadata is enrichment only --
// never require metadata (qRANSAC_SD sets none, see projectPlan.md F1).

#include "RelationEngine.h"

#include <ccHObject.h>

class ccPlane;
class ccFacet;

namespace PlanarEntityAdapter
{
	struct CollectedEntity
	{
		//! The source entity in the DB tree (not owned).
		ccHObject* entity = nullptr;
		//! Its CC-free geometric description.
		PlanarSurface surface;
	};

	//! Converts a ccPlane into a PlanarSurface (rectangle boundary reconstructed from
	//! width/height + transformation, per ccPlane::buildUp()'s corner convention).
	bool fromPlane(const ccPlane* plane, PlanarSurface& surface);

	//! Converts a ccFacet into a PlanarSurface (contour polyline taken as boundary).
	bool fromFacet(const ccFacet* facet, PlanarSurface& surface);

	//! R9: converts a single, already-identified entity (as returned by e.g. a pick), by
	//! dispatching to fromPlane()/fromFacet() based on its runtime type. Returns false if
	//! `entity` is neither a ccPlane nor a ccFacet (or conversion itself fails).
	bool fromEntity(ccHObject* entity, PlanarSurface& surface);

	//! Recursively collects all planar entities (ccPlane, ccFacet) from the selection,
	//! including the selected entities themselves. Duplicates from overlapping selections
	//! are removed by object pointer.
	std::vector<CollectedEntity> collect(const ccHObject::Container& selection);
}
