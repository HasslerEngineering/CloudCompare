#pragma once

// The only qCC_db boundary layer of the plugin: converts CloudCompare planar entities
// (ccPlane, ccFacet) into the CC-free PlanarSurface consumed by the RelationEngine.
// Source-agnostic by design: geometry is the contract, metadata is enrichment only --
// never require metadata (qRANSAC_SD sets none, see projectPlan.md F1).

#include "RelationEngine.h"

#include <ccHObject.h>

#include <unordered_map>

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

	//! R10f (B13) / R11d (B18): a Pick & Trim result facet carries
	//! "PlaneRelations.TrimSourceUniqueID" (immediate predecessor) and, since R11d,
	//! "PlaneRelations.TrimSourceChain" (every ancestor UniqueID, oldest first) -- this walks
	//! the selection WITHOUT the Superseded filter collect() applies (a superseded entity's own
	//! provenance metadata would otherwise be unreachable) and returns the map
	//! ancestorUniqueID -> currentFacetUniqueID for every ancestor of every such facet found
	//! (both the single immediate hop AND, if present, every UID in its full chain). The chain
	//! is what makes this survive an intermediate facet being DELETED rather than hidden
	//! (R11d): even if that facet's own node no longer exists in the tree to contribute its
	//! single-hop entry, whichever facet is CURRENTLY carrying the geometry still lists every
	//! UID it was ever chained from. Facets pre-dating R11d have only the single-hop field --
	//! still handled (one redirect entry, exactly as before).
	std::unordered_map<unsigned, unsigned> collectSupersessionRedirects(const ccHObject::Container& selection);

	//! R11i (B21): reads `entity`'s own "PlaneRelations.TrimConstraints" metadata (every real
	//! trim cut ever applied to it, oldest first -- see TrimConstraint's doc comment in
	//! RelationEngine.h). Returns an empty list for an entity with no such metadata (an
	//! "original", or a pre-R11i facet -- documented backward-compatible default: no known
	//! constraints to enforce, exactly today's un-gated behaviour).
	std::vector<TrimConstraint> readTrimConstraints(const ccHObject* entity);
}
