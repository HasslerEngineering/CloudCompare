#pragma once

// R20 (docs/prompts/P22-r20-topologie-persistenz.md): a stable, project-wide facet identity
// that survives a .bin roundtrip -- ccObject runtime UniqueIDs do NOT (V82:
// ccObject::fromFile() assigns fresh UIDs on every load, see session-handoff.md "B28
// erledigt"/"R20 V-Schritt"). Today's edge/corner metadata (PlaneRelations.SourceAUniqueID/B,
// PlaneRelations.TrimSourceUniqueID/Chain) all store runtime UIDs -- correct as a same-session
// fast path (see qPlaneRelations.cpp's resolveUniqueIdWithRedirects()), but useless once a
// project has been saved and reloaded (V82). SASR.EntityId (below) is the .bin-stable
// replacement identity introduced by R20 for exactly that case.
//
// This header is the CC-/Qt-free half (pure counter arithmetic, shared key/name string
// constants) so the allocation rule itself is unit-testable in qPlaneRelationsTests (that
// target links only CCCoreLib, no Qt/qCC_db). The CC/Qt-facing half -- finding/creating the
// project-wide registry root under m_app->dbRootObject(), reading/writing its counter metadata,
// reading/writing SASR.EntityId on an actual ccHObject -- is intentionally NOT here (it would
// drag Qt into this CC-free test target). It is implemented once per caller
// (qPlaneRelations::findOrCreateEntityIdRegistryRoot()/allocateEntityId()/ensureEntityId(),
// SeededPlanePlugin's own identically-named trio), both keyed against the SAME constants below
// so a single, genuinely project-wide counter is shared across both plugin halves without
// either one linking the other's CC/Qt-bound code (SeededPlanes and TrimRelations are separate
// classes/files, merged only at the plugin-DLL level, see AGENTS.md).

namespace EntityIdRegistry
{
	//! DB-tree name of the project-wide singleton registry root (same discovery pattern as the
	//! S2 "Working Frames" root precedent, session-handoff.md "S2 umgesetzt") -- carries no
	//! children of its own, purely a metadata anchor for the counter below.
	constexpr const char* kRegistryRootName = "SASR Entity Registry";
	//! Marker metadata key on the registry root, analogous to the existing per-plugin
	//! kMetaCollectionType markers (SeededPlane.CollectionType/PlaneRelations.CollectionType) --
	//! lets either plugin half find the SAME root among m_app->dbRootObject()'s direct children.
	constexpr const char* kMetaCollectionType = "SASR.CollectionType";
	constexpr const char* kCollectionTypeValue = "EntityIdRegistry";
	//! The counter itself: the next SASR.EntityId to hand out. Absent/0 is treated as "not
	//! initialized yet" -> first allocation is 1 (see allocate()). Never handed out as an id
	//! itself -- 0 doubles as "no id" for callers reading a possibly-absent SASR.EntityId/
	//! SASR.SupersedesId.
	constexpr const char* kMetaNextEntityId = "SASR.NextEntityId";

	//! Every facet/plane entity this plugin creates or backfills carries this id (P22/R20's
	//! stable identity). Assigned once (ensureEntityId() backfills it exactly once per entity,
	//! then always returns the existing value) and never reassigned afterward, including across
	//! Undo/Redo (both restore metadata verbatim from a snapshot, see qPlaneRelations.cpp's
	//! restoreDeletedFacet()/restoreDeletedEdge()).
	constexpr const char* kMetaEntityId = "SASR.EntityId";
	//! Present only on a successor entity created by Trim/Regularize -- the predecessor's own
	//! SASR.EntityId (NOT its runtime UID), so the lineage survives a .bin reload (unlike the
	//! pre-existing PlaneRelations.TrimSourceUniqueID/TrimSourceChain, which store runtime UIDs
	//! and remain session-local bookkeeping only -- kept unchanged, not replaced, by R20).
	constexpr const char* kMetaSupersedesId = "SASR.SupersedesId";

	//! Edge (ccPolyline) metadata: the two source facets' SASR.EntityId (stable), written
	//! alongside the pre-existing PlaneRelations.SourceAUniqueID/B (runtime UID, same-session
	//! fast path -- both are kept; see resolveUniqueIdWithRedirects()'s R20 fallback).
	constexpr const char* kMetaEdgeFacetIdA = "SASR.Edge.FacetIdA";
	constexpr const char* kMetaEdgeFacetIdB = "SASR.Edge.FacetIdB";

	//! Corner (ccPointCloud) metadata: the three source facets' SASR.EntityId. Corner TYPE
	//! (T-joint vs. full corner) is deliberately NOT a new key here -- the R20 V-step found the
	//! pre-existing PlaneRelations.EdgeCount (2 or 3, see RelationEngine.h's
	//! CornerPoint::edgeCount doc comment) already distinguishes them and already survives a
	//! .bin roundtrip unchanged (see docs/metadataKeys.md).
	constexpr const char* kMetaCornerFacetIdA = "SASR.Corner.FacetIdA";
	constexpr const char* kMetaCornerFacetIdB = "SASR.Corner.FacetIdB";
	constexpr const char* kMetaCornerFacetIdC = "SASR.Corner.FacetIdC";

	//! Pure allocation rule: given the next-free id currently persisted on the registry root
	//! (0/absent -> treat as 1, the first valid id), returns the id to assign now and the
	//! next-free id to persist afterward. Defensive floor at 1 -- a negative/zero/corrupted
	//! `currentNextFreeId` (e.g. a project that predates R20, or manually edited metadata) still
	//! yields a valid, non-colliding-with-itself first allocation instead of a nonsensical id.
	//! Monotonic and side-effect-free: repeated calls with the SAME input always return the SAME
	//! result (the caller is responsible for persisting `nextFreeId` before the next call).
	struct AllocationResult
	{
		int assignedId = 0;
		int nextFreeId = 0;
	};
	AllocationResult allocate(int currentNextFreeId);
}
