#pragma once

// S2 (Arbeitskoordinatensystem aus Facets): CC-/Qt-free engine, same pattern as
// PlaneRegularizer.h/RelationEngine.h -- pure math over small caller-defined structs
// (CCVector3d only, from CCCoreLib), no CC/Qt types, fully unit-testable in
// qPlaneRelationsTests. qPlaneRelations.cpp is the sole CC/Qt-facing boundary layer: it builds
// the two input planes from a floor/wall pick (PlanarEntityAdapter::fromEntity()), drives the
// "Define frame" gesture (see startInteractiveMode()/handleDefineFramePick()), persists the
// resulting WorkingFrameBasis as metadata on a small DB-tree entity (findOrCreateWorkingFramesRoot()/
// createWorkingFrameEntity()), and applies it at EXPORT time only (onExportDxfRequested(), see
// that method's own doc comment for the documented three-step pipeline: 1. Global Shift
// resolution [toGlobal3d(), unchanged], 2. THIS transform, 3. meter->millimeter conversion
// [DxfUnits::toMillimeters(), unchanged]) -- never a scene mutation (Roadmap Leitplanke 0.4,
// Johannes 2026-07-19: "NUR auf Exporte").
//
// Decisions (Johannes, 2026-07-19, NOT reopened -- see docs/session-handoff.md "S2 umgesetzt"):
// - Origin: floor centroid by default, or a user-clicked point on the floor (projected onto the
//   floor plane).
// - X axis: the wall plane's intersection line with the floor plane (a chosen wall facet, not an
//   arbitrary direction).
// - Effect: export-only, never destructive.

#include <CCGeom.h>

//! An orthonormal, right-handed working frame: world point p transforms to frame-local p' via
//! p' = (dot(p - origin, xAxis), dot(p - origin, yAxis), dot(p - origin, zAxis)).
struct WorkingFrameBasis
{
	CCVector3d origin;
	//! Unit vector, the floor/wall intersection line's direction (see WorkingFrame::build()'s doc
	//! comment for the exact sign convention).
	CCVector3d xAxis;
	//! Unit vector, cross(zAxis, xAxis) -- completes the right-handed system.
	CCVector3d yAxis;
	//! Unit vector, the floor normal, oriented "upward" (see WorkingFrame::build()'s doc comment).
	CCVector3d zAxis;
};

enum class WorkingFrameBuildStatus
{
	Success,
	//! The wall plane is (quasi-)parallel to the floor plane -- no intersection line exists, so
	//! no X axis can be derived. No WorkingFrameBasis is produced; the caller must not create a
	//! frame (Roadmap S2 spec: "Fehlermeldung in Statuszeile, KS wird nicht angelegt").
	WallParallelToFloor
};

struct WorkingFrameBuildResult
{
	WorkingFrameBuildStatus status = WorkingFrameBuildStatus::Success;
	//! Only meaningful when status == Success.
	WorkingFrameBasis basis;
};

namespace WorkingFrame
{
	//! Builds an orthonormal working frame from a floor plane and a wall plane.
	//!
	//! Z axis: `floorNormal`, normalized, then oriented so it points "upward" -- the simple,
	//! deterministic rule chosen here (documented, Johannes 2026-07-19 left the exact rule to the
	//! implementation) is: flip it if necessary so it has a non-negative dot product with the
	//! global +Z axis (0,0,1), i.e. whichever original orientation is "closer" to global up wins.
	//! This mirrors PlaneRegularizer.h's own `referenceUpAxis` default (+Z) -- no scene traversal
	//! needed, and consistent with S1's existing convention.
	//!
	//! X axis: the floor/wall intersection line, `cross(zAxis, wallNormal)` (perpendicular to both
	//! plane normals, by construction lying in both planes), normalized. The SIGN of this vector
	//! -- i.e. which of the two opposite directions along the wall becomes +X -- is whatever this
	//! formula yields for the wall facet's own (arbitrary, source-dependent) normal orientation at
	//! pick time; not independently re-oriented. This is a documented consequence of facet normals
	//! never guaranteeing an outward-facing convention (same caveat RelationEngine.h's
	//! orientNormalTowardViewer() doc comment already makes for R16) -- deterministic for a given
	//! pick, not a fixed compass direction across different wall picks.
	//!
	//! Y axis: `cross(zAxis, xAxis)` -- completes a right-handed orthonormal system (X, Y, Z) by
	//! construction, regardless of the X-axis sign above.
	//!
	//! Origin: `floorCentroid` by default. If `customOrigin` is non-null, the origin is instead
	//! `customOrigin` projected onto the floor plane along `zAxis` (defensive against the caller's
	//! click point not lying exactly on the plane, e.g. floating-point noise from a ray/plane
	//! intersection against the floor's ORIGINAL, unoriented normal).
	//!
	//! Degenerate case: if the wall is (quasi-)parallel to the floor -- `cross(zAxis, wallNormal)`
	//! has near-zero length -- returns WorkingFrameBuildStatus::WallParallelToFloor and leaves
	//! `basis` default-constructed (not meaningful). The parallel-gate epsilon mirrors
	//! RelationEngine.cpp's own degeneracy gates (a fixed, small absolute threshold on the
	//! normalized cross product's length -- see WorkingFrame.cpp).
	WorkingFrameBuildResult build(const CCVector3d& floorNormal, const CCVector3d& floorCentroid,
	                               const CCVector3d& wallNormal, const CCVector3d* customOrigin = nullptr);

	//! World -> frame-local: p' = (dot(p - basis.origin, basis.xAxis), dot(..., yAxis), dot(..., zAxis)).
	//! A point ON the floor plane (through basis.origin, normal basis.zAxis) always yields z' == 0.
	CCVector3d transformPoint(const WorkingFrameBasis& basis, const CCVector3d& p);

	//! Frame-local -> world: exact inverse of transformPoint() (basis is orthonormal, so the
	//! inverse rotation is just the transpose -- reconstructed here as a weighted sum of the axes).
	CCVector3d inverseTransformPoint(const WorkingFrameBasis& basis, const CCVector3d& pLocal);

	//! Same rotation as transformPoint(), but WITHOUT the origin subtraction -- for direction
	//! vectors (plane normals) that must rotate into the frame but never translate.
	CCVector3d transformVector(const WorkingFrameBasis& basis, const CCVector3d& v);

	//! Inverse of transformVector().
	CCVector3d inverseTransformVector(const WorkingFrameBasis& basis, const CCVector3d& vLocal);
}
