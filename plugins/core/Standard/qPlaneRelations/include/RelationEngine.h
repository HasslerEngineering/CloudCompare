#pragma once

// CC-/Qt-free relation core (pattern: SeededPlane's PlaneFitter/RegionGrower). Only
// CCCoreLib base types (CCVector3d) plus the standard library -- keep it that way so the
// standalone test executable stays Qt-free (see tests/).

#include <CCGeom.h>

#include <string>
#include <vector>

//! Source-agnostic planar entity: geometry is the contract, everything else is enrichment.
struct PlanarSurface
{
	//! Unit normal of the supporting plane.
	CCVector3d normal;
	//! Plane equation constant: normal . x = d.
	double d = 0.0;
	//! Closed boundary polygon (3D points lying in the plane, no repeated end point).
	std::vector<CCVector3d> boundary;
	//! Display name of the source entity (informational only).
	std::string sourceName;
	//! Caller-side identifier (informational only).
	int id = -1;
};

struct RelationParams
{
	//! Max distance boundary polygon <-> intersection line for an edge to be created.
	double proximityGate = 0.05;
	//! Classification boundary parallel/intersecting; also used for the orthogonal flag.
	double parallelAngleToleranceDeg = 2.0;
	//! Max mutual plane distance for "coplanar".
	double coplanarDistanceTolerance = 0.02;
	//! Edges shorter than this are discarded as numerical noise.
	double minEdgeLength = 0.01;
};

enum class RelationType
{
	Intersecting,
	Parallel,
	Coplanar
};

struct PlaneRelation
{
	//! Indices into the input surface vector.
	int indexA = -1;
	int indexB = -1;
	RelationType type = RelationType::Intersecting;
	//! Orientation-free angle between the planes, folded to [0 deg, 90 deg].
	double angleDeg = 0.0;
	//! Intersecting pairs only: |90 deg - angle| <= parallel tolerance.
	bool orthogonal = false;
	//! Parallel/coplanar pairs only: min(|AB.N1|, |AB.N2|) with A/B = boundary centroids.
	double distance = 0.0;

	//! Intersecting pairs only: clipped intersection edge (if the surfaces really meet).
	bool hasEdge = false;
	CCVector3d edgeStart;
	CCVector3d edgeEnd;
	CCVector3d edgeDirection;
	double edgeLength = 0.0;
};

namespace RelationEngine
{
	//! Computes all pairwise relations between the given surfaces.
	std::vector<PlaneRelation> computeRelations(const std::vector<PlanarSurface>& surfaces,
	                                            const RelationParams& params);

	//! Classifies and (for intersecting pairs) clips a single pair. Exposed for tests.
	PlaneRelation computePairRelation(const PlanarSurface& a, const PlanarSurface& b,
	                                  const RelationParams& params);
}
