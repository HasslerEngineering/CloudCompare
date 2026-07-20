#include "../include/qPlaneRelations.h"
#include "../include/PlanarEntityAdapter.h"
#include "../include/PlaneRegularizer.h"
#include "../include/PlaneRelationsDialog.h"
#include "../include/RegularizeReportDialog.h"
#include "../include/DefineWorkingFrameDialog.h"
#include "../include/WorkingFrame.h"
#include "../include/EntityIdRegistry.h"
#include "../include/DxfCsvBuilder.h"
#include "../include/DxfExporter.h"
#include "../include/DxfUnits.h"

#include <ccColorTypes.h>
#include <ccFacet.h>
#include <ccHObject.h>
#include <ccLog.h>
#include <ccMainAppInterface.h>
#include <ccMesh.h>
#include <ccNormalVectors.h>
#include <ccPickingHub.h>
#include <ccPointCloud.h>
#include <ccPolyline.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMainWindow>
#include <QStringList>
#include <QStandardPaths>
#include <QVariant>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <io.h>
#include <limits>

namespace
{
	constexpr int kPlaneRelationsMetadataSchemaVersion = 1;

	// R10f/B13: bounds resolveEdgeRelation()'s supersession-redirect chain walk (a facet that
	// was trimmed, then whose *result* was itself later trimmed again, and so on). A cycle is
	// structurally impossible (each redirect target is a facet created strictly after -- and
	// with a UniqueID distinct from -- the source it replaced), but the bound guards against
	// any future change to that invariant turning a lookup into an infinite loop.
	constexpr int kMaxSupersessionRedirectDepth = 16;

	// Edge metadata (Abschnitt 4 des Plans: "PlaneRelations.*" auf jeder Kanten-Polyline).
	const char* kMetaSchemaVersion = "PlaneRelations.SchemaVersion";
	const char* kMetaType = "PlaneRelations.Type";
	const char* kMetaAngleDeg = "PlaneRelations.AngleDeg";
	const char* kMetaOrthogonal = "PlaneRelations.Orthogonal";
	const char* kMetaLength = "PlaneRelations.Length";
	const char* kMetaSourceA = "PlaneRelations.SourceA";
	const char* kMetaSourceB = "PlaneRelations.SourceB";
	// R9h/V7: unique IDs (ccObject::getUniqueID(), stable within a session) alongside the
	// display names above -- names can collide, uniqueIDs can't. Used to resolve an existing
	// edge's two source planes against the CURRENT collection (Update Corners, the Compute
	// Relations union step). Edges created before this task have neither key (legacy, skipped
	// with a status hint rather than migrated -- see projectPlan.md R9h).
	const char* kMetaSourceAUniqueId = "PlaneRelations.SourceAUniqueID";
	const char* kMetaSourceBUniqueId = "PlaneRelations.SourceBUniqueID";
	const char* kMetaDirX = "PlaneRelations.DirX";
	const char* kMetaDirY = "PlaneRelations.DirY";
	const char* kMetaDirZ = "PlaneRelations.DirZ";
	// R6: edge extension metadata.
	const char* kMetaExtended = "PlaneRelations.Extended";
	const char* kMetaClippedLength = "PlaneRelations.ClippedLength";
	// R9: interactive (forced) edge metadata.
	const char* kMetaForced = "PlaneRelations.Forced";
	// R9d: distinguishes auto (Compute Relations) from interactive (Pick Pair) results,
	// independently of the .Type string above -- the replace-protection gate reads this.
	const char* kMetaSource = "PlaneRelations.Source";
	const char* kSourceAuto = "auto";
	const char* kSourceInteractive = "interactive";

	// R10b: Pick & Trim metadata. A trimmed source entity is hidden and tagged Superseded
	// (never deleted) -- PlanarEntityAdapter::collect() skips it, so it no longer takes part
	// in relations/corners, and the Hide-checkboxes' restore logic must never bring it back
	// (see restorePlanarCandidates()).
	const char* kMetaSuperseded = "PlaneRelations.Superseded";
	// Provenance of a trimmed-result ccFacet: the two source entities' unique IDs (the one it
	// replaces, and the one it was cut against) plus the click point that decided which side
	// to keep.
	const char* kMetaTrimSourceUniqueId = "PlaneRelations.TrimSourceUniqueID";
	const char* kMetaTrimCutterUniqueId = "PlaneRelations.TrimCutterUniqueID";
	const char* kMetaKeepPointX = "PlaneRelations.KeepPointX";
	const char* kMetaKeepPointY = "PlaneRelations.KeepPointY";
	const char* kMetaKeepPointZ = "PlaneRelations.KeepPointZ";
	// R11d/B18: full provenance chain (ancestor UniqueIDs, oldest first, as decimal strings) --
	// unlike kMetaTrimSourceUniqueId (one hop only), this survives an intermediate facet being
	// DELETED rather than hidden: chain(new) = chain(old-source) + [UID(old-source)], so every
	// UID a now-deleted facet ever stood in for is still directly reachable from whichever
	// facet is CURRENTLY carrying the geometry, without needing that deleted facet's own node
	// to still exist in the tree (see PlanarEntityAdapter::collectSupersessionRedirects() and
	// session-handoff.md R11d entry, V25 finding this fixes). Legacy facets (pre-R11d) have
	// only the single-hop field -- still read correctly (see resolveUniqueIdWithRedirects()'s
	// iterative one-hop-at-a-time fallback), just less robust across a delete.
	const char* kMetaTrimSourceChain = "PlaneRelations.TrimSourceChain";
	// R11i/B21: every real trim cut ever applied to this facet (oldest first), each entry a
	// QVariantList of 4 doubles [nx, ny, nz, d] -- see TrimConstraint's doc comment
	// (RelationEngine.h) and PlanarEntityAdapter::readTrimConstraints() (the reader, same
	// literal duplicated there per the kMetaSuperseded/kMetaTrimSourceChain precedent).
	const char* kMetaTrimConstraints = "PlaneRelations.TrimConstraints";
	// S1 (Regularize planes): purely informational provenance on a regularized facet -- nothing in
	// this file (or any other known consumer) reads these back; a regularized facet is otherwise
	// indistinguishable from a trim facet to the rest of the machinery (see
	// createRegularizedFacetEntity()'s doc comment).
	const char* kMetaRegularizeSnapKind = "PlaneRelations.RegularizeSnapKind";
	const char* kMetaRegularizeDeviationDeg = "PlaneRelations.RegularizeDeviationDeg";
	const char* kMetaRegularizeFamilyLeaderUniqueId = "PlaneRelations.RegularizeFamilyLeaderUniqueID";

	// Corner-point metadata (R6).
	const char* kMetaSourceC = "PlaneRelations.SourceC";
	const char* kMetaEdgeCount = "PlaneRelations.EdgeCount";

	// Results-Root metadata.
	const char* kMetaCollectionType = "PlaneRelations.CollectionType";
	const char* kMetaSourcePlugin = "PlaneRelations.SourcePlugin";
	const char* kMetaEntityCount = "PlaneRelations.EntityCount";
	const char* kMetaPairCount = "PlaneRelations.PairCount";
	const char* kMetaCornerCount = "PlaneRelations.CornerCount";
	// R9d: the "Interactive" subfolder under a results root is found by this marker (not
	// by name), same pattern as findExistingResultsRoot()'s use of kMetaCollectionType.
	const char* kCollectionTypeInteractiveGroup = "InteractiveGroup";
	const char* kInteractiveGroupName = "Interactive";
	// R16 (Bohrungsmarker): the "Holes" subfolder under a results root, found by metadata (same
	// convention as kCollectionTypeInteractiveGroup above), created lazily on first "Mark Hole"
	// click (findOrCreateHolesRoot()).
	const char* kCollectionTypeHolesRoot = "HoleResults";
	const char* kHolesRootName = "Holes";
	// R16: per-hole-group metadata (X0-Schnittstellen-Dokument reads these keys, see
	// createHoleEntity()'s own doc comment and session-handoff.md's R16 entry for the full list).
	// kMetaType == "Hole" for a hole group (reuses the existing kMetaType key/namespace, distinct
	// value from "InteractiveEdge"/"CornerPoint"/etc.).
	const char* kMetaHoleSourceFacetUniqueId = "PlaneRelations.HoleSourceFacetUniqueID";
	const char* kMetaHoleSourceFacetName = "PlaneRelations.HoleSourceFacetName";
	const char* kMetaHoleCenterX = "PlaneRelations.HoleCenterX";
	const char* kMetaHoleCenterY = "PlaneRelations.HoleCenterY";
	const char* kMetaHoleCenterZ = "PlaneRelations.HoleCenterZ";
	const char* kMetaHoleDiameter = "PlaneRelations.HoleDiameter";
	const char* kMetaHoleNormalX = "PlaneRelations.HoleNormalX";
	const char* kMetaHoleNormalY = "PlaneRelations.HoleNormalY";
	const char* kMetaHoleNormalZ = "PlaneRelations.HoleNormalZ";

	// S2 (Arbeitskoordinatensystem): the "Working Frames" root -- a SINGLE, project-wide
	// singleton found among m_app->dbRootObject()'s direct children (unlike the Holes root, this
	// is deliberately NOT nested under a selection-scoped "Plane Relations" results root -- see
	// findWorkingFramesRoot()'s doc comment). Active-frame selection is stored as metadata on the
	// root itself (by NAME, not UID -- ccObject::fromFile() reassigns UIDs on every .bin load,
	// see AGENTS.md/session-handoff.md B28/V82 finding, so a UID-based "active" pointer would not
	// survive a reload; a name-based lookup degrades gracefully to "(None)" if the user manually
	// renames a frame entity in the DB tree instead of crashing/misresolving).
	const char* kCollectionTypeWorkingFramesRoot = "WorkingFramesRoot";
	const char* kWorkingFramesRootName = "Working Frames";
	const char* kMetaActiveWorkingFrameName = "PlaneRelations.ActiveWorkingFrameName";
	// Per-frame metadata (X0-Schnittstellen-Dokument reads these keys, see
	// createWorkingFrameEntity()'s own doc comment and session-handoff.md's S2 entry for the full
	// list). kMetaType == "WorkingFrame" for a frame entity (reuses the existing kMetaType
	// key/namespace, distinct value from "Hole"/"InteractiveEdge"/etc.).
	const char* kMetaFrameOriginX = "PlaneRelations.FrameOriginX";
	const char* kMetaFrameOriginY = "PlaneRelations.FrameOriginY";
	const char* kMetaFrameOriginZ = "PlaneRelations.FrameOriginZ";
	const char* kMetaFrameXAxisX = "PlaneRelations.FrameXAxisX";
	const char* kMetaFrameXAxisY = "PlaneRelations.FrameXAxisY";
	const char* kMetaFrameXAxisZ = "PlaneRelations.FrameXAxisZ";
	const char* kMetaFrameYAxisX = "PlaneRelations.FrameYAxisX";
	const char* kMetaFrameYAxisY = "PlaneRelations.FrameYAxisY";
	const char* kMetaFrameYAxisZ = "PlaneRelations.FrameYAxisZ";
	const char* kMetaFrameZAxisX = "PlaneRelations.FrameZAxisX";
	const char* kMetaFrameZAxisY = "PlaneRelations.FrameZAxisY";
	const char* kMetaFrameZAxisZ = "PlaneRelations.FrameZAxisZ";
	// Purely informational provenance (nothing reads these back) -- which facets the frame was
	// defined from, for later inspection (Properties panel "Meta data", see AGENTS.md T15 fact).
	const char* kMetaFrameSourceFloorName = "PlaneRelations.FrameSourceFloorName";
	const char* kMetaFrameSourceWallName = "PlaneRelations.FrameSourceWallName";

	const char* kB27TraceMarkerName = "qPlaneRelations_trace.ON";
	const char* kB27TraceLogName = "qPlaneRelations_trace.log";
	constexpr size_t kB27LoopGuardFloor = 1000000;

	//! R6: corner points must stand out clearly against edges/source geometry.
	constexpr unsigned kCornerPointSize = 8;
	const ccColor::Rgb kCornerColor = ccColor::Rgb(255, 0, 255); // magenta

	QString formatReal(double value)
	{
		return QString::number(value, 'g', 17);
	}

	QString formatVec3Full(const CCVector3d& v)
	{
		return QStringLiteral("(%1, %2, %3)").arg(formatReal(v.x), formatReal(v.y), formatReal(v.z));
	}

	bool isTrimFacetEntity(const ccHObject* entity)
	{
		return entity && entity->isA(CC_TYPES::FACET) && entity->hasMetaData(kMetaTrimSourceUniqueId);
	}

	QString formatUidList(const std::vector<unsigned>& uids)
	{
		QStringList parts;
		parts.reserve(static_cast<int>(uids.size()));
		for (unsigned uid : uids)
		{
			parts << QString::number(uid);
		}
		return QStringLiteral("[%1]").arg(parts.join(QStringLiteral(", ")));
	}

	void collectResultsRootUidsRecursive(ccHObject* node, std::vector<unsigned>& out)
	{
		if (!node)
		{
			return;
		}

		if (node->getMetaData(kMetaCollectionType).toString() == QStringLiteral("RelationResults"))
		{
			out.push_back(node->getUniqueID());
		}

		for (unsigned i = 0; i < node->getChildrenNumber(); ++i)
		{
			collectResultsRootUidsRecursive(node->getChild(i), out);
		}
	}

	QString formatTrimStatus(TrimStatus status)
	{
		switch (status)
		{
		case TrimStatus::Success:
			return QStringLiteral("Success");
		case TrimStatus::WouldVanish:
			return QStringLiteral("WouldVanish");
		case TrimStatus::Parallel:
			return QStringLiteral("Parallel");
		case TrimStatus::AmbiguousSide:
			return QStringLiteral("AmbiguousSide");
		}
		return QStringLiteral("Unknown");
	}

	QString formatExpandStatus(ExpandStatus status)
	{
		switch (status)
		{
		case ExpandStatus::Success:
			return QStringLiteral("Success");
		case ExpandStatus::GuardTripped:
			return QStringLiteral("GuardTripped");
		}
		return QStringLiteral("Unknown");
	}

	QString formatApplyConstraintsStatus(ApplyConstraintsStatus status)
	{
		switch (status)
		{
		case ApplyConstraintsStatus::Success:
			return QStringLiteral("Success");
		case ApplyConstraintsStatus::Empty:
			return QStringLiteral("Empty");
		case ApplyConstraintsStatus::GuardTripped:
			return QStringLiteral("GuardTripped");
		}
		return QStringLiteral("Unknown");
	}

	bool appendCrashSafeTraceLine(const QString& filePath, const QString& line)
	{
		FILE* file = nullptr;
		if (_wfopen_s(&file, reinterpret_cast<const wchar_t*>(filePath.utf16()), L"ab") != 0 || !file)
		{
			return false;
		}

		const QByteArray utf8 = line.toUtf8();
		const bool wroteAll = std::fwrite(utf8.constData(), 1, static_cast<size_t>(utf8.size()), file) == static_cast<size_t>(utf8.size());
		const bool flushed = std::fflush(file) == 0;
		const bool synced = _commit(_fileno(file)) == 0;
		std::fclose(file);
		return wroteAll && flushed && synced;
	}

	size_t traceGuardLimit(size_t expectedIterations)
	{
		return std::max(kB27LoopGuardFloor, std::max<size_t>(1, expectedIterations) * 10);
	}

	struct ThreePlaneCornerTraceMetrics
	{
		double determinant = 0.0;
		double conditionNumber = 0.0;
		bool conditionNumberAvailable = false;
	};

	ThreePlaneCornerTraceMetrics computeThreePlaneCornerTraceMetrics(const PlanarSurface& a,
	                                                                 const PlanarSurface& b,
	                                                                 const PlanarSurface& c)
	{
		ThreePlaneCornerTraceMetrics metrics;
		CCVector3d nA = a.normal;
		CCVector3d nB = b.normal;
		CCVector3d nC = c.normal;
		nA.normalize();
		nB.normalize();
		nC.normalize();

		const double matrix[3][3] = {
			{ nA.x, nA.y, nA.z },
			{ nB.x, nB.y, nB.z },
			{ nC.x, nC.y, nC.z }
		};

		metrics.determinant =
		    matrix[0][0] * (matrix[1][1] * matrix[2][2] - matrix[1][2] * matrix[2][1]) -
		    matrix[0][1] * (matrix[1][0] * matrix[2][2] - matrix[1][2] * matrix[2][0]) +
		    matrix[0][2] * (matrix[1][0] * matrix[2][1] - matrix[1][1] * matrix[2][0]);
		if (std::fabs(metrics.determinant) < 1e-15)
		{
			return metrics;
		}

		const double invDet = 1.0 / metrics.determinant;
		const double inverse[3][3] = {
			{
			    (matrix[1][1] * matrix[2][2] - matrix[1][2] * matrix[2][1]) * invDet,
			    (matrix[0][2] * matrix[2][1] - matrix[0][1] * matrix[2][2]) * invDet,
			    (matrix[0][1] * matrix[1][2] - matrix[0][2] * matrix[1][1]) * invDet
			},
			{
			    (matrix[1][2] * matrix[2][0] - matrix[1][0] * matrix[2][2]) * invDet,
			    (matrix[0][0] * matrix[2][2] - matrix[0][2] * matrix[2][0]) * invDet,
			    (matrix[0][2] * matrix[1][0] - matrix[0][0] * matrix[1][2]) * invDet
			},
			{
			    (matrix[1][0] * matrix[2][1] - matrix[1][1] * matrix[2][0]) * invDet,
			    (matrix[0][1] * matrix[2][0] - matrix[0][0] * matrix[2][1]) * invDet,
			    (matrix[0][0] * matrix[1][1] - matrix[0][1] * matrix[1][0]) * invDet
			}
		};

		double normA = 0.0;
		double normInvA = 0.0;
		for (int row = 0; row < 3; ++row)
		{
			double rowSum = 0.0;
			double invRowSum = 0.0;
			for (int col = 0; col < 3; ++col)
			{
				rowSum += std::fabs(matrix[row][col]);
				invRowSum += std::fabs(inverse[row][col]);
			}
			normA = std::max(normA, rowSum);
			normInvA = std::max(normInvA, invRowSum);
		}
		metrics.conditionNumber = normA * normInvA;
		metrics.conditionNumberAvailable = std::isfinite(metrics.conditionNumber);
		return metrics;
	}

	CCVector3 toCCVector3(const CCVector3d& v)
	{
		return CCVector3(static_cast<PointCoordinateType>(v.x),
		                 static_cast<PointCoordinateType>(v.y),
		                 static_cast<PointCoordinateType>(v.z));
	}

	//! R9h: reverse of toCCVector3() -- needed to read an existing edge's own (possibly
	//! extended) geometry back into engine-side doubles for resolveEdgeRelation().
	CCVector3d toCCVector3d(const CCVector3& v)
	{
		return CCVector3d(v.x, v.y, v.z);
	}

	//! R11g/B22: strips every trailing " (trimmed)" suffix (repeated re-trims of the same
	//! surface previously accumulated one per generation, e.g. "Seed 1 Plane (trimmed) (trimmed)
	//! (trimmed)..." after enough re-trims) -- the caller re-appends exactly one. Undo/redo
	//! snapshots restore names verbatim (as found, no migration) -- this only ever runs on the
	//! NEWLY built name at creation time, see createTrimmedFacetEntity().
	QString stripTrimmedSuffix(QString name)
	{
		static const QString kSuffix = QStringLiteral(" (trimmed)");
		while (name.endsWith(kSuffix))
		{
			name.chop(kSuffix.length());
		}
		return name;
	}

	//! R11i/B21: serializes a constraint list to the QVariantList-of-QVariantList format
	//! PlanarEntityAdapter::readTrimConstraints() expects (see kMetaTrimConstraints's own
	//! doc comment).
	QVariantList serializeConstraints(const std::vector<TrimConstraint>& constraints)
	{
		QVariantList result;
		result.reserve(static_cast<int>(constraints.size()));
		for (const TrimConstraint& c : constraints)
		{
			result.push_back(QVariantList{ c.normal.x, c.normal.y, c.normal.z, c.d });
		}
		return result;
	}

	//! R11i/B21: the TrimConstraint a real trim of `cutter` (keeping the side of `keepPoint`)
	//! represents -- keep-oriented (`normal.dot(p) >= d` holds for every kept point), per
	//! TrimConstraint's own doc comment. `cutter.normal`/`cutter.d`'s sign convention (kept side
	//! could be either the positive or negative half) is resolved via the SAME 3D plane-offset
	//! sign trimConvexPolygon() itself uses to classify `keepPoint` (see its own `keepSide`).
	TrimConstraint makeConstraint(const PlanarSurface& cutter, const CCVector3d& keepPoint)
	{
		const double offset = cutter.normal.dot(keepPoint) - cutter.d;
		const double sign = (offset >= 0.0) ? 1.0 : -1.0;
		TrimConstraint c;
		c.normal = cutter.normal * sign;
		c.d = cutter.d * sign;
		return c;
	}

	//! R11j/B21-Rest: whether `constraint` describes the same plane as (`normal`,`d`) (either
	//! orientation -- a constraint's own sign is keep-oriented and may differ from the plane's
	//! raw sign). Used by performTrim() to exclude the CURRENT cutter's own plane from the set of
	//! prior constraints it re-clips the trim result against (trimConvexPolygon() already applied
	//! exactly that cut -- re-clipping the same plane is redundant, not wrong, but explicitly
	//! skipped per the R11j spec).
	bool isSamePlaneConstraint(const TrimConstraint& constraint, const CCVector3d& normal, double d)
	{
		constexpr double kEps = 1e-9;
		const double cNorm = constraint.normal.norm();
		if (cNorm < kEps)
		{
			return false;
		}
		const CCVector3d cn = constraint.normal / cNorm;
		const double cd = constraint.d / cNorm;
		CCVector3d n = normal;
		n.normalize();
		const bool same = (cn - n).norm() < kEps && std::fabs(cd - d) < kEps;
		const bool opposite = (cn + n).norm() < kEps && std::fabs(cd + d) < kEps;
		return same || opposite;
	}

	//! R11j/B21-Rest: `constraints` with every entry describing the same plane as (`cutterNormal`,
	//! `cutterD`) removed -- see isSamePlaneConstraint()'s doc comment.
	std::vector<TrimConstraint> withoutCutterPlane(const std::vector<TrimConstraint>& constraints,
	                                               const CCVector3d& cutterNormal, double cutterD)
	{
		std::vector<TrimConstraint> filtered;
		filtered.reserve(constraints.size());
		for (const TrimConstraint& c : constraints)
		{
			if (!isSamePlaneConstraint(c, cutterNormal, cutterD))
			{
				filtered.push_back(c);
			}
		}
		return filtered;
	}

	//! R11j/B21-Rest: whether two convex polygons (same plane, ordered boundaries) describe the
	//! same shape within tolerance -- used to detect "this trim step, after re-clipping against
	//! earlier constraints, changed nothing" (fully blocked by a prior trim, a documented no-op
	//! case distinct from an outright degenerate/empty result). Tries every cyclic rotation and
	//! both winding directions rather than assuming a specific vertex order/start, since neither
	//! trimConvexPolygon()'s clip/extend output nor a facet's original boundary make any such
	//! guarantee across calls.
	bool polygonsMatch(const std::vector<CCVector3d>& a, const std::vector<CCVector3d>& b, double eps = 1e-6)
	{
		if (a.size() != b.size() || a.empty())
		{
			return false;
		}
		const size_t n = a.size();
		for (bool reversed : { false, true })
		{
			for (size_t offset = 0; offset < n; ++offset)
			{
				bool allMatch = true;
				for (size_t i = 0; i < n; ++i)
				{
					const size_t bIndex = reversed ? (offset + n - i) % n : (offset + i) % n;
					if ((a[i] - b[bIndex]).norm() > eps)
					{
						allMatch = false;
						break;
					}
				}
				if (allMatch)
				{
					return true;
				}
			}
		}
		return false;
	}

	//! R11j/B21-Rest (also used by performCloseCorner()'s edge maintenance): the portion of
	//! `polygon`'s boundary that still lies on the cutting plane (`cutterNormal`,`cutterD`) --
	//! i.e. the surviving contact segment after `polygon` has potentially been re-clipped against
	//! earlier trim constraints. A vertex "lies on" the cutting plane if its signed offset is
	//! within `eps`; Sutherland-Hodgman clipping always introduces such vertices exactly at
	//! plane-line crossings, so the vertices satisfying this are exactly the (possibly shortened,
	//! possibly empty) remainder of the original contact edge -- no other polygon edge coincides
	//! with the cutter's line. Returns false (leaving the out-params untouched) if fewer than 2
	//! such vertices remain, i.e. no contact with the cutter's plane survives at all.
	bool deriveContactSegmentOnPlane(const std::vector<CCVector3d>& polygon, const CCVector3d& cutterNormal,
	                                 double cutterD, CCVector3d& outStart, CCVector3d& outEnd, double eps = 1e-6)
	{
		CCVector3d n = cutterNormal;
		n.normalize();

		std::vector<CCVector3d> onLine;
		for (const CCVector3d& p : polygon)
		{
			if (std::fabs(n.dot(p) - cutterD) <= eps)
			{
				onLine.push_back(p);
			}
		}
		if (onLine.size() < 2)
		{
			return false;
		}

		// Extremes along the line's own direction (any two on-line points differ only along that
		// direction, since they all satisfy the same plane equation within `polygon`'s own plane).
		CCVector3d dir = onLine[1] - onLine[0];
		for (size_t i = 2; i < onLine.size() && dir.norm() < 1e-12; ++i)
		{
			dir = onLine[i] - onLine[0];
		}
		if (dir.norm() < 1e-12)
		{
			return false; // all on-line points coincide -- no real segment
		}
		dir.normalize();

		double tMin = std::numeric_limits<double>::max();
		double tMax = std::numeric_limits<double>::lowest();
		CCVector3d pMin = onLine.front();
		CCVector3d pMax = onLine.front();
		for (const CCVector3d& p : onLine)
		{
			const double t = (p - onLine[0]).dot(dir);
			if (t < tMin)
			{
				tMin = t;
				pMin = p;
			}
			if (t > tMax)
			{
				tMax = t;
				pMax = p;
			}
		}
		outStart = pMin;
		outEnd = pMax;
		return true;
	}

	//! R11e/B18-Rest: `entity`'s own UID plus every ancestor UID in its own
	//! PlaneRelations.TrimSourceChain (empty chain -- an "original" -- yields just itself).
	//! Two entities represent "the same underlying pair side across generations" iff one's
	//! lineage contains a UID the other's edge metadata stored, or vice versa -- see
	//! findExistingEdgeForPair().
	std::vector<unsigned> lineageUids(ccHObject* entity)
	{
		std::vector<unsigned> uids;
		if (!entity)
		{
			return uids;
		}
		uids.push_back(entity->getUniqueID());
		if (entity->hasMetaData(kMetaTrimSourceChain))
		{
			for (const QString& uidString : entity->getMetaData(kMetaTrimSourceChain).toStringList())
			{
				bool ok = false;
				const unsigned uid = uidString.toUInt(&ok);
				if (ok)
				{
					uids.push_back(uid);
				}
			}
		}
		return uids;
	}

	//! R10b: human-readable reason for a non-Success trimConvexPolygon() status, used verbatim
	//! in the Pick & Trim status line (see performTrim()).
	QString trimStatusMessage(TrimStatus status)
	{
		switch (status)
		{
		case TrimStatus::WouldVanish:
			return QObject::tr("would vanish entirely -- click a point clearly inside the surface you want to keep");
		case TrimStatus::Parallel:
			return QObject::tr("the two planes are parallel/coplanar -- nothing to trim");
		case TrimStatus::AmbiguousSide:
			return QObject::tr("the click point lies exactly on the cutting line -- click more decisively");
		case TrimStatus::Success:
		default:
			return QString();
		}
	}

	//! R10b: the two points on the shared intersection line that span the union of all given
	//! contact-segment endpoints (see trimConvexPolygon()'s contactStart/contactEnd) -- used to
	//! build the single contact edge that spans both trimmed surfaces when "Trim both" is on.
	//! Reference direction is simply the first non-degenerate pair among `points` (all points
	//! are guaranteed collinear -- they all lie on the same plane-plane intersection line).
	std::pair<CCVector3d, CCVector3d> unionSegmentOnLine(const std::vector<CCVector3d>& points)
	{
		CCVector3d dir(0, 0, 0);
		for (size_t i = 1; i < points.size() && dir.norm() < 1e-12; ++i)
		{
			dir = points[i] - points[0];
		}
		dir.normalize();

		double tMin = std::numeric_limits<double>::max();
		double tMax = std::numeric_limits<double>::lowest();
		CCVector3d pMin = points.front();
		CCVector3d pMax = points.front();
		for (const CCVector3d& p : points)
		{
			const double t = (p - points[0]).dot(dir);
			if (t < tMin)
			{
				tMin = t;
				pMin = p;
			}
			if (t > tMax)
			{
				tMax = t;
				pMax = p;
			}
		}
		return { pMin, pMax };
	}

	//! R10d/V17-V18: ccFacet::Create() only builds a polygon mesh via
	//! CCCoreLib::Delaunay2dMesh, which requires CGAL (CCCORELIB_USE_CGAL) -- without it,
	//! Delaunay2dMesh::Available() is false and ccFacet::createInternalRepresentation()
	//! silently skips the whole mesh-building block (no log, no error return; confirmed both
	//! by CMakeCache.txt in this build, CCCORELIB_USE_CGAL=OFF, and empirically by the
	//! qPlaneRelationsFacetExperiment target: getPolygon() is nullptr in all three scenarios).
	//! `facet` still gets a correct contour (`getContour()`/`getContourVertices()`) either
	//! way. Since trimConvexPolygon()'s output is guaranteed convex, a simple triangle fan
	//! from vertex 0 (0,i,i+1) is an EXACT triangulation -- no CGAL needed. Mirrors
	//! ccFacet::createInternalRepresentation()'s own CGAL-path construction (ccFacet.cpp) as
	//! closely as possible (shared single per-triangle normal, `enableStippling`,
	//! `showNormals`, contourVertices as parent) so the two code paths produce visually/
	//! structurally equivalent facets. No-op (returns true) if a mesh already exists (CGAL
	//! build) -- never replaces a CGAL-built mesh.
	bool ensureFacetPolygonMesh(ccFacet* facet)
	{
		if (!facet)
		{
			return false;
		}
		if (facet->getPolygon())
		{
			return true; // CGAL build already produced one -- nothing to do
		}

		ccPointCloud* vertices = facet->getContourVertices();
		if (!vertices || vertices->size() < 3)
		{
			return false;
		}
		const unsigned n = vertices->size();
		const unsigned triCount = n - 2;

		ccMesh* mesh = new ccMesh(vertices);
		if (!mesh->reserve(triCount))
		{
			delete mesh;
			return false;
		}
		for (unsigned i = 1; i + 1 < n; ++i)
		{
			mesh->addTriangle(0, i, i + 1);
		}
		mesh->setVisible(true);
		mesh->enableStippling(true);

		if (mesh->reservePerTriangleNormalIndexes())
		{
			NormsIndexesTableType* normsTable = new NormsIndexesTableType();
			normsTable->reserve(1);
			const CCVector3 normal(facet->getPlaneEquation());
			normsTable->addElement(ccNormalVectors::GetNormIndex(normal.u));
			mesh->setTriNormsTable(normsTable);
			for (unsigned i = 0; i < triCount; ++i)
			{
				mesh->addTriangleNormalIndexes(0, 0, 0); // all triangles share one normal
			}
			mesh->showNormals(true);
		}

		mesh->setLocked(true);
		mesh->setName(QStringLiteral("2D polygon"));
		vertices->addChild(mesh);
		vertices->setEnabled(true);
		facet->setPolygon(mesh);
		return true;
	}

	//! R10d/V19: ccGLWindowInterface::startCPUBasedPointPicking() reports the CHILD ccMesh
	//! (not its parent ccFacet) as PickedItem::entity for a triangle hit
	//! (ccGLWindowInterface.cpp: `nearestEntity = mesh;` in the MESH branch) -- a click on a
	//! trim result's polygon mesh (ensureFacetPolygonMesh()'s fan mesh, or a CGAL-built one)
	//! would otherwise fail qPlaneRelations' `isKindOf(PLANE) || isA(FACET)` check and be
	//! treated as a miss. Bounded ascent (facet's own internal nesting is at most two levels:
	//! mesh -> contourVertices -> facet) up to the nearest isA(FACET) ancestor; returns
	//! nullptr (unchanged behaviour) if none is found within that bound, so unrelated deep
	//! hierarchies elsewhere in the scene can't accidentally resolve to a distant facet.
	constexpr int kFacetAncestorSearchDepth = 3;
	ccHObject* resolveFacetAncestor(ccHObject* entity)
	{
		ccHObject* node = entity;
		for (int depth = 0; node && depth <= kFacetAncestorSearchDepth; ++depth)
		{
			if (node->isA(CC_TYPES::FACET))
			{
				return node;
			}
			node = node->getParent();
		}
		return nullptr;
	}

	//! R10g/B14: a ccFacet's actually-drawn geometry (contour polyline, polygon mesh) lives in
	//! grandchildren with their OWN independent m_visible/temp-color state -- ccFacet's own
	//! drawMeOnly() only ever draws the optional normal-vector arrow, never forwards state to
	//! children (verified by reading ccFacet.cpp, not assumed), and ccHObject::draw()'s
	//! visibility gate is checked per object as each is separately traversed. setVisible()/
	//! setTempColor() on the facet object itself therefore has NO effect on what's actually
	//! rendered. Returns `entity` plus, if it's a ccFacet, its contour polyline and polygon
	//! mesh (the contourVertices data-holder cloud itself is deliberately excluded -- always
	//! invisible by design, see V14 in session-handoff.md). For a ccPlane (no composite
	//! children), this is just `{ entity }`.
	void collectVisibilityRelevantNodes(ccHObject* entity, std::vector<ccHObject*>& out)
	{
		if (!entity)
		{
			return;
		}
		out.push_back(entity);
		if (entity->isA(CC_TYPES::FACET))
		{
			ccFacet* facet = static_cast<ccFacet*>(entity);
			if (ccPolyline* contour = facet->getContour())
			{
				out.push_back(contour);
			}
			if (ccMesh* mesh = facet->getPolygon())
			{
				out.push_back(mesh);
			}
		}
	}

	//! R10g/B14: applies the anchor/highlight temp color to `entity`'s full
	//! collectVisibilityRelevantNodes() set, not just the entity itself -- otherwise a
	//! ccFacet anchor highlights invisibly (its mesh/contour render in their own, un-tinted
	//! color; see collectVisibilityRelevantNodes()'s doc comment).
	void setPlanarHighlight(ccHObject* entity, const ccColor::Rgb& color)
	{
		std::vector<ccHObject*> nodes;
		collectVisibilityRelevantNodes(entity, nodes);
		for (ccHObject* node : nodes)
		{
			node->setTempColor(color);
			node->enableTempColor(true);
		}
	}

	//! Counterpart to setPlanarHighlight().
	void clearPlanarHighlight(ccHObject* entity)
	{
		std::vector<ccHObject*> nodes;
		collectVisibilityRelevantNodes(entity, nodes);
		for (ccHObject* node : nodes)
		{
			node->enableTempColor(false);
		}
	}

	//! R9c/V2 finding: a bare ccHObject group is invisible+visibility-locked by default
	//! (ccHObject's base constructor) -- make our own results groups visible/unlockable
	//! from the start, same reasoning as the corner-point fix in createCornerEntity().
	ccHObject* makeResultsGroup(const QString& name)
	{
		ccHObject* group = new ccHObject(name);
		group->setVisible(true);
		group->lockVisibility(false);
		return group;
	}
}

qPlaneRelations::qPlaneRelations(QObject* parent)
	: QObject(parent)
	// M2: the shared qSemiAutoRecon resource -- ":/CC/plugin/qPlaneRelations/info.json" no longer
	// exists (this class isn't independently plugin-registered anymore, see this header's class
	// doc comment and M1's identical SeededPlanePlugin fix).
	, ccStdPluginInterface(":/CC/plugin/qSemiAutoRecon/info.json")
	, m_interactiveModeActive(false)
	, m_gesture(InteractiveGesture::PickTrim)
	, m_interactiveWindow(nullptr)
	, m_previousInteractionMode(ccGLWindowInterface::MODE_TRANSFORM_CAMERA)
	, m_hasAnchor(false)
	, m_anchorEntity(nullptr)
	, m_anchorPoint3D(0, 0, 0)
	, m_rubberBandVertices(nullptr)
	, m_rubberBand(nullptr)
	, m_anchorMarkerVertices(nullptr)
	, m_anchorMarker(nullptr)
	, m_holeRingVertices(nullptr)
	, m_holeRingPreview(nullptr)
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_resultsRoot(nullptr)
{
}

void qPlaneRelations::onNewSelection(const ccHObject::Container& selectedEntities)
{
	if (!m_action)
	{
		return;
	}

	// A cheap gate only: any non-empty selection enables the action. The exact count of
	// planar entities (>= 2 after recursive collection) is only known once we actually
	// collect, which happens on doAction().
	m_action->setEnabled(!selectedEntities.empty());
}

QList<QAction*> qPlaneRelations::getActions()
{
	// M2: vestigial -- qSemiAutoReconPlugin (the now-registered plugin) has its own QAction and
	// never calls this anymore (this class isn't independently plugin-registered any longer, see
	// this header's class doc comment). Kept as a harmless, still-compiling override rather than
	// ripped out wholesale (Batch 3 territory), same precedent as SeededPlanePlugin::getActions()
	// (M1); connect target updated so it still builds.
	if (!m_action)
	{
		m_action = new QAction(tr("Plane Relations"), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &qPlaneRelations::activateForEmbedding);
	}

	return { m_action };
}

void qPlaneRelations::logToConsole(const QString& message) const
{
	if (!m_app)
	{
		return;
	}
	m_app->dispToConsole(QStringLiteral("[qPlaneRelations] ") + message, ccMainAppInterface::STD_CONSOLE_MESSAGE);
}

void qPlaneRelations::configureB27Trace()
{
	m_b27TraceEnabled = false;
	m_b27TracePath.clear();

	const QString appDir = QCoreApplication::applicationDirPath();
	const QString markerPath = QDir(appDir).filePath(QString::fromLatin1(kB27TraceMarkerName));
	if (!QFileInfo::exists(markerPath))
	{
		return;
	}

	m_b27TraceEnabled = true;
	m_b27TracePath = QDir(appDir).filePath(QString::fromLatin1(kB27TraceLogName));
	traceB27(QStringLiteral("TRACE ENABLED marker=%1 preferredLog=%2").arg(markerPath, m_b27TracePath));
}

void qPlaneRelations::traceB27(const QString& message)
{
	if (!m_b27TraceEnabled)
	{
		return;
	}

	QString targetPath = m_b27TracePath;
	if (targetPath.isEmpty())
	{
		targetPath = QDir(QCoreApplication::applicationDirPath()).filePath(QString::fromLatin1(kB27TraceLogName));
	}

	const QString line = QStringLiteral("%1 | %2\n")
	                         .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
	                              message);
	if (appendCrashSafeTraceLine(targetPath, line))
	{
		m_b27TracePath = targetPath;
		return;
	}

	const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
	const QString fallbackPath = QDir(tempDir).filePath(QString::fromLatin1(kB27TraceLogName));
	if (!tempDir.isEmpty() && targetPath != fallbackPath && appendCrashSafeTraceLine(fallbackPath, line))
	{
		m_b27TracePath = fallbackPath;
		return;
	}

	m_b27TraceEnabled = false;
}

PlaneRelationsDialog* qPlaneRelations::activateForEmbedding()
{
	if (!m_app)
	{
		return nullptr;
	}

	if (!m_dialog)
	{
		if (m_app->getSelectedEntities().empty())
		{
			ccLog::Error("[qPlaneRelations] Select at least one entity containing planar entities.");
			return nullptr;
		}

		m_dialog = new PlaneRelationsDialog(m_app->getMainWindow());
		connect(m_dialog, &PlaneRelationsDialog::computeRequested, this, &qPlaneRelations::onComputeRequested);
		connect(m_dialog, &PlaneRelationsDialog::pickTrimButtonClicked, this, &qPlaneRelations::onPickTrimButtonClicked);
		connect(m_dialog, &PlaneRelationsDialog::closeCornerButtonClicked, this, &qPlaneRelations::onCloseCornerButtonClicked);
		connect(m_dialog, &PlaneRelationsDialog::markHoleButtonClicked, this, &qPlaneRelations::onMarkHoleButtonClicked);
		connect(m_dialog, &PlaneRelationsDialog::aboutToCloseWhileActive, this, &qPlaneRelations::onDialogClosingWhileActive);
		connect(m_dialog, &PlaneRelationsDialog::hidePointCloudsToggled, this, &qPlaneRelations::onHidePointCloudsToggled);
		connect(m_dialog, &PlaneRelationsDialog::hidePlanesToggled, this, &qPlaneRelations::onHidePlanesToggled);
		connect(m_dialog, &PlaneRelationsDialog::updateCornersRequested, this, &qPlaneRelations::onUpdateCornersRequested);
		connect(m_dialog, &PlaneRelationsDialog::regularizePlanesRequested, this, &qPlaneRelations::onRegularizePlanesRequested);
		connect(m_dialog, &PlaneRelationsDialog::undoRequested, this, &qPlaneRelations::onUndoRequested);
		connect(m_dialog, &PlaneRelationsDialog::redoRequested, this, &qPlaneRelations::onRedoRequested);
		connect(m_dialog, &PlaneRelationsDialog::exportDxfRequested, this, &qPlaneRelations::onExportDxfRequested);
		connect(m_dialog, &PlaneRelationsDialog::defineFrameButtonClicked, this, &qPlaneRelations::onDefineFrameButtonClicked);
		connect(m_dialog, &PlaneRelationsDialog::deleteFrameRequested, this, &qPlaneRelations::onDeleteFrameRequested);
		connect(m_dialog, &PlaneRelationsDialog::activeWorkingFrameChanged, this, &qPlaneRelations::onActiveWorkingFrameChanged);
	}

	// S2: (re-)populate the "Active frame:" combo on every activation -- cheap DB-tree scan
	// (findWorkingFramesRoot() only looks at m_app->dbRootObject()'s direct children), catches a
	// project that was loaded (or a frame deleted by other means) since the last time this tab
	// was open.
	refreshWorkingFrameCombo();

	configureB27Trace();
	if (m_b27TraceEnabled)
	{
		std::vector<unsigned> resultRootUids;
		collectResultsRootUidsRecursive(m_app ? m_app->dbRootObject() : nullptr, resultRootUids);
		traceB27(QStringLiteral("DialogOpen: resultsRoots count=%1 uids=%2")
		             .arg(resultRootUids.size())
		             .arg(formatUidList(resultRootUids)));
	}

	// R9c: opening the dialog is passive -- no computation, no deletion of existing
	// results, no new entities. Only the "Compute Relations" button (onComputeRequested)
	// triggers a run; see AGENTS.md/projectPlan.md R9c for the acceptance rationale.
	//
	// M2: show()/raise()/activateWindow() no longer happen here -- the dialog is embedded
	// into the outer SemiAutoReconDialog's "Trim & Relations" tab instead of shown top-level;
	// the wrapper (qSemiAutoReconPlugin::doAction(), tab-2 branch) show()/raise()/
	// activateWindow()s the OUTER dialog and switches to this tab, same division of
	// responsibility as SeededPlanePlugin::activateForEmbedding() (M1).
	return m_dialog;
}

void qPlaneRelations::abortActiveGestureForTabSwitch()
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	// stopInteractiveMode() itself already sets a generic "<mode> ended." status message
	// (see its own body) -- overwritten here afterwards with the tab-switch-specific one, so
	// the user sees WHY the mode stopped (mirrors SeededPlanePlugin::
	// abortActiveGestureForTabSwitch(), M1; unlike that precedent this also goes to the CC
	// console log, since a forced mid-gesture abort is arguably more handlungsrelevant than the
	// R12c doc comment's "purely informative" bar for setStatusMessage-only messages).
	stopInteractiveMode();

	if (m_dialog)
	{
		const QString message = tr("Interactive mode stopped (switched tab).");
		m_dialog->setStatusMessage(message);
		logToConsole(message);
	}
}

void qPlaneRelations::onComputeRequested()
{
	if (!m_dialog)
	{
		return;
	}
	// S2: cheap safety net -- catches a project loaded while this tab was already open (see
	// activateForEmbedding()'s own refresh, which only runs when the tab is (re-)activated).
	refreshWorkingFrameCombo();
	computeAndBuildResults(m_dialog->relationParams());
}

void qPlaneRelations::onUpdateCornersRequested()
{
	if (!m_app || !m_dialog)
	{
		return;
	}

	// R9h/B7: same scoping as Compute Relations (current selection's common ancestor) --
	// the natural workflow is to still have the relevant planes selected (they were needed
	// to open the dialog and/or Pick-Pair against in the first place).
	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
	if (collected.size() < 2)
	{
		const QString msg = tr("Update Corners: select at least 2 planar entities first.");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	std::vector<ccHObject*> sourceEntities;
	sourceEntities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		sourceEntities.push_back(item.entity);
	}
	ccHObject* commonParent = findCommonAncestor(sourceEntities);
	ccHObject* root = findExistingResultsRoot(commonParent);
	if (!root)
	{
		const QString msg = tr("Update Corners: no existing edges found for this selection.");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	// R10f/B13: redirects a source UniqueID a stored edge references to whichever facet
	// currently represents it, if that source has since been superseded by Pick & Trim --
	// otherwise such an edge would silently fail to resolve (its source is excluded from
	// `collected`) and never enter the corner computation.
	const std::unordered_map<unsigned, unsigned> supersessionRedirects =
	    PlanarEntityAdapter::collectSupersessionRedirects(m_app->getSelectedEntities());

	QStringList skipped;
	const int cornerCount = rebuildCornersFromExistingEdges(root, collected, supersessionRedirects, m_dialog->relationParams(), &skipped);

	QString message = tr("Update Corners: %1 corner(s) from existing edges.").arg(cornerCount);
	if (!skipped.isEmpty())
	{
		// R10f/B13: was a silent no-op before -- now names the count and the concrete reason
		// (source not in the current selection/collection, even after the redirect above).
		message += tr(" %1 edge(s) skipped: source not in selection.").arg(skipped.size());
	}
	m_dialog->setStatusMessage(message);
	logToConsole(message);
}

void qPlaneRelations::onRegularizePlanesRequested()
{
	if (!m_app || !m_dialog)
	{
		return;
	}

	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
	if (collected.empty())
	{
		const QString msg = tr("Regularize planes: select at least one planar entity first.");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	// S1 (D5): area + centroid per collected entity -- the engine's `id` is simply the index into
	// `collected`, opaque to PlaneRegularizer itself. Real polygon area is always computable from
	// a facet's/plane's own boundary (see PlaneRegularizer.h's RegularizerPlaneInfo::area doc
	// comment) -- unlike Reiter 1's seeds, Reiter-2 entities never need the point-count fallback.
	std::vector<RegularizerPlaneInfo> planeInfos;
	std::vector<CCVector3d> centroids;
	planeInfos.reserve(collected.size());
	centroids.reserve(collected.size());
	for (size_t i = 0; i < collected.size(); ++i)
	{
		double area = 0.0;
		CCVector3d centroid;
		PlaneRegularizer::computePolygonAreaAndCentroid(collected[i].surface.boundary, area, centroid);

		RegularizerPlaneInfo info;
		info.id = static_cast<int>(i);
		info.normal = collected[i].surface.normal;
		info.centroid = centroid;
		info.area = area;
		planeInfos.push_back(info);
		centroids.push_back(centroid);
	}

	const double toleranceDeg = m_dialog->snapToleranceDeg();
	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planeInfos, toleranceDeg);
	if (proposals.empty())
	{
		const QString msg = tr("Regularize planes: no plane within %1 deg of horizontal/vertical -- nothing to do.").arg(toleranceDeg, 0, 'f', 2);
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	// Report is mandatory (Johannes, 2026-07-19) -- nothing in the scene is touched before the
	// user reviews and confirms. Snap-target label mirrors the engine's own classification, with
	// the family leader's NAME resolved for readability (the engine only knows its opaque `id`).
	std::vector<RegularizeReportRow> rows;
	rows.reserve(proposals.size());
	for (const RegularizerSnapProposal& proposal : proposals)
	{
		RegularizeReportRow row;
		row.id = proposal.id;
		row.planeName = collected[static_cast<size_t>(proposal.id)].entity->getName();
		row.deviationDeg = proposal.deviationDeg;
		if (proposal.kind == RegularizerSnapKind::Horizontal)
		{
			row.snapTarget = tr("Horizontal");
		}
		else if (proposal.isFamilyLeader)
		{
			row.snapTarget = tr("Vertical (leads family)");
		}
		else
		{
			const QString leaderName = collected[static_cast<size_t>(proposal.familyLeaderId)].entity->getName();
			row.snapTarget = tr("Vertical (family of '%1')").arg(leaderName);
		}
		rows.push_back(row);
	}

	RegularizeReportDialog reportDialog(rows, m_dialog);
	if (reportDialog.exec() != QDialog::Accepted)
	{
		const QString msg = tr("Regularize planes: cancelled, no changes made.");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	const std::vector<RegularizeReportRow> resolvedRows = reportDialog.rows();

	// R11d/B18-style single combined undo entry for the WHOLE run (Johannes, 2026-07-19: "EIN
	// Undo-Schritt fuer den ganzen Lauf, nicht je Ebene") -- UndoEntry already natively supports
	// multiple created/superseded entities per entry (see performCloseCorner()'s identical
	// precedent), so no new undo mechanism was needed.
	UndoEntry undoEntry;
	std::vector<ccHObject*> touchedSourceEntities;
	QStringList summaryLines;

	for (const RegularizeReportRow& row : resolvedRows)
	{
		if (!row.apply)
		{
			continue;
		}
		const RegularizerSnapProposal* proposal = nullptr;
		for (const RegularizerSnapProposal& candidate : proposals)
		{
			if (candidate.id == row.id)
			{
				proposal = &candidate;
				break;
			}
		}
		if (!proposal)
		{
			continue; // defensive -- every report row was built from a proposal, should not happen
		}

		const size_t index = static_cast<size_t>(row.id);
		ccHObject* sourceEntity = collected[index].entity;
		const PlanarSurface& sourceSurface = collected[index].surface;
		const CCVector3d& centroid = centroids[index];

		const std::vector<CCVector3d> rotatedBoundary =
		    PlaneRegularizer::rotateBoundaryToNormal(sourceSurface.boundary, centroid, sourceSurface.normal, proposal->newNormal);
		const double newD = proposal->newNormal.dot(centroid);
		const QString snapKindLabel = (proposal->kind == RegularizerSnapKind::Horizontal) ? QStringLiteral("Horizontal") : QStringLiteral("Vertical");
		ccHObject* familyLeaderEntity = (proposal->kind == RegularizerSnapKind::Vertical && !proposal->isFamilyLeader)
		    ? collected[static_cast<size_t>(proposal->familyLeaderId)].entity
		    : nullptr;

		ccHObject* newFacet = createRegularizedFacetEntity(sourceEntity, rotatedBoundary, proposal->newNormal, newD,
		                                                    snapKindLabel, proposal->deviationDeg, familyLeaderEntity);
		if (!newFacet)
		{
			logToConsole(tr("Regularize planes: failed to build the regularized ccFacet for '%1' -- skipped.").arg(sourceEntity->getName()));
			continue;
		}

		supersedeSource(sourceEntity, undoEntry);
		undoEntry.createdEntityUids.push_back(newFacet->getUniqueID());
		touchedSourceEntities.push_back(sourceEntity);

		// Per-plane summary (Johannes, 2026-07-19 spec point "Verschlechterung ausweisen"): angle
		// change is always available; an RMS column is deliberately NOT computed here -- see
		// docs/session-handoff.md "S1 umgesetzt" for why (Trim & Relations entities carry no
		// persisted point-index basis back to their source cloud, only a boundary polygon).
		summaryLines << tr("'%1' -> %2, angle change %3 deg")
		                    .arg(newFacet->getName(), row.snapTarget, QString::number(row.deviationDeg, 'f', 2));
	}

	if (undoEntry.createdEntityUids.empty())
	{
		const QString msg = tr("Regularize planes: no plane applied -- no changes made.");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	undoEntry.description = tr("Regularize %1 plane(s)").arg(undoEntry.createdEntityUids.size());

	// Refresh affected relations/corners via the EXISTING machinery (Johannes' spec: "mit der
	// VORHANDENEN Maschinerie" -- same maintainAffectedEdges()/rebuildCornersFromExistingEdges()
	// calls performTrim()/performCloseCorner() already use after replacing source entities).
	ccHObject* commonParent = findCommonAncestor(touchedSourceEntities);
	ccHObject* root = findExistingResultsRoot(commonParent);
	int cornerCount = 0;
	int maintainedEdgeCount = 0;
	if (root)
	{
		const RelationParams params = m_dialog->relationParams();
		const MaintainEdgesResult maintainResult = maintainAffectedEdges(root, commonParent, {}, params, undoEntry);
		maintainedEdgeCount = maintainResult.maintainedCount;

		const ccHObject::Container parentSelection = { commonParent };
		const std::vector<PlanarEntityAdapter::CollectedEntity> refreshedCollected = PlanarEntityAdapter::collect(parentSelection);
		const std::unordered_map<unsigned, unsigned> refreshedRedirects = PlanarEntityAdapter::collectSupersessionRedirects(parentSelection);
		QStringList skippedEdges;
		cornerCount = rebuildCornersFromExistingEdges(root, refreshedCollected, refreshedRedirects, params, &skippedEdges);
		undoEntry.cornerRootUid = root->getUniqueID();
	}

	pushUndoEntry(std::move(undoEntry));
	refreshResultsView();

	QString message = tr("Regularize planes: %1 plane(s) applied.").arg(summaryLines.size());
	if (root)
	{
		message += tr(" %1 corner(s), %2 other edge(s) refreshed.").arg(cornerCount).arg(maintainedEdgeCount);
	}
	m_dialog->setStatusMessage(message);
	logToConsole(message);
	for (const QString& line : summaryLines)
	{
		logToConsole(QStringLiteral("Regularize planes: %1").arg(line));
	}
}

ccPolyline* qPlaneRelations::createEdgeEntity(const PlaneRelation& relation, ccHObject* entityA,
                                              ccHObject* entityB, bool interactive)
{
	const QString nameA = entityA->getName();
	const QString nameB = entityB->getName();

	ccPointCloud* vertices = new ccPointCloud();
	if (!vertices->reserve(2))
	{
		delete vertices;
		return nullptr;
	}
	vertices->addPoint(toCCVector3(relation.edgeStart));
	vertices->addPoint(toCCVector3(relation.edgeEnd));

	ccPolyline* edge = new ccPolyline(vertices);
	edge->addChild(vertices);
	if (!edge->reserve(2))
	{
		delete edge; // deletes the child vertices cloud too (DP_PARENT_OF_OTHER default)
		return nullptr;
	}
	// Open 2-point line, not a closed contour (deviates from the ccFacet.cpp:265-269
	// template on purpose, see projectPlan.md Abschnitt 3 -- setClosed(false)).
	edge->addPointIndex(0, 2);
	edge->setClosed(false);
	edge->setName(QString("Edge %1 ∩ %2").arg(nameA, nameB));

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = interactive ? QStringLiteral("InteractiveEdge") : QStringLiteral("IntersectionEdge");
	metadata[kMetaAngleDeg] = relation.angleDeg;
	metadata[kMetaOrthogonal] = relation.orthogonal;
	metadata[kMetaLength] = relation.edgeLength;
	metadata[kMetaSourceA] = nameA;
	metadata[kMetaSourceB] = nameB;
	metadata[kMetaSourceAUniqueId] = entityA->getUniqueID();
	metadata[kMetaSourceBUniqueId] = entityB->getUniqueID();
	// R20: .bin-stable counterpart to SourceA/BUniqueID above (runtime UID, does not survive a
	// reload, V82) -- backfills entityA/B's own SASR.EntityId if either predates R20 tagging.
	metadata[EntityIdRegistry::kMetaEdgeFacetIdA] = ensureEntityId(entityA);
	metadata[EntityIdRegistry::kMetaEdgeFacetIdB] = ensureEntityId(entityB);
	metadata[kMetaDirX] = relation.edgeDirection.x;
	metadata[kMetaDirY] = relation.edgeDirection.y;
	metadata[kMetaDirZ] = relation.edgeDirection.z;
	metadata[kMetaExtended] = (relation.extendedStart || relation.extendedEnd);
	metadata[kMetaClippedLength] = relation.clippedLength;
	metadata[kMetaSource] = interactive ? QString(kSourceInteractive) : QString(kSourceAuto);
	if (interactive)
	{
		metadata[kMetaForced] = relation.forced;
	}
	edge->setMetaData(metadata, true);

	return edge;
}

ccPointCloud* qPlaneRelations::createCornerEntity(const CornerPoint& corner, ccHObject* entityA,
                                                  ccHObject* entityB, ccHObject* entityC)
{
	if (!entityA || !entityB || !entityC)
	{
		return nullptr;
	}
	const QString nameA = entityA->getName();
	const QString nameB = entityB->getName();
	const QString nameC = entityC->getName();

	ccPointCloud* cloud = new ccPointCloud();
	if (!cloud->reserve(1))
	{
		delete cloud;
		return nullptr;
	}
	cloud->addPoint(toCCVector3(corner.position));
	cloud->setName(QString("Corner %1 ∩ %2 ∩ %3").arg(nameA, nameB, nameC));
	cloud->setPointSize(kCornerPointSize);
	cloud->setColor(kCornerColor);
	cloud->showColors(true);
	// R9c/V2 finding: a bare ccPointCloud is NOT visible by default (ccHObject's base
	// constructor sets visible=false, lockVisibility=true; unlike ccPolyline, which
	// overrides this itself) -- without this, corner markers are silently invisible and
	// can't even be un-hidden via the Properties panel (locked).
	cloud->setVisible(true);
	cloud->lockVisibility(false);

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = QStringLiteral("CornerPoint");
	metadata[kMetaSourceA] = nameA;
	metadata[kMetaSourceB] = nameB;
	metadata[kMetaSourceC] = nameC;
	metadata[kMetaEdgeCount] = corner.edgeCount;
	// R20: .bin-stable facet-id triple (backfills SASR.EntityId on entityA/B/C if any predates
	// R20 tagging) -- the corner-type distinguisher stays kMetaEdgeCount above (2 or 3, already
	// .bin-stable, see EntityIdRegistry.h's doc comment / docs/metadataKeys.md), no new key
	// needed for that.
	metadata[EntityIdRegistry::kMetaCornerFacetIdA] = ensureEntityId(entityA);
	metadata[EntityIdRegistry::kMetaCornerFacetIdB] = ensureEntityId(entityB);
	metadata[EntityIdRegistry::kMetaCornerFacetIdC] = ensureEntityId(entityC);
	// R9d: corner points only ever come from a "Compute Relations" run.
	metadata[kMetaSource] = QString(kSourceAuto);
	cloud->setMetaData(metadata, true);

	return cloud;
}

ccHObject* qPlaneRelations::createTrimmedFacetEntity(ccHObject* sourceEntity, const PlanarSurface& sourceSurface,
                                                     const std::vector<CCVector3d>& polygon, ccHObject* cutterEntity,
                                                     const CCVector3d& keepPoint,
                                                     const std::vector<TrimConstraint>& appliedConstraints,
                                                     const std::vector<TrimConstraint>& overriddenConstraints)
{
	if (!sourceEntity || !cutterEntity || polygon.size() < 3)
	{
		return nullptr;
	}

	ccPointCloud* cloud = new ccPointCloud();
	if (!cloud->reserve(static_cast<unsigned>(polygon.size())))
	{
		delete cloud;
		return nullptr;
	}
	for (const CCVector3d& p : polygon)
	{
		cloud->addPoint(toCCVector3(p));
	}

	// Explicit plane equation: the polygon already lies exactly in the source's plane, so
	// ccFacet::Create() doesn't need to (and shouldn't) re-fit it from the points -- avoids a
	// redundant least-squares refit of an already-known plane. Convex hull, maxEdgeLength=0
	// (Plan A, R10-V0: reproduces a convex input polygon's contour, including the degenerate
	// quad-to-triangle case, without touching getSurface() -- that getter is dead code, see
	// projectPlan.md R10-V0).
	const PointCoordinateType planeEquation[4] = {
		static_cast<PointCoordinateType>(sourceSurface.normal.x),
		static_cast<PointCoordinateType>(sourceSurface.normal.y),
		static_cast<PointCoordinateType>(sourceSurface.normal.z),
		static_cast<PointCoordinateType>(sourceSurface.d)
	};
	// transferOwnership=true (qFacets' own usage pattern, qFacets.cpp:540): the facet takes
	// over `cloud`'s lifetime, no separate delete needed on success.
	ccFacet* facet = ccFacet::Create(cloud, /*maxEdgeLength=*/0, /*transferOwnership=*/true, planeEquation);
	if (!facet)
	{
		delete cloud;
		return nullptr;
	}

	// R10d/B11: without CGAL, ccFacet::Create() leaves the facet with a contour but no
	// polygon mesh (silently -- see ensureFacetPolygonMesh() doc comment). Not fatal to the
	// facet's construction (hence the plausible RMS Johannes observed in the B11 report),
	// but the facet then renders as an outline only. Failure here is deliberately non-fatal --
	// still better to have a pickable, contour-only facet than none at all.
	ensureFacetPolygonMesh(facet);

	// R11g/B22: normalize to exactly one "(trimmed)" suffix, however many prior generations
	// this facet's source name already accumulated.
	facet->setName(stripTrimmedSuffix(sourceEntity->getName()) + QStringLiteral(" (trimmed)"));
	facet->setVisible(true);
	facet->lockVisibility(false);

	// R11d/B18: chain(new) = chain(sourceEntity) + [UID(sourceEntity)] -- read sourceEntity's
	// OWN chain first (empty if sourceEntity is an "original", i.e. not itself a previously
	// plugin-created trim facet) so a chain of re-trims accumulates every ancestor, not just
	// the immediate one.
	QStringList trimSourceChain;
	if (sourceEntity->hasMetaData(kMetaTrimSourceChain))
	{
		trimSourceChain = sourceEntity->getMetaData(kMetaTrimSourceChain).toStringList();
	}
	trimSourceChain.push_back(QString::number(sourceEntity->getUniqueID()));

	// R11i/B21: constraints(new) = constraints(sourceEntity) + appliedConstraints -- same
	// accumulation pattern as trimSourceChain above.
	std::vector<TrimConstraint> trimConstraints = PlanarEntityAdapter::readTrimConstraints(sourceEntity);
	trimConstraints.insert(trimConstraints.end(), appliedConstraints.begin(), appliedConstraints.end());

	// R11k: strip every entry this operation overrode (from either source) -- an overridden
	// constraint must not persist as a ghost gate on the new facet.
	if (!overriddenConstraints.empty())
	{
		std::vector<TrimConstraint> filtered;
		filtered.reserve(trimConstraints.size());
		for (const TrimConstraint& c : trimConstraints)
		{
			const bool wasOverridden = std::any_of(overriddenConstraints.begin(), overriddenConstraints.end(),
			                                       [&c](const TrimConstraint& o) { return isSamePlaneConstraint(c, o.normal, o.d); });
			if (!wasOverridden)
			{
				filtered.push_back(c);
			}
		}
		trimConstraints = std::move(filtered);
	}

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaSource] = QString(kSourceInteractive);
	metadata[kMetaTrimSourceUniqueId] = sourceEntity->getUniqueID();
	metadata[kMetaTrimCutterUniqueId] = cutterEntity->getUniqueID();
	metadata[kMetaTrimSourceChain] = trimSourceChain;
	metadata[kMetaTrimConstraints] = serializeConstraints(trimConstraints);
	metadata[kMetaKeepPointX] = keepPoint.x;
	metadata[kMetaKeepPointY] = keepPoint.y;
	metadata[kMetaKeepPointZ] = keepPoint.z;
	// R20: .bin-stable identity for the new facet, plus its .bin-stable lineage pointer to the
	// source (parallels kMetaTrimSourceUniqueId above, which is runtime-UID-based and therefore
	// session-local only, V82) -- ensureEntityId() backfills sourceEntity's own SASR.EntityId if
	// it predates R20 tagging (or was never created by this plugin) before reading it.
	metadata[EntityIdRegistry::kMetaSupersedesId] = ensureEntityId(sourceEntity);
	metadata[EntityIdRegistry::kMetaEntityId] = allocateEntityId();
	facet->setMetaData(metadata, true);

	// R10b: sibling of the source (same parent), NOT under the results root -- reuses
	// attachResultsRoot()'s "already-parented, then addToDB()" pattern (it isn't
	// root-specific despite the name, see its own doc comment).
	// R17: autoExpand=false -- the facet's contour/mesh children are never user-selection-
	// relevant, so the facet should appear collapsed in the DB tree.
	attachResultsRoot(facet, sourceEntity->getParent(), false);

	// R10c/V16 fix: ccHObject::addChild() (called by attachResultsRoot() above, since
	// sourceEntity's parent already has a display) sets the display only on `facet` itself,
	// not recursively -- but ccFacet::Create() already built its mesh/contour/vertices
	// children *before* the facet had any display, so those children are left with
	// getDisplay()==nullptr. MainWindow::addToDB()'s own recursive fallback
	// (setDisplay_recursive() if the object has none) never fires either, because `facet`
	// already has a (non-null) display by the time addToDB() runs. Left unfixed, the
	// contour polyline/mesh -- the facet's actually-visible geometry -- fail
	// ccHObject::draw()'s "m_currentDisplay == context.display" gate regardless of
	// setVisible()/lockVisibility() (see session-handoff.md V14-V16): the facet's own
	// visible/lock state is already correct (ccFacet's constructor sets it), so this display
	// propagation is the actual and only fix needed.
	if (ccGenericGLDisplay* display = sourceEntity->getDisplay())
	{
		facet->setDisplay_recursive(display);
	}

	return facet;
}

ccHObject* qPlaneRelations::createRegularizedFacetEntity(ccHObject* sourceEntity, const std::vector<CCVector3d>& polygon,
                                                          const CCVector3d& newNormal, double newD,
                                                          const QString& snapKindLabel, double deviationDeg,
                                                          ccHObject* familyLeaderEntity)
{
	if (!sourceEntity || polygon.size() < 3)
	{
		return nullptr;
	}

	ccPointCloud* cloud = new ccPointCloud();
	if (!cloud->reserve(static_cast<unsigned>(polygon.size())))
	{
		delete cloud;
		return nullptr;
	}
	for (const CCVector3d& p : polygon)
	{
		cloud->addPoint(toCCVector3(p));
	}

	// Explicit plane equation, same reasoning as createTrimmedFacetEntity(): the rotated polygon
	// already lies exactly in the new plane (PlaneRegularizer::rotateBoundaryToNormal() is a rigid
	// rotation about the boundary's own centroid), so ccFacet::Create() must not re-fit it.
	const PointCoordinateType planeEquation[4] = {
		static_cast<PointCoordinateType>(newNormal.x),
		static_cast<PointCoordinateType>(newNormal.y),
		static_cast<PointCoordinateType>(newNormal.z),
		static_cast<PointCoordinateType>(newD)
	};
	ccFacet* facet = ccFacet::Create(cloud, /*maxEdgeLength=*/0, /*transferOwnership=*/true, planeEquation);
	if (!facet)
	{
		delete cloud;
		return nullptr;
	}
	ensureFacetPolygonMesh(facet);

	facet->setName(stripTrimmedSuffix(sourceEntity->getName()) + QStringLiteral(" (regularized)"));
	facet->setVisible(true);
	facet->lockVisibility(false);

	// S1: chain(new) = chain(sourceEntity) + [UID(sourceEntity)] -- identical accumulation pattern
	// to createTrimmedFacetEntity(), so a regularized facet's own lineage (and any later re-trim's)
	// still resolves back through it.
	QStringList trimSourceChain;
	if (sourceEntity->hasMetaData(kMetaTrimSourceChain))
	{
		trimSourceChain = sourceEntity->getMetaData(kMetaTrimSourceChain).toStringList();
	}
	trimSourceChain.push_back(QString::number(sourceEntity->getUniqueID()));

	// Prior trim constraints (real cuts already applied to sourceEntity) carry over UNCHANGED: each
	// TrimConstraint is an absolute world-space half-space (normal/d) independent of this facet's
	// own plane orientation, so a pure rotation of the facet's plane doesn't invalidate any of them.
	const std::vector<TrimConstraint> trimConstraints = PlanarEntityAdapter::readTrimConstraints(sourceEntity);

	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaSource] = QString(kSourceInteractive);
	metadata[kMetaTrimSourceUniqueId] = sourceEntity->getUniqueID();
	metadata[kMetaTrimSourceChain] = trimSourceChain;
	metadata[kMetaTrimConstraints] = serializeConstraints(trimConstraints);
	metadata[kMetaRegularizeSnapKind] = snapKindLabel;
	metadata[kMetaRegularizeDeviationDeg] = deviationDeg;
	if (familyLeaderEntity && familyLeaderEntity != sourceEntity)
	{
		metadata[kMetaRegularizeFamilyLeaderUniqueId] = familyLeaderEntity->getUniqueID();
	}
	// R20: same .bin-stable identity/lineage pair as createTrimmedFacetEntity() -- see that
	// method's own R20 doc comment.
	metadata[EntityIdRegistry::kMetaSupersedesId] = ensureEntityId(sourceEntity);
	metadata[EntityIdRegistry::kMetaEntityId] = allocateEntityId();
	facet->setMetaData(metadata, true);

	// Sibling of the source (same parent), never under the results root -- same convention as
	// createTrimmedFacetEntity(). R17: autoExpand=false, same rationale (contour/mesh children
	// aren't user-selection-relevant).
	attachResultsRoot(facet, sourceEntity->getParent(), false);

	if (ccGenericGLDisplay* display = sourceEntity->getDisplay())
	{
		facet->setDisplay_recursive(display);
	}

	return facet;
}

void qPlaneRelations::supersedeSource(ccHObject* source, UndoEntry& undoEntry)
{
	if (!source)
	{
		return;
	}

	// R11d/B18: plugin-owned trim facet (has its own TrimSourceUniqueID, i.e. it was itself
	// created by an earlier Pick & Trim/Close Corner run) -- delete outright instead of piling
	// up hidden intermediate generations. Snapshot first (geometry+metadata+parent), purge
	// tracked raw-pointer state (R10h/V26), then remove.
	if (source->isA(CC_TYPES::FACET) && source->hasMetaData(kMetaTrimSourceUniqueId))
	{
		const unsigned sourceUid = source->getUniqueID();
		const QString sourceName = source->getName();
		traceB27(QStringLiteral("Supersede/Delete: entry uid=%1 name=\"%2\" isTrimFacet=yes selected=%3")
		             .arg(sourceUid)
		             .arg(sourceName)
		             .arg(source->isSelected() ? QStringLiteral("yes") : QStringLiteral("no")));
		DeletedSourceSnapshot snapshot;
		const bool snapshotBuilt = buildFacetSnapshot(source, snapshot);
		if (snapshotBuilt)
		{
			undoEntry.deletedSourceSnapshots.push_back(std::move(snapshot));
		}
		traceB27(QStringLiteral("Supersede/Delete: after buildFacetSnapshot uid=%1 success=%2")
		             .arg(sourceUid)
		             .arg(snapshotBuilt ? QStringLiteral("yes") : QStringLiteral("no")));
		const TrackedStatePurgeResult purgeResult = purgeEntityFromTrackedState(sourceUid, source);
		traceB27(QStringLiteral("Supersede/Delete: after purgeEntityFromTrackedState uid=%1 selectionCleanup=%2 highlightCleanup=%3 slotsCleared=%4 gestureAborted=%5")
		             .arg(sourceUid)
		             .arg(purgeResult.selectionCleared ? QStringLiteral("yes") : QStringLiteral("no"))
		             .arg(purgeResult.highlightCleared ? QStringLiteral("yes") : QStringLiteral("no"))
		             .arg(purgeResult.slotsCleared ? QStringLiteral("yes") : QStringLiteral("no"))
		             .arg(purgeResult.gestureAborted ? QStringLiteral("yes") : QStringLiteral("no")));
		ccLog::Print(QString("[qPlaneRelations] supersedeSource(): '%1' is a plugin-owned trim facet -- deleted (not hidden).")
		                 .arg(sourceName));
		if (m_app)
		{
			traceB27(QStringLiteral("Supersede/Delete: before remove uid=%1 api=ccMainAppInterface::removeFromDB(autoDelete=true)")
			             .arg(sourceUid));
			m_app->removeFromDB(source, true);
			traceB27(QStringLiteral("Supersede/Delete: after remove uid=%1").arg(sourceUid));
		}
		traceB27(QStringLiteral("Supersede/Delete: exit uid=%1").arg(sourceUid));
		return;
	}

	// "Original" source (ccPlane, or a foreign ccFacet this plugin never created) -- never
	// delete, hide (composite-aware) and tag Superseded instead (R10b Punkt 5 / R10h).
	std::vector<ccHObject*> nodes;
	collectVisibilityRelevantNodes(source, nodes);
	for (ccHObject* node : nodes)
	{
		node->setVisible(false);
	}
	QVariantMap metadata;
	metadata[kMetaSuperseded] = true;
	source->setMetaData(metadata, true);
	undoEntry.supersededSourceUids.push_back(source->getUniqueID());
	ccLog::Print(QString("[qPlaneRelations] supersedeSource(): '%1' superseded (hidden, %2 visibility node(s)).")
	                 .arg(source->getName()).arg(nodes.size()));
}

bool qPlaneRelations::buildFacetSnapshot(ccHObject* facet, DeletedSourceSnapshot& outSnapshot) const
{
	if (!facet || !facet->isA(CC_TYPES::FACET))
	{
		return false;
	}
	PlanarSurface surface;
	if (!PlanarEntityAdapter::fromFacet(static_cast<ccFacet*>(facet), surface) || surface.boundary.size() < 3)
	{
		return false;
	}
	outSnapshot.name = facet->getName();
	outSnapshot.boundary = surface.boundary;
	outSnapshot.normal = surface.normal;
	outSnapshot.d = surface.d;
	outSnapshot.metadata = facet->metaData();
	ccHObject* parent = facet->getParent();
	outSnapshot.parentUid = parent ? parent->getUniqueID() : 0;
	outSnapshot.originalUid = facet->getUniqueID();
	return true;
}

ccHObject* qPlaneRelations::restoreDeletedFacet(const DeletedSourceSnapshot& snapshot)
{
	traceB27(QStringLiteral("RestoreDeletedFacet: entry originalUid=%1 parentUid=%2 vertices=%3")
	             .arg(snapshot.originalUid)
	             .arg(snapshot.parentUid)
	             .arg(snapshot.boundary.size()));
	if (!m_app || snapshot.boundary.size() < 3)
	{
		traceB27(QStringLiteral("RestoreDeletedFacet: exit success=no reason=precondition"));
		return nullptr;
	}

	ccPointCloud* cloud = new ccPointCloud();
	if (!cloud->reserve(static_cast<unsigned>(snapshot.boundary.size())))
	{
		delete cloud;
		traceB27(QStringLiteral("RestoreDeletedFacet: exit success=no reason=reserve-cloud"));
		return nullptr;
	}
	for (const CCVector3d& p : snapshot.boundary)
	{
		cloud->addPoint(toCCVector3(p));
	}

	const PointCoordinateType planeEquation[4] = {
		static_cast<PointCoordinateType>(snapshot.normal.x),
		static_cast<PointCoordinateType>(snapshot.normal.y),
		static_cast<PointCoordinateType>(snapshot.normal.z),
		static_cast<PointCoordinateType>(snapshot.d)
	};
	ccFacet* facet = ccFacet::Create(cloud, /*maxEdgeLength=*/0, /*transferOwnership=*/true, planeEquation);
	if (!facet)
	{
		delete cloud;
		traceB27(QStringLiteral("RestoreDeletedFacet: exit success=no reason=create-facet"));
		return nullptr;
	}
	ensureFacetPolygonMesh(facet);

	facet->setName(snapshot.name);
	facet->setVisible(true);
	facet->lockVisibility(false);
	// R11h: verbatim metadata restore (TrimSourceChain, TrimConstraints, TrimSourceUniqueID,
	// Source, SchemaVersion, everything) -- see DeletedSourceSnapshot::metadata's doc comment.
	facet->setMetaData(snapshot.metadata, true);

	// R11d: reattach under the original parent if it still exists (R11a "already gone"
	// precedent otherwise -- fall back to the DB root rather than fail/crash).
	ccHObject* dbRoot = m_app->dbRootObject();
	ccHObject* parent = (dbRoot && snapshot.parentUid != 0) ? dbRoot->find(snapshot.parentUid) : nullptr;
	traceB27(QStringLiteral("RestoreDeletedFacet: before attach newUid=%1 parentResolvedUid=%2")
	             .arg(facet->getUniqueID())
	             .arg(parent ? parent->getUniqueID() : 0));
	// R17: autoExpand=false -- restored facets must appear collapsed in the DB tree, same as
	// freshly created ones (createTrimmedFacetEntity()'s attachResultsRoot() call above).
	attachResultsRoot(facet, parent ? parent : dbRoot, false);

	if (ccGenericGLDisplay* display = parent ? parent->getDisplay() : nullptr)
	{
		facet->setDisplay_recursive(display);
	}

	traceB27(QStringLiteral("RestoreDeletedFacet: exit success=yes newUid=%1").arg(facet->getUniqueID()));
	return facet;
}

ccPolyline* qPlaneRelations::findExistingEdgeForPair(ccHObject* root, ccHObject* entityA, ccHObject* entityB) const
{
	if (!root || !entityA || !entityB)
	{
		return nullptr;
	}

	// R11e/B18-Rest: entityA/entityB's own UID plus every ancestor UID in their own
	// TrimSourceChain -- an edge stored against ANY of these (from an earlier generation) is
	// recognized as the same pair, however many re-trim generations lie in between.
	const std::vector<unsigned> lineageA = lineageUids(entityA);
	const std::vector<unsigned> lineageB = lineageUids(entityB);
	auto inLineage = [](const std::vector<unsigned>& lineage, unsigned uid) {
		return std::find(lineage.begin(), lineage.end(), uid) != lineage.end();
	};

	auto groupFindPair = [&](ccHObject* group) -> ccPolyline* {
		if (!group)
		{
			return nullptr;
		}
		for (unsigned i = 0; i < group->getChildrenNumber(); ++i)
		{
			ccHObject* child = group->getChild(i);
			if (!child || !child->isKindOf(CC_TYPES::POLY_LINE))
			{
				continue;
			}
			if (!child->hasMetaData(kMetaSourceAUniqueId) || !child->hasMetaData(kMetaSourceBUniqueId))
			{
				continue;
			}
			const unsigned a = child->getMetaData(kMetaSourceAUniqueId).toUInt();
			const unsigned b = child->getMetaData(kMetaSourceBUniqueId).toUInt();
			if ((inLineage(lineageA, a) && inLineage(lineageB, b)) || (inLineage(lineageA, b) && inLineage(lineageB, a)))
			{
				return static_cast<ccPolyline*>(child);
			}
		}
		return nullptr;
	};

	if (ccPolyline* found = groupFindPair(root))
	{
		return found;
	}
	return groupFindPair(findInteractiveGroup(root));
}

ccPolyline* qPlaneRelations::createOrUpdatePairEdge(ccHObject* root, ccHObject* interactiveGroup, ccHObject* entityA,
                                                    const PlanarSurface& surfaceA, ccHObject* entityB, const PlanarSurface& surfaceB,
                                                    std::vector<CCVector3d> contactCandidates, const RelationParams& params,
                                                    UndoEntry& undoEntry, const CCVector3d* hardClampPoint)
{
	if (!entityA || !entityB || !interactiveGroup)
	{
		return nullptr;
	}

	ccPolyline* existingEdge = findExistingEdgeForPair(root, entityA, entityB);
	const bool haveOldSegment = existingEdge && existingEdge->size() >= 2;
	const CCVector3d oldStart = haveOldSegment ? toCCVector3d(*existingEdge->getPoint(0)) : CCVector3d(0, 0, 0);
	const CCVector3d oldEnd = haveOldSegment ? toCCVector3d(*existingEdge->getPoint(1)) : CCVector3d(0, 0, 0);

	// R11i/V34/B21: `hardClampPoint` (Close Corner's own corner point P) is a hard boundary on
	// this pair's line, not just one more min/max candidate -- an old edge segment reaching
	// PAST P (on P's own side, e.g. a stale segment from before R11i/before the corresponding
	// prior trim) must not silently pull the new segment beyond P. Concrete repro this guards
	// against (V34): old edge = [t=-5, t=2] on this line, new trim's own contacts only reach
	// [t=0, t=1], P sits at t=1 (the "max" end) -- naive unionSegmentOnLine() of everything
	// would extend to t=-5 (WRONG: far past P in the direction P itself bounds); the clamp below
	// keeps the max end at max(1, 2)=2 (old contribution on the SAME side as P, fine) while
	// discarding -5 entirely once it's confirmed to lie on P's own side.
	bool skipReplacementEntirely = false;
	if (hardClampPoint)
	{
		if (haveOldSegment)
		{
			std::vector<CCVector3d> newOnly = contactCandidates;
			newOnly.push_back(*hardClampPoint);
			const std::pair<CCVector3d, CCVector3d> newReach = unionSegmentOnLine(newOnly);
			CCVector3d dir = newReach.second - newReach.first;
			const double dirLen = dir.norm();
			if (dirLen > 1e-9)
			{
				dir /= dirLen;
				auto tOf = [&](const CCVector3d& p) { return (p - newReach.first).dot(dir); };
				const double tMaxNew = tOf(newReach.second); // tMinNew is 0 by construction
				const double tP = tOf(*hardClampPoint);
				const bool pIsMinEnd = std::fabs(tP - 0.0) <= std::fabs(tP - tMaxNew);
				const double tOldA = tOf(oldStart);
				const double tOldB = tOf(oldEnd);
				const double tOldLo = std::min(tOldA, tOldB);
				const double tOldHi = std::max(tOldA, tOldB);
				constexpr double kClampEpsilon = 1e-6;

				if (pIsMinEnd && tOldHi < -kClampEpsilon)
				{
					// Old edge lies ENTIRELY beyond P on P's own side -- per R11i spec, leave
					// it untouched rather than silently shortening/discarding it.
					skipReplacementEntirely = true;
				}
				else if (!pIsMinEnd && tOldLo > tMaxNew + kClampEpsilon)
				{
					skipReplacementEntirely = true;
				}
				else
				{
					double tFinalMin = 0.0;
					double tFinalMax = tMaxNew;
					if (pIsMinEnd)
					{
						tFinalMax = std::max(tFinalMax, tOldHi); // far end still accretes normally
					}
					else
					{
						tFinalMin = std::min(tFinalMin, tOldLo);
					}
					contactCandidates = { newReach.first + dir * tFinalMin, newReach.first + dir * tFinalMax };
				}
			}
			else
			{
				contactCandidates = newOnly; // degenerate direction (all points coincide)
			}
		}
		else
		{
			contactCandidates.push_back(*hardClampPoint);
		}
	}

	if (skipReplacementEntirely)
	{
		{
			const QString msg = tr("Close Corner: existing edge for '%1'/'%2' lies entirely beyond the corner -- left unchanged.")
			                        .arg(entityA->getName(), entityB->getName());
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return existingEdge;
	}

	// R11e/B18-Rest: an existing edge for this pair (any generation, see
	// findExistingEdgeForPair()) is REPLACED, not left alone and duplicated -- its pre-
	// replacement geometry/metadata is snapshotted for undo before it is removed. (Its own
	// segment already joined `contactCandidates` above -- either the plain union, R11e's
	// original behaviour, or the R11i-clamped one when `hardClampPoint` is given.)
	if (existingEdge)
	{
		UpdatedEdgeSnapshot snapshot;
		if (buildEdgeSnapshot(existingEdge, snapshot))
		{
			undoEntry.updatedEdgeSnapshots.push_back(std::move(snapshot));
		}

		purgeEntityFromTrackedState(existingEdge->getUniqueID(), existingEdge);
		if (m_app)
		{
			m_app->removeFromDB(existingEdge, true);
		}
	}

	// R11m/B25: NO union with the old edge's own endpoints here (removed -- previously present
	// for the non-hardClamp path, R11e's original behaviour). That fallback is exactly what made
	// edges grow-only forever: once a facet was trimmed smaller by an UNRELATED later operation,
	// its pair edge (only ever touched again by a re-trim of THIS SAME pair) kept re-absorbing
	// its own stale, wider endpoints on every subsequent update instead of shrinking to match.
	// `contactCandidates` is already exactly the CURRENT operation's own fresh contact segment(s)
	// on this pair's line (see performTrim()/performCloseCorner()'s own callers) -- that is the
	// whole of "current geometry" this function has any business using. Edges belonging to OTHER
	// pairs affected only indirectly (their own facet shrank via a trim that didn't touch THIS
	// pair) are handled separately by maintainAffectedEdges().
	if (contactCandidates.empty())
	{
		return nullptr;
	}
	const std::pair<CCVector3d, CCVector3d> segment = unionSegmentOnLine(contactCandidates);

	PlaneRelation relation;
	relation.type = RelationType::Intersecting;
	relation.hasEdge = true;
	relation.edgeStart = segment.first;
	relation.edgeEnd = segment.second;
	CCVector3d dir = relation.edgeEnd - relation.edgeStart;
	relation.edgeLength = dir.norm();
	if (relation.edgeLength > 1e-12)
	{
		dir /= relation.edgeLength;
	}
	relation.edgeDirection = dir;
	relation.clippedLength = relation.edgeLength;

	// Same angle/orthogonal formula as performTrim()'s/performCloseCorner()'s own edges
	// (previously duplicated per pair -- now computed once here, R11d precedent: a caller
	// diverging in behaviour, not just structure, is when consolidation is warranted).
	CCVector3d nA = surfaceA.normal;
	CCVector3d nB = surfaceB.normal;
	nA.normalize();
	nB.normalize();
	constexpr double kPiLocal = 3.14159265358979323846;
	const double cosTheta = std::min(1.0, std::fabs(nA.dot(nB)));
	relation.angleDeg = std::acos(cosTheta) * 180.0 / kPiLocal;
	relation.orthogonal = std::fabs(90.0 - relation.angleDeg) <= params.parallelAngleToleranceDeg;

	ccPolyline* edge = createEdgeEntity(relation, entityA, entityB, true);
	if (edge)
	{
		interactiveGroup->addChild(edge);
		undoEntry.createdEntityUids.push_back(edge->getUniqueID());
	}
	return edge;
}

bool qPlaneRelations::buildEdgeSnapshot(ccPolyline* edge, UpdatedEdgeSnapshot& outSnapshot) const
{
	if (!edge || edge->size() < 2)
	{
		return false;
	}
	outSnapshot.name = edge->getName();
	outSnapshot.start = toCCVector3d(*edge->getPoint(0));
	outSnapshot.end = toCCVector3d(*edge->getPoint(1));
	outSnapshot.metadata = edge->metaData();
	ccHObject* parent = edge->getParent();
	outSnapshot.parentUid = parent ? parent->getUniqueID() : 0;
	outSnapshot.originalUid = edge->getUniqueID();
	return true;
}

ccHObject* qPlaneRelations::restoreDeletedEdge(const UpdatedEdgeSnapshot& snapshot)
{
	traceB27(QStringLiteral("RestoreDeletedEdge: entry originalUid=%1 parentUid=%2")
	             .arg(snapshot.originalUid)
	             .arg(snapshot.parentUid));
	if (!m_app || (snapshot.end - snapshot.start).norm() < 1e-12)
	{
		traceB27(QStringLiteral("RestoreDeletedEdge: exit success=no reason=precondition"));
		return nullptr;
	}

	ccPointCloud* vertices = new ccPointCloud();
	if (!vertices->reserve(2))
	{
		delete vertices;
		traceB27(QStringLiteral("RestoreDeletedEdge: exit success=no reason=reserve-vertices"));
		return nullptr;
	}
	vertices->addPoint(toCCVector3(snapshot.start));
	vertices->addPoint(toCCVector3(snapshot.end));

	ccPolyline* edge = new ccPolyline(vertices);
	edge->addChild(vertices);
	if (!edge->reserve(2))
	{
		delete edge;
		traceB27(QStringLiteral("RestoreDeletedEdge: exit success=no reason=reserve-edge"));
		return nullptr;
	}
	edge->addPointIndex(0, 2);
	edge->setClosed(false);
	edge->setName(snapshot.name);
	edge->setMetaData(snapshot.metadata, true);

	ccHObject* dbRoot = m_app->dbRootObject();
	ccHObject* parent = (dbRoot && snapshot.parentUid != 0) ? dbRoot->find(snapshot.parentUid) : nullptr;
	traceB27(QStringLiteral("RestoreDeletedEdge: before attach newUid=%1 parentResolvedUid=%2")
	             .arg(edge->getUniqueID())
	             .arg(parent ? parent->getUniqueID() : 0));
	attachResultsRoot(edge, parent ? parent : dbRoot);

	traceB27(QStringLiteral("RestoreDeletedEdge: exit success=yes newUid=%1").arg(edge->getUniqueID()));
	return edge;
}

ccHObject* qPlaneRelations::findCommonAncestor(const std::vector<ccHObject*>& entities) const
{
	ccHObject* fallback = m_app ? m_app->dbRootObject() : nullptr;
	if (entities.empty())
	{
		return fallback;
	}

	auto ancestorChainRootFirst = [](ccHObject* entity) {
		std::vector<ccHObject*> chain;
		for (ccHObject* node = entity; node != nullptr; node = node->getParent())
		{
			chain.push_back(node);
		}
		std::reverse(chain.begin(), chain.end());
		return chain;
	};

	std::vector<ccHObject*> lcaChain = ancestorChainRootFirst(entities.front());
	for (size_t i = 1; i < entities.size() && !lcaChain.empty(); ++i)
	{
		const std::vector<ccHObject*> chain = ancestorChainRootFirst(entities[i]);
		size_t commonLen = 0;
		while (commonLen < lcaChain.size() && commonLen < chain.size() && lcaChain[commonLen] == chain[commonLen])
		{
			++commonLen;
		}
		lcaChain.resize(commonLen);
	}

	return lcaChain.empty() ? fallback : lcaChain.back();
}

ccHObject* qPlaneRelations::findExistingResultsRoot(ccHObject* parent) const
{
	if (!parent)
	{
		return nullptr;
	}

	for (unsigned i = 0; i < parent->getChildrenNumber(); ++i)
	{
		ccHObject* child = parent->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QStringLiteral("RelationResults"))
		{
			return child;
		}
	}

	return nullptr;
}

void qPlaneRelations::attachResultsRoot(ccHObject* root, ccHObject* parent, bool autoExpand)
{
	if (!m_app || !root)
	{
		return;
	}

	// If the common ancestor is the DB root itself, addToDB()'s existing null-parent path
	// already does the right thing -- only reparent explicitly for a "real" common ancestor
	// deeper in the tree (see ccDBRoot::addElement() finding, projectPlan.md Abschnitt 3).
	if (parent && parent != m_app->dbRootObject())
	{
		parent->addChild(root);
	}
	// R17: autoExpandDBTree=false leaves `root` itself collapsed in the DB tree (only its
	// already-existing parent node gets expanded, see ccDBRoot::addElement()'s autoExpand==false
	// branch) -- used for ccFacet roots so the contour polyline/polygon mesh children aren't
	// shown pre-expanded. Update/rebuild call sites (edges, result/interactive groups) keep the
	// default (true), unchanged behaviour.
	m_app->addToDB(root, false, autoExpand);
}

ccHObject* qPlaneRelations::findInteractiveGroup(ccHObject* root) const
{
	if (!root)
	{
		return nullptr;
	}

	for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
	{
		ccHObject* child = root->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QString(kCollectionTypeInteractiveGroup))
		{
			return child;
		}
	}

	return nullptr;
}

ccHObject* qPlaneRelations::findOrCreateInteractiveGroup(ccHObject* root)
{
	if (ccHObject* existing = findInteractiveGroup(root))
	{
		return existing;
	}
	if (!root)
	{
		return nullptr;
	}

	ccHObject* group = makeResultsGroup(kInteractiveGroupName);
	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaCollectionType] = QString(kCollectionTypeInteractiveGroup);
	group->setMetaData(metadata, true);
	// Same "already-parented, then addToDB()" pattern as attachResultsRoot() itself uses --
	// `root` is never the DB root here, so this always takes the reparenting branch.
	attachResultsRoot(group, root);
	return group;
}

void qPlaneRelations::refreshResultsView() const
{
	// V12: m_app->redrawAll(false) is the pattern this class already uses for a post-mutation
	// refresh (hideObstructingClouds()/restoreObstructingClouds()/hidePlanarCandidates()/
	// restorePlanarCandidates()) -- only2D=false because new/removed 3D geometry (edges,
	// corner-point clouds) needs a real 3D repaint, not just an overlay/2D update.
	if (m_app)
	{
		m_app->redrawAll(false);
	}
}

// --- R11a (B15): undo for interactive actions ---------------------------------------------

void qPlaneRelations::pushUndoEntry(UndoEntry entry)
{
	m_undoStack.push_back(std::move(entry));
	// R11h: standard undo/redo semantics -- any NEW interactive action invalidates whatever was
	// undone before it (the redo entries no longer describe a state reachable from here).
	clearRedoStack();
	updateUndoButtonState();
}

void qPlaneRelations::pushRedoEntry(RedoEntry entry)
{
	m_redoStack.push_back(std::move(entry));
	updateRedoButtonState();
}

void qPlaneRelations::clearRedoStack()
{
	m_redoStack.clear();
	updateRedoButtonState();
}

void qPlaneRelations::updateUndoButtonState()
{
	if (m_dialog)
	{
		// R11a Punkt 3 / R11b: no undo while a gesture is in progress -- an anchor (or, for
		// Close Corner, at least one collected corner anchor) is set, but the action itself
		// hasn't happened yet, so there's nothing new on the stack to worry about; disabling
		// here is purely to avoid a confusing mid-gesture interaction.
		m_dialog->setUndoEnabled(!m_undoStack.empty() && !m_hasAnchor && m_cornerAnchors.empty());
	}
	// R11h: every call site that re-checks the undo button's state (gesture start/end, push/
	// pop) needs the same re-check for redo -- both share the "no gesture in progress" guard.
	updateRedoButtonState();
}

void qPlaneRelations::updateRedoButtonState()
{
	if (m_dialog)
	{
		m_dialog->setRedoEnabled(!m_redoStack.empty() && !m_hasAnchor && m_cornerAnchors.empty());
	}
}

void qPlaneRelations::rewriteUidEverywhere(unsigned oldUid, unsigned newUid)
{
	if (oldUid == newUid || oldUid == 0)
	{
		return;
	}
	for (UndoEntry& entry : m_undoStack)
	{
		for (unsigned& uid : entry.createdEntityUids)
		{
			if (uid == oldUid)
			{
				uid = newUid;
			}
		}
	}
	for (RedoEntry& entry : m_redoStack)
	{
		for (unsigned& uid : entry.facetsToRedelete)
		{
			if (uid == oldUid)
			{
				uid = newUid;
			}
		}
		for (unsigned& uid : entry.edgesToRedelete)
		{
			if (uid == oldUid)
			{
				uid = newUid;
			}
		}
	}

	// R16 (Bohrungsmarker): a Hole group's PlaneRelations.HoleSourceFacetUniqueID must follow the
	// same rewrite -- this is the "an die bestehende UID-Rewrite-Maschinerie der Undo-Snapshots
	// anschliessen" hook P10 asks for. Scoped to every Hole group currently in the DB tree (not
	// just ones tied to THIS undo/redo action -- a hole's source facet can be superseded by a
	// LATER, unrelated trim too, same "search the whole tree" reasoning collectObstructingClouds()
	// already uses), found via metadata rather than name (kMetaType == "Hole"). Cheap: hole groups
	// are few compared to the point-cloud-heavy trees the DB-wide scans elsewhere in this class
	// already walk.
	if (m_app && m_app->dbRootObject())
	{
		std::vector<ccHObject*> toVisit;
		toVisit.push_back(m_app->dbRootObject());
		while (!toVisit.empty())
		{
			ccHObject* node = toVisit.back();
			toVisit.pop_back();
			if (node->getMetaData(kMetaType).toString() == QStringLiteral("Hole")
			    && node->getMetaData(kMetaHoleSourceFacetUniqueId).toUInt() == oldUid)
			{
				node->setMetaData(kMetaHoleSourceFacetUniqueId, newUid);
			}
			for (unsigned i = 0; i < node->getChildrenNumber(); ++i)
			{
				toVisit.push_back(node->getChild(i));
			}
		}
	}
}

namespace
{
	//! R11a/R10h: `candidate` is `root` itself, or a descendant of it (walks up via
	//! getParent()). Used to find hide-tracking entries that reference a soon-to-be-removed
	//! entity's composite children (mesh/contour), not just the entity itself.
	bool isSelfOrDescendantOf(ccHObject* candidate, ccHObject* root)
	{
		for (ccHObject* node = candidate; node != nullptr; node = node->getParent())
		{
			if (node == root)
			{
				return true;
			}
		}
		return false;
	}
}

qPlaneRelations::TrackedStatePurgeResult qPlaneRelations::purgeEntityFromTrackedState(unsigned entityUid, ccHObject* entity)
{
	TrackedStatePurgeResult result;
	if (!entity)
	{
		return result;
	}

	// R15 invariant: this is the ONE place every plugin-initiated delete must pass through
	// before removeFromDB()/removeChild(), so every future holder of entity identity/lifetime
	// must register here as well.
	m_hiddenPlanesPreviousVisibility.erase(
	    std::remove_if(m_hiddenPlanesPreviousVisibility.begin(), m_hiddenPlanesPreviousVisibility.end(),
	                   [entity](const HiddenPlaneEntry& e) {
	                       return isSelfOrDescendantOf(e.node, entity) || e.guard == entity;
	                   }),
	    m_hiddenPlanesPreviousVisibility.end());

	m_hiddenCloudsPreviousVisibility.erase(
	    std::remove_if(m_hiddenCloudsPreviousVisibility.begin(), m_hiddenCloudsPreviousVisibility.end(),
	                   [entity](const std::pair<ccHObject*, bool>& e) {
	                       return isSelfOrDescendantOf(e.first, entity);
	                   }),
	    m_hiddenCloudsPreviousVisibility.end());

	if (entity->isSelected() && m_app)
	{
		m_app->setSelectedInDB(entity, false);
		result.selectionCleared = true;
	}

	bool gestureTouched = false;
	bool closeCornerSlotsTouched = false;

	if (m_anchorEntity && isSelfOrDescendantOf(m_anchorEntity, entity))
	{
		clearPlanarHighlight(m_anchorEntity);
		result.highlightCleared = true;
		m_anchorEntity = nullptr;
		m_hasAnchor = false;
		gestureTouched = true;
	}

	const bool closeCornerGestureActive = !m_cornerAnchors.empty();
	if (closeCornerGestureActive)
	{
		for (const CornerAnchor& anchor : m_cornerAnchors)
		{
			if (anchor.entityUid == 0)
			{
				continue;
			}
			ccHObject* anchorEntity = m_app && m_app->dbRootObject() ? m_app->dbRootObject()->find(anchor.entityUid) : nullptr;
			if (anchor.entityUid == entityUid || (anchorEntity && isSelfOrDescendantOf(anchorEntity, entity)))
			{
				closeCornerSlotsTouched = true;
			}
			if (anchorEntity)
			{
				clearPlanarHighlight(anchorEntity);
				result.highlightCleared = true;
			}
		}
		if (closeCornerSlotsTouched)
		{
			m_cornerAnchors.clear();
			m_hasAnchor = false;
			result.slotsCleared = true;
			gestureTouched = true;
		}
	}

	if (gestureTouched)
	{
		updateUndoButtonState();
		showOverlay(false);
		if (m_interactiveWindow)
		{
			m_interactiveWindow->redraw(true, false);
		}
		if (m_interactiveModeActive && m_dialog)
		{
			const QString msg = closeCornerSlotsTouched
			                        ? tr("Close Corner: gesture cancelled because one of the picked surfaces was removed.")
			                        : tr("Pick & Trim: gesture cancelled because the anchor surface was removed.");
			m_dialog->setStatusMessage(msg);
			logToConsole(msg);
			result.gestureAborted = true;
		}
	}

	return result;
}

bool qPlaneRelations::isEntityAlive(ccHObject* entity) const
{
	if (!entity || !m_app)
	{
		return false;
	}
	ccHObject* dbRoot = m_app->dbRootObject();
	// V28 pattern (ccHObject::find() is a recursive-from-root lookup by UniqueID) -- comparing
	// the resolved pointer back against `entity` also catches the (practically impossible, but
	// free to guard against) case of a NEW object having since reclaimed the same UniqueID.
	return dbRoot && dbRoot->find(entity->getUniqueID()) == entity;
}

void qPlaneRelations::onUndoRequested()
{
	if (m_undoStack.empty() || m_hasAnchor || !m_app)
	{
		return;
	}

	UndoEntry entry = m_undoStack.back();
	m_undoStack.pop_back();
	updateUndoButtonState();

	ccHObject* dbRoot = m_app->dbRootObject();

	// R11h: built alongside the undo itself, so redo can re-apply this action later purely
	// from snapshots (no recomputation) -- see RedoEntry's doc comment.
	RedoEntry redoEntry;
	redoEntry.description = entry.description;
	redoEntry.cornerRootUid = entry.cornerRootUid;

	int skipped = 0;
	for (unsigned uid : entry.createdEntityUids)
	{
		ccHObject* created = dbRoot ? dbRoot->find(uid) : nullptr;
		if (!created)
		{
			++skipped; // V28: already gone (user deleted it manually) -- nothing to undo here
			continue;
		}
		// R11h: snapshot BEFORE removing, so redo can recreate it later.
		if (created->isA(CC_TYPES::FACET))
		{
			DeletedSourceSnapshot snapshot;
			if (buildFacetSnapshot(created, snapshot))
			{
				redoEntry.facetsToRecreate.push_back(std::move(snapshot));
			}
		}
		else if (created->isKindOf(CC_TYPES::POLY_LINE))
		{
			UpdatedEdgeSnapshot snapshot;
			if (buildEdgeSnapshot(static_cast<ccPolyline*>(created), snapshot))
			{
				redoEntry.edgesToRecreate.push_back(std::move(snapshot));
			}
		}
		purgeEntityFromTrackedState(created->getUniqueID(), created);
		m_app->removeFromDB(created, true);
	}

	for (unsigned uid : entry.supersededSourceUids)
	{
		ccHObject* source = dbRoot ? dbRoot->find(uid) : nullptr;
		if (!source)
		{
			++skipped;
			continue;
		}
		source->removeMetaData(kMetaSuperseded);
		// R11a spec: a superseded source was always visible at the moment it was picked --
		// unconditionally restore to visible, via the same R10g/R10h composite-node helper
		// (collectVisibilityRelevantNodes()) used to hide it in the first place.
		std::vector<ccHObject*> nodes;
		collectVisibilityRelevantNodes(source, nodes);
		for (ccHObject* node : nodes)
		{
			node->setVisible(true);
		}
		// R11h: redo re-hides/re-supersedes this same (stable-UID) original.
		redoEntry.sourcesToResupersede.push_back(uid);
	}

	// R11d (B18): sources this action DELETED (plugin-owned intermediate trim facets) are
	// recreated from their geometry snapshot, under a new UniqueID (see
	// DeletedSourceSnapshot's doc comment) -- never counted as "skipped" (unlike
	// createdEntityUids/supersededSourceUids, there is nothing to look up first).
	for (const DeletedSourceSnapshot& snapshot : entry.deletedSourceSnapshots)
	{
		if (ccHObject* restored = restoreDeletedFacet(snapshot))
		{
			// R11h/V35 (B23): any OTHER still-pending stack entry that references this
			// facet's OLD UniqueID (e.g. an older action's own createdEntityUids, if THIS
			// action had superseded+deleted that older action's output) must be updated to
			// the new one -- otherwise that older entry's own future undo/redo silently
			// fails to find it, leaving it behind as an orphan (V35 root cause of B23).
			rewriteUidEverywhere(snapshot.originalUid, restored->getUniqueID());
			redoEntry.facetsToRedelete.push_back(restored->getUniqueID());
		}
		else
		{
			++skipped;
		}
	}

	// R11e (B18-Rest): contact edges this action REPLACED (extended an already-existing edge
	// instead of duplicating it) are restored from their pre-replacement snapshot, same
	// new-UID reasoning as the facet restore above.
	for (const UpdatedEdgeSnapshot& snapshot : entry.updatedEdgeSnapshots)
	{
		if (ccHObject* restored = restoreDeletedEdge(snapshot))
		{
			rewriteUidEverywhere(snapshot.originalUid, restored->getUniqueID());
			redoEntry.edgesToRedelete.push_back(restored->getUniqueID());
		}
		else
		{
			++skipped;
		}
	}

	// R11e (B19): this action's corner stage (if any -- cornerRootUid == 0 for actions that
	// don't run one, e.g. a plain Pick Pair edge) created/replaced ALL "auto" corner points
	// under that root, not just ones tied to this specific action (see
	// rebuildCornersFromExistingEdges()'s own doc comment) -- so a precise "undo just this
	// action's corners" isn't possible without re-deriving the pre-action corner set. Instead,
	// clear every "auto" corner under the root entirely: they no longer necessarily match the
	// now-reverted edge set, and a stale corner is worse than a temporarily missing one.
	// Deliberately NOT an automatic "Update Corners" rerun here (per R11e spec): that needs a
	// selection to resolve planes against, which isn't guaranteed to still match after undo.
	if (entry.cornerRootUid != 0)
	{
		ccHObject* cornerRoot = dbRoot ? dbRoot->find(entry.cornerRootUid) : nullptr;
		if (cornerRoot)
		{
			std::vector<ccHObject*> autoCorners;
			for (unsigned i = 0; i < cornerRoot->getChildrenNumber(); ++i)
			{
				ccHObject* child = cornerRoot->getChild(i);
				if (child && child->getMetaData(kMetaType).toString() == QStringLiteral("CornerPoint")
				    && child->getMetaData(kMetaSource).toString() == QString(kSourceAuto))
				{
					autoCorners.push_back(child);
				}
			}
			for (ccHObject* corner : autoCorners)
			{
				purgeEntityFromTrackedState(corner->getUniqueID(), corner);
				m_app->removeFromDB(corner, true);
			}
		}
	}

	pushRedoEntry(std::move(redoEntry));

	refreshResultsView();

	QString message = tr("Undo: %1 reverted.").arg(entry.description);
	if (skipped > 0)
	{
		message += tr(" (%1 object(s) already gone, skipped.)").arg(skipped);
	}
	if (entry.cornerRootUid != 0)
	{
		message += tr(" Corners cleared -- run Update Corners to recompute.");
	}
	if (m_dialog)
	{
		m_dialog->setStatusMessage(message);
	}
	logToConsole(message);
}

void qPlaneRelations::onRedoRequested()
{
	if (m_redoStack.empty() || m_hasAnchor || !m_app)
	{
		return;
	}

	RedoEntry entry = m_redoStack.back();
	m_redoStack.pop_back();
	updateRedoButtonState();

	ccHObject* dbRoot = m_app->dbRootObject();

	// R11h: mirrors onUndoRequested()'s own RedoEntry-building -- re-applying this action
	// produces a fresh UndoEntry, ready to be undone again.
	UndoEntry undoEntry;
	undoEntry.description = entry.description;
	undoEntry.cornerRootUid = entry.cornerRootUid;

	int skipped = 0;

	// Recreate facets/edges the original undo had removed (purely from snapshot, no
	// recomputation, per spec).
	for (const DeletedSourceSnapshot& snapshot : entry.facetsToRecreate)
	{
		if (ccHObject* recreated = restoreDeletedFacet(snapshot))
		{
			rewriteUidEverywhere(snapshot.originalUid, recreated->getUniqueID());
			undoEntry.createdEntityUids.push_back(recreated->getUniqueID());
		}
		else
		{
			++skipped;
		}
	}
	for (const UpdatedEdgeSnapshot& snapshot : entry.edgesToRecreate)
	{
		if (ccHObject* recreated = restoreDeletedEdge(snapshot))
		{
			rewriteUidEverywhere(snapshot.originalUid, recreated->getUniqueID());
			undoEntry.createdEntityUids.push_back(recreated->getUniqueID());
		}
		else
		{
			++skipped;
		}
	}

	// Re-hide/re-tag-Superseded the original sources the undo had unhidden (stable UIDs --
	// "originals" are never deleted/recreated, see RedoEntry::sourcesToResupersede's doc
	// comment).
	for (unsigned uid : entry.sourcesToResupersede)
	{
		ccHObject* source = dbRoot ? dbRoot->find(uid) : nullptr;
		if (!source)
		{
			++skipped;
			continue;
		}
		std::vector<ccHObject*> nodes;
		collectVisibilityRelevantNodes(source, nodes);
		for (ccHObject* node : nodes)
		{
			node->setVisible(false);
		}
		QVariantMap metadata;
		metadata[kMetaSuperseded] = true;
		source->setMetaData(metadata, true);
		undoEntry.supersededSourceUids.push_back(uid);
	}

	// Re-delete the facets/edges the original undo had recreated (snapshotted again here so a
	// FURTHER undo of this redo can restore them yet again).
	for (unsigned uid : entry.facetsToRedelete)
	{
		ccHObject* facet = dbRoot ? dbRoot->find(uid) : nullptr;
		if (!facet)
		{
			++skipped;
			continue;
		}
		DeletedSourceSnapshot snapshot;
		if (buildFacetSnapshot(facet, snapshot))
		{
			undoEntry.deletedSourceSnapshots.push_back(std::move(snapshot));
		}
		purgeEntityFromTrackedState(facet->getUniqueID(), facet);
		m_app->removeFromDB(facet, true);
	}
	for (unsigned uid : entry.edgesToRedelete)
	{
		ccHObject* edge = dbRoot ? dbRoot->find(uid) : nullptr;
		if (!edge || !edge->isKindOf(CC_TYPES::POLY_LINE))
		{
			++skipped;
			continue;
		}
		UpdatedEdgeSnapshot snapshot;
		if (buildEdgeSnapshot(static_cast<ccPolyline*>(edge), snapshot))
		{
			undoEntry.updatedEdgeSnapshots.push_back(std::move(snapshot));
		}
		purgeEntityFromTrackedState(edge->getUniqueID(), edge);
		m_app->removeFromDB(edge, true);
	}

	// R11h: pushed directly onto m_undoStack (NOT via pushUndoEntry(), which would clear the
	// REST of the redo stack -- redoing one action must not destroy the ability to redo the
	// others still sitting behind it).
	m_undoStack.push_back(std::move(undoEntry));
	updateUndoButtonState();

	refreshResultsView();

	QString message = tr("Redo: %1 re-applied.").arg(entry.description);
	if (skipped > 0)
	{
		message += tr(" (%1 object(s) already gone, skipped.)").arg(skipped);
	}
	if (m_dialog)
	{
		m_dialog->setStatusMessage(message);
	}
	logToConsole(message);
}

void qPlaneRelations::onExportDxfRequested()
{
	if (!m_app || !m_dialog)
	{
		return;
	}

	if (!DxfExporter::IsSupported())
	{
		const QString msg = tr("Export DXF: this build has no DXF support (dxflib not compiled in).");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	// Same scoping convention as onUpdateCornersRequested(): current selection's common
	// ancestor -> its existing results root (edges/corners only exist there).
	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
	if (collected.size() < 2)
	{
		const QString msg = tr("Export DXF: select at least 2 planar entities first.");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	std::vector<ccHObject*> sourceEntities;
	sourceEntities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		sourceEntities.push_back(item.entity);
	}
	ccHObject* commonParent = findCommonAncestor(sourceEntities);
	// R18: the results root is only needed for the gesture (interactive) edge entities now --
	// the auto EDGES/CORNERS content is recomputed live below, so a missing root (no Compute
	// Relations run in this scope yet) no longer blocks the export.
	ccHObject* root = findExistingResultsRoot(commonParent);

	// --- edges, part 1 (gesture edges, entity-based): the DB is their source of truth --
	// user gestures created them and undo/edge maintenance keep them current. Both locations
	// are scanned (Interactive subgroup + root's direct children, the latter only as
	// maintainAffectedEdges()'s defensive re-attach fallback), filtered to "InteractiveEdge" --
	// auto "IntersectionEdge" entities no longer exist since R18, and legacy ones in a pre-R18
	// scene are deliberately NOT exported (stale by definition; part 2 recomputes the truth).
	// R13/V50c: coordinates converted via toGlobal3d(), same convention DxfFilter.cpp uses.
	std::vector<DxfCsvBuilder::ExportEdge> edges;
	auto collectEdgesFrom = [&edges](ccHObject* group) {
		if (!group)
		{
			return;
		}
		for (unsigned i = 0; i < group->getChildrenNumber(); ++i)
		{
			ccHObject* child = group->getChild(i);
			if (!child || !child->isA(CC_TYPES::POLY_LINE))
			{
				continue;
			}
			if (child->getMetaData(kMetaType).toString() != QStringLiteral("InteractiveEdge"))
			{
				continue;
			}
			ccPolyline* edge = static_cast<ccPolyline*>(child);
			if (edge->size() < 2)
			{
				continue;
			}
			DxfCsvBuilder::ExportEdge e;
			e.name = edge->getName().toStdString();
			e.start = edge->toGlobal3d(*edge->getPoint(0));
			e.end = edge->toGlobal3d(*edge->getPoint(1));
			edges.push_back(std::move(e));
		}
	};
	collectEdgesFrom(root);
	collectEdgesFrom(findInteractiveGroup(root));

	// --- edges, part 2 + corners (live-computed, R18): exactly the pipeline
	// computeAndBuildResults() runs for its classification -- exclude pairs already covered
	// by an interactive edge, combine auto + resolved interactive relations for the corner
	// step (which may extend the auto edges toward accepted corners, R5/R6/R9h). Equivalent
	// to the pre-R18 entity content right after a fresh Compute Relations run, but never
	// stale. Coordinates: the pre-R18 auto edge/corner entities never carried a Global Shift
	// (createEdgeEntity()/createCornerEntity() set none, so their toGlobal3d() was the
	// identity) -- writing the live-computed coordinates directly is numerically identical.
	const RelationParams exportParams = m_dialog->relationParams();
	std::vector<PlanarSurface> surfaces;
	surfaces.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		surfaces.push_back(item.surface);
	}
	const std::unordered_map<unsigned, unsigned> supersessionRedirects =
	    PlanarEntityAdapter::collectSupersessionRedirects(m_app->getSelectedEntities());
	std::vector<PlaneRelation> manualRelations;
	collectResolvedEdgeRelations(findInteractiveGroup(root), collected, supersessionRedirects, manualRelations, nullptr);
	std::vector<std::pair<int, int>> excludePairs;
	excludePairs.reserve(manualRelations.size());
	for (const PlaneRelation& manual : manualRelations)
	{
		excludePairs.emplace_back(manual.indexA, manual.indexB);
	}
	std::vector<PlaneRelation> combined = RelationEngine::computeRelations(surfaces, exportParams, excludePairs);
	const size_t autoRelationCount = combined.size();
	combined.insert(combined.end(), manualRelations.begin(), manualRelations.end());
	const std::vector<CornerPoint> cornerData = RelationEngine::computeCornerPoints(surfaces, combined, exportParams);

	for (size_t r = 0; r < autoRelationCount; ++r)
	{
		const PlaneRelation& relation = combined[r];
		if (!relation.hasEdge)
		{
			continue;
		}
		DxfCsvBuilder::ExportEdge e;
		// Same name scheme the auto edge entities used (createEdgeEntity()).
		e.name = QString("Edge %1 ∩ %2")
		             .arg(collected[relation.indexA].entity->getName(),
		                  collected[relation.indexB].entity->getName())
		             .toStdString();
		e.start = relation.edgeStart;
		e.end = relation.edgeEnd;
		edges.push_back(std::move(e));
	}

	// --- corners: live-computed (see part 2 above) -- the CornerPoint marker entities in the
	// scene are gesture results only since R18 and no longer the export source.
	std::vector<DxfCsvBuilder::ExportCorner> corners;
	corners.reserve(cornerData.size());
	for (const CornerPoint& corner : cornerData)
	{
		DxfCsvBuilder::ExportCorner c;
		// Same name scheme the corner marker entities use (createCornerEntity()).
		c.name = QString("Corner %1 ∩ %2 ∩ %3")
		             .arg(collected[corner.indexA].entity->getName(),
		                  collected[corner.indexB].entity->getName(),
		                  collected[corner.indexC].entity->getName())
		             .toStdString();
		c.position = corner.position;
		corners.push_back(std::move(c));
	}

	// --- facet outlines: gathered from the WHOLE selection (facets live as siblings of their
	// source, not under `root`, see PlanarEntityAdapter.cpp), restricted to currently visible
	// ones (R13 spec: "Konturen ALLER SICHTBAREN Facets"; PlanarEntityAdapter::collect() already
	// excludes Superseded ones). Gathered whenever either checkbox needs them (outlines in the
	// DXF, or the CSV companion, which is facet-based) -- which one actually gets written is
	// decided below.
	std::vector<PlanarSurface> facetSurfaces;
	if (m_dialog->includeFacetOutlines() || m_dialog->exportCsvCompanion())
	{
		for (const PlanarEntityAdapter::CollectedEntity& item : collected)
		{
			if (!item.entity->isA(CC_TYPES::FACET) || !item.entity->isVisible())
			{
				continue;
			}
			ccFacet* facet = static_cast<ccFacet*>(item.entity);
			const ccPolyline* contour = facet->getContour();
			if (!contour || contour->size() < 3)
			{
				continue;
			}
			PlanarSurface surface;
			surface.sourceName = facet->getName().toStdString();
			surface.id = static_cast<int>(facet->getUniqueID());
			surface.boundary.reserve(contour->size());
			for (unsigned i = 0; i < contour->size(); ++i)
			{
				surface.boundary.push_back(contour->toGlobal3d(*contour->getPoint(i)));
			}
			// Orientation only (unaffected by the global-shift translation) -- DxfCsvBuilder
			// recomputes `d` fresh against the exported (global) support point, see its own doc
			// comment, so a possibly locally-computed `d` here would never actually be used.
			const PointCoordinateType* eq = facet->getPlaneEquation();
			surface.normal = CCVector3d(eq[0], eq[1], eq[2]);
			surface.normal.normalize();
			facetSurfaces.push_back(std::move(surface));
		}
	}

	// --- holes (R16/Bohrungsmarker): GESTURE results, read from the DB (R18 convention: gesture
	// entities are DB-backed, only Auto content is live-computed) -- scanned under the same
	// results root used for the gesture edges above (Holes is a direct child of `root`, see
	// findOrCreateHolesRoot()). Global-Shift handled the same way as the gesture edges
	// (toGlobal3d() on each hole entity's own points).
	std::vector<DxfCsvBuilder::ExportHole> holes;
	{
		ccHObject* holesRoot = nullptr;
		if (root)
		{
			for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
			{
				ccHObject* child = root->getChild(i);
				if (child && child->getMetaData(kMetaCollectionType).toString() == QString(kCollectionTypeHolesRoot))
				{
					holesRoot = child;
					break;
				}
			}
		}
		if (holesRoot)
		{
			for (unsigned i = 0; i < holesRoot->getChildrenNumber(); ++i)
			{
				ccHObject* holeGroup = holesRoot->getChild(i);
				if (!holeGroup || holeGroup->getMetaData(kMetaType).toString() != QStringLiteral("Hole"))
				{
					continue;
				}
				DxfCsvBuilder::ExportHole h;
				h.name = holeGroup->getName().toStdString();
				h.facetName = holeGroup->getMetaData(kMetaHoleSourceFacetName).toString().toStdString();
				h.facetUniqueId = holeGroup->getMetaData(kMetaHoleSourceFacetUniqueId).toUInt();
				const CCVector3d localCenter(holeGroup->getMetaData(kMetaHoleCenterX).toDouble(),
				                             holeGroup->getMetaData(kMetaHoleCenterY).toDouble(),
				                             holeGroup->getMetaData(kMetaHoleCenterZ).toDouble());
				// Same Global-Shift convention as the gesture edges above: convert via the hole
				// group's own toGlobal3d() (a plain ccHObject group has no Global Shift of its
				// own -- the metadata is stored in the SAME frame the child entities' points are,
				// so reuse the circle child's toGlobal3d() if present, else the group's own
				// (identity fallback, matches how a bare ccHObject behaves)).
				CCVector3d globalCenter = localCenter;
				if (ccHObject* circleChild = holeGroup->getChildrenNumber() > 0 ? holeGroup->getChild(0) : nullptr)
				{
					if (circleChild->isKindOf(CC_TYPES::POLY_LINE))
					{
						globalCenter = static_cast<ccPolyline*>(circleChild)->toGlobal3d(toCCVector3(localCenter));
					}
				}
				h.center = globalCenter;
				h.diameter = holeGroup->getMetaData(kMetaHoleDiameter).toDouble();
				h.normal = CCVector3d(holeGroup->getMetaData(kMetaHoleNormalX).toDouble(),
				                      holeGroup->getMetaData(kMetaHoleNormalY).toDouble(),
				                      holeGroup->getMetaData(kMetaHoleNormalZ).toDouble());
				holes.push_back(std::move(h));
			}
		}
	}

	// --- S2 (Arbeitskoordinatensystem): apply the active working frame, EXPORT-ONLY -----------
	// Documented three-step export pipeline (docs/session-handoff.md "S2 umgesetzt"):
	//   1. Global Shift resolution -- ALREADY done above (every toGlobal3d()/CollectedEntity
	//      surface used so far is already true global/world METERS, see R13/V50c).
	//   2. THIS working-frame transform (p' = R^T * (p - origin)) -- world meters -> frame-local
	//      meters, applied to every coordinate this export gathers (edges, corners, facet
	//      boundaries + their normals, holes' centers + normals). Normals rotate only
	//      (WorkingFrame::transformVector(), no origin subtraction).
	//   3. Meter->millimeter conversion -- UNTOUCHED, still isolated to DxfExporter::WriteDxf()'s
	//      own DxfUnits::toMillimeters() calls; the CSV companions stay in meters exactly as
	//      before (R19/B33 convention), just in the (possibly) working-frame-local meters now.
	// "(None -- project coordinates)" (today's default) resolves to false below and this whole
	// block is skipped -- byte-identical to pre-S2 export output (Roadmap S2 regression
	// requirement).
	WorkingFrameBasis activeFrameBasis;
	QString activeFrameName;
	const bool haveActiveFrame = resolveActiveWorkingFrame(activeFrameBasis, activeFrameName);
	if (haveActiveFrame)
	{
		for (DxfCsvBuilder::ExportEdge& e : edges)
		{
			e.start = WorkingFrame::transformPoint(activeFrameBasis, e.start);
			e.end = WorkingFrame::transformPoint(activeFrameBasis, e.end);
		}
		for (DxfCsvBuilder::ExportCorner& c : corners)
		{
			c.position = WorkingFrame::transformPoint(activeFrameBasis, c.position);
		}
		for (PlanarSurface& f : facetSurfaces)
		{
			for (CCVector3d& p : f.boundary)
			{
				p = WorkingFrame::transformPoint(activeFrameBasis, p);
			}
			f.normal = WorkingFrame::transformVector(activeFrameBasis, f.normal);
		}
		for (DxfCsvBuilder::ExportHole& h : holes)
		{
			h.center = WorkingFrame::transformPoint(activeFrameBasis, h.center);
			h.normal = WorkingFrame::transformVector(activeFrameBasis, h.normal);
		}
		logToConsole(tr("Export DXF: using working frame '%1'.").arg(activeFrameName));
	}

	// dxfFacets is a COPY of (by now possibly frame-transformed) facetSurfaces -- built here,
	// AFTER the transform above, so both the DXF OUTLINES layer and the CSV companion
	// (buildFacetCsv(facetSurfaces) below) see identical, already-transformed coordinates.
	const std::vector<PlanarSurface> dxfFacets = m_dialog->includeFacetOutlines() ? facetSurfaces : std::vector<PlanarSurface>();

	if (edges.empty() && corners.empty() && dxfFacets.empty() && holes.empty())
	{
		const QString msg = tr("Export DXF: nothing to export (no edges, corners, visible facet outlines or holes found).");
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	const QString filename = QFileDialog::getSaveFileName(m_dialog, tr("Export DXF"), QString(), tr("DXF geometry (*.dxf)"));
	if (filename.isEmpty())
	{
		return; // user cancelled -- no status message needed
	}

	QString dxfError;
	if (!DxfExporter::WriteDxf(filename, edges, corners, dxfFacets, holes, &dxfError))
	{
		const QString msg = tr("Export DXF failed: %1").arg(dxfError);
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		return;
	}

	QString csvNote;
	if (m_dialog->exportCsvCompanion() && !facetSurfaces.empty())
	{
		const QFileInfo dxfInfo(filename);
		const QString csvPath = QDir(dxfInfo.absolutePath()).filePath(dxfInfo.completeBaseName() + QStringLiteral(".csv"));
		QFile csvFile(csvPath);
		if (csvFile.open(QIODevice::WriteOnly | QIODevice::Text))
		{
			const std::string csv = DxfCsvBuilder::buildFacetCsv(facetSurfaces);
			csvFile.write(csv.data(), static_cast<qint64>(csv.size()));
			csvFile.close();
			csvNote = tr(", CSV '%1'").arg(QFileInfo(csvPath).fileName());
		}
		else
		{
			csvNote = tr(" (CSV companion FAILED to write)");
		}
	}

	// R16: hole CSV companion -- own file (own column schema, distinct from the facet CSV
	// above), same "<basename>_holes.csv" naming so both companions sit next to the DXF and are
	// unambiguous about which one is which. Written whenever holes exist, independent of the
	// "Export CSV companion" checkbox's OWN gate for the facet CSV (P10 doesn't tie the hole CSV
	// to that checkbox -- holes are gesture results, always exported alongside the DXF HOLES
	// layer they describe, mirroring how EDGES/CORNERS never had an optional-CSV gate either).
	QString holeCsvNote;
	if (!holes.empty())
	{
		const QFileInfo dxfInfo(filename);
		const QString holeCsvPath = QDir(dxfInfo.absolutePath()).filePath(dxfInfo.completeBaseName() + QStringLiteral("_holes.csv"));
		QFile holeCsvFile(holeCsvPath);
		if (holeCsvFile.open(QIODevice::WriteOnly | QIODevice::Text))
		{
			const std::string csv = DxfCsvBuilder::buildHoleCsv(holes);
			holeCsvFile.write(csv.data(), static_cast<qint64>(csv.size()));
			holeCsvFile.close();
			holeCsvNote = tr(", hole CSV '%1'").arg(QFileInfo(holeCsvPath).fileName());
		}
		else
		{
			holeCsvNote = tr(" (hole CSV companion FAILED to write)");
		}
	}

	// S2: names the working frame used, if any (Roadmap S2 spec: "Statuszeile/Konsole nennt das
	// verwendete Frame") -- empty string (no visible change) when "(None)" was selected.
	const QString frameNote = haveActiveFrame ? tr(", frame '%1'").arg(activeFrameName) : QString();

	const QString msg = tr("Export DXF: %1 edge(s), %2 corner(s), %3 outline(s), %4 hole(s) -> '%5'%6%7%8")
	                        .arg(edges.size())
	                        .arg(corners.size())
	                        .arg(dxfFacets.size())
	                        .arg(holes.size())
	                        .arg(QFileInfo(filename).fileName())
	                        .arg(csvNote, holeCsvNote, frameNote);
	m_dialog->setStatusMessage(msg);
	logToConsole(msg);
}

namespace
{
	//! R10f/B13: resolves `uid` against `collected` directly first; if not found, follows
	//! `redirects` (supersededUniqueID -> replacingFacetUniqueID) iteratively -- covers a
	//! source that Pick & Trim has since superseded, including a chain of several re-trims.
	//! Bounded by kMaxSupersessionRedirectDepth; returns -1 if unresolvable within that bound.
	int resolveUniqueIdWithRedirects(unsigned uid,
	                                 const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
	                                 const std::unordered_map<unsigned, unsigned>& redirects)
	{
		for (int depth = 0; depth < kMaxSupersessionRedirectDepth; ++depth)
		{
			for (size_t i = 0; i < collected.size(); ++i)
			{
				if (collected[i].entity->getUniqueID() == uid)
				{
					return static_cast<int>(i);
				}
			}
			const auto it = redirects.find(uid);
			if (it == redirects.end() || it->second == uid)
			{
				return -1;
			}
			uid = it->second;
		}
		return -1;
	}

	//! R20: read-only counterpart to qPlaneRelations::ensureEntityId() -- never backfills/
	//! writes, just reads `entity`'s SASR.EntityId if present (0 if absent, same "no id"
	//! convention as EntityIdRegistry.h). Kept as a free function (not a class method) so it can
	//! be called from resolveEdgeRelation()'s const context.
	int readEntityId(ccHObject* entity)
	{
		if (!entity || !entity->hasMetaData(EntityIdRegistry::kMetaEntityId))
		{
			return 0;
		}
		return entity->getMetaData(EntityIdRegistry::kMetaEntityId).toInt();
	}

	//! R20: fallback counterpart to resolveUniqueIdWithRedirects() above -- finds `stableId` (a
	//! SASR.EntityId) among `collected`'s own SASR.EntityId metadata. This is the ordinary
	//! resolution path for an edge that was created in an EARLIER session and then survived a
	//! .bin reload: V82 means every runtime UID (and therefore every supersession redirect entry
	//! built from them) changes on load, but SASR.EntityId does not (EntityIdRegistry.h).
	//! Returns -1 if `stableId <= 0` (no fallback id available, e.g. a pre-R20 edge) or no
	//! current entity carries a matching SASR.EntityId.
	int resolveStableEntityId(int stableId, const std::vector<PlanarEntityAdapter::CollectedEntity>& collected)
	{
		if (stableId <= 0)
		{
			return -1;
		}
		for (size_t i = 0; i < collected.size(); ++i)
		{
			if (readEntityId(collected[i].entity) == stableId)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}
}

bool qPlaneRelations::resolveEdgeRelation(ccPolyline* edge,
                                         const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
                                         const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
                                         PlaneRelation& outRelation, bool* usedStableIdFallback) const
{
	if (usedStableIdFallback)
	{
		*usedStableIdFallback = false;
	}
	if (!edge || edge->size() < 2)
	{
		return false;
	}
	if (!edge->hasMetaData(kMetaSourceAUniqueId) || !edge->hasMetaData(kMetaSourceBUniqueId))
	{
		// Legacy edge, created before R9h -- no unique-ID metadata to resolve against.
		return false;
	}

	const unsigned uidA = edge->getMetaData(kMetaSourceAUniqueId).toUInt();
	const unsigned uidB = edge->getMetaData(kMetaSourceBUniqueId).toUInt();

	int indexA = resolveUniqueIdWithRedirects(uidA, collected, supersessionRedirects);
	int indexB = resolveUniqueIdWithRedirects(uidB, collected, supersessionRedirects);
	// R20: the raw-UID/redirect path above is a same-session fast path only -- it always fails
	// for an edge that was persisted, then reloaded (every runtime UID changes on load, V82).
	// Fall back to the .bin-stable SASR.Edge.FacetIdA/B (absent on a pre-R20 edge, in which case
	// resolveStableEntityId() itself returns -1 and behaviour is unchanged from before R20).
	if (indexA < 0)
	{
		indexA = resolveStableEntityId(edge->getMetaData(EntityIdRegistry::kMetaEdgeFacetIdA).toInt(), collected);
		if (indexA >= 0 && usedStableIdFallback)
		{
			*usedStableIdFallback = true;
		}
	}
	if (indexB < 0)
	{
		indexB = resolveStableEntityId(edge->getMetaData(EntityIdRegistry::kMetaEdgeFacetIdB).toInt(), collected);
		if (indexB >= 0 && usedStableIdFallback)
		{
			*usedStableIdFallback = true;
		}
	}
	if (indexA < 0 || indexB < 0 || indexA == indexB)
	{
		// One (or both) source planes aren't part of the current collection, even after
		// following any supersession redirect chain AND the SASR.EntityId fallback.
		return false;
	}

	const CCVector3* p0 = edge->getPoint(0);
	const CCVector3* p1 = edge->getPoint(1);
	if (!p0 || !p1)
	{
		return false;
	}

	PlaneRelation relation;
	relation.indexA = std::min(indexA, indexB);
	relation.indexB = std::max(indexA, indexB);
	relation.type = RelationType::Intersecting;
	relation.hasEdge = true;
	relation.edgeStart = toCCVector3d(*p0);
	relation.edgeEnd = toCCVector3d(*p1);
	CCVector3d dir = relation.edgeEnd - relation.edgeStart;
	relation.edgeLength = dir.norm();
	if (relation.edgeLength > 1e-12)
	{
		dir /= relation.edgeLength;
	}
	relation.edgeDirection = dir;

	outRelation = relation;
	return true;
}

void qPlaneRelations::collectResolvedEdgeRelations(ccHObject* group,
                                                   const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
                                                   const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
                                                   std::vector<PlaneRelation>& outRelations,
                                                   QStringList* skippedEdgeNames,
                                                   int* stableIdFallbackCount) const
{
	if (!group)
	{
		return;
	}

	for (unsigned i = 0; i < group->getChildrenNumber(); ++i)
	{
		ccHObject* child = group->getChild(i);
		if (!child || !child->isKindOf(CC_TYPES::POLY_LINE))
		{
			continue;
		}
		ccPolyline* edge = static_cast<ccPolyline*>(child);

		PlaneRelation relation;
		bool usedStableIdFallback = false;
		if (resolveEdgeRelation(edge, collected, supersessionRedirects, relation, &usedStableIdFallback))
		{
			outRelations.push_back(relation);
			if (usedStableIdFallback && stableIdFallbackCount)
			{
				++(*stableIdFallbackCount);
			}
		}
		else if (skippedEdgeNames)
		{
			skippedEdgeNames->push_back(edge->getName());
		}
	}
}

qPlaneRelations::MaintainEdgesResult qPlaneRelations::maintainAffectedEdges(ccHObject* root, ccHObject* commonParent,
                                                                            const std::vector<unsigned>& skipEdgeUids,
                                                                            const RelationParams& params, UndoEntry& undoEntry)
{
	MaintainEdgesResult result;
	if (!root || !commonParent || !m_app)
	{
		return result;
	}

	// Same resolution mechanism rebuildCornersFromExistingEdges() uses for corners: `collected`
	// is every currently-live planar surface under `commonParent`, `supersessionRedirects` maps
	// every historical (superseded) UID -- including whole chains -- to whichever facet
	// currently carries that geometry.
	const ccHObject::Container selection = { commonParent };
	const std::vector<PlanarEntityAdapter::CollectedEntity> collected = PlanarEntityAdapter::collect(selection);
	const std::unordered_map<unsigned, unsigned> supersessionRedirects = PlanarEntityAdapter::collectSupersessionRedirects(selection);

	std::vector<ccPolyline*> candidates;
	auto gather = [&](ccHObject* group) {
		if (!group)
		{
			return;
		}
		for (unsigned i = 0; i < group->getChildrenNumber(); ++i)
		{
			ccHObject* child = group->getChild(i);
			if (!child || !child->isKindOf(CC_TYPES::POLY_LINE))
			{
				continue;
			}
			if (child->getMetaData(kMetaSource).toString() != QString(kSourceInteractive))
			{
				continue; // R11m item 3: only Pick & Trim/Close Corner's own facet-lineage edges
			}
			if (!child->hasMetaData(kMetaSourceAUniqueId) || !child->hasMetaData(kMetaSourceBUniqueId))
			{
				continue;
			}
			if (std::find(skipEdgeUids.begin(), skipEdgeUids.end(), child->getUniqueID()) != skipEdgeUids.end())
			{
				continue; // already freshly (re)created by this same run's own createOrUpdatePairEdge() call
			}
			candidates.push_back(static_cast<ccPolyline*>(child));
		}
	};
	gather(root);
	gather(findInteractiveGroup(root));
	traceB27(QStringLiteral("CloseCorner/MaintainEdges: enter candidates=%1 skipCount=%2")
	             .arg(candidates.size())
	             .arg(skipEdgeUids.size()));

	int skippedUnresolvable = 0;
	const size_t guardLimit = traceGuardLimit(candidates.size());
	size_t guardCounter = 0;
	for (ccPolyline* edge : candidates)
	{
		++guardCounter;
		if (guardCounter > guardLimit)
		{
			result.guardTripped = true;
			result.guardMessage = QStringLiteral("GUARD TRIPPED: maintainAffectedEdges, counter=%1, limit=%2, candidates=%3")
			                          .arg(guardCounter)
			                          .arg(guardLimit)
			                          .arg(candidates.size());
			traceB27(result.guardMessage);
			return result;
		}

		if (!edge)
		{
			continue;
		}

		const unsigned uidA = edge->getMetaData(kMetaSourceAUniqueId).toUInt();
		const unsigned uidB = edge->getMetaData(kMetaSourceBUniqueId).toUInt();
		traceB27(QStringLiteral("CloseCorner/MaintainEdges: edgeUid=%1 sourceA=%2 sourceB=%3")
		             .arg(edge->getUniqueID())
		             .arg(uidA)
		             .arg(uidB));
		int indexA = resolveUniqueIdWithRedirects(uidA, collected, supersessionRedirects);
		int indexB = resolveUniqueIdWithRedirects(uidB, collected, supersessionRedirects);
		// R20: same SASR.EntityId fallback as resolveEdgeRelation() -- the raw-UID path above
		// only ever resolves within the SAME session an edge was created in; after a .bin
		// reload every runtime UID (and redirect entry built from them) changes, V82, but
		// SASR.Edge.FacetIdA/B do not.
		bool usedStableIdFallback = false;
		if (indexA < 0)
		{
			indexA = resolveStableEntityId(edge->getMetaData(EntityIdRegistry::kMetaEdgeFacetIdA).toInt(), collected);
			usedStableIdFallback = usedStableIdFallback || (indexA >= 0);
		}
		if (indexB < 0)
		{
			indexB = resolveStableEntityId(edge->getMetaData(EntityIdRegistry::kMetaEdgeFacetIdB).toInt(), collected);
			usedStableIdFallback = usedStableIdFallback || (indexB >= 0);
		}
		if (usedStableIdFallback)
		{
			// R20 verification trace (P22): confirms the fallback actually engaged for a
			// specific edge, e.g. the first Trim/Close Corner run after a .bin reload touching
			// a pair whose edge predates that reload.
			traceB27(QStringLiteral("CloseCorner/MaintainEdges: edgeUid=%1 resolved via SASR.EntityId fallback (raw UID unresolvable).")
			             .arg(edge->getUniqueID()));
		}
		if (indexA < 0 || indexB < 0 || indexA == indexB)
		{
			// Item 3: unresolvable facet lineage (or a source outside `commonParent`'s subtree
			// entirely), even after the R20 SASR.EntityId fallback -- leave this edge untouched,
			// no assumption about what it means.
			++skippedUnresolvable;
			traceB27(QStringLiteral("CloseCorner/MaintainEdges: edgeUid=%1 result=unchanged reason=unresolvable indexA=%2 indexB=%3")
			             .arg(edge->getUniqueID())
			             .arg(indexA)
			             .arg(indexB));
			continue;
		}

		const PlanarEntityAdapter::CollectedEntity& sideA = collected[indexA];
		const PlanarEntityAdapter::CollectedEntity& sideB = collected[indexB];

		// Strict/gated M1 contact (RelationEngine::computePairRelation()), not the forced/union
		// semantics createOrUpdatePairEdge() itself uses -- there is no fresh user click to
		// anchor a "confirmed contact, span the gap" story for a pair neither side of this
		// operation directly clicked on; the current real geometry is the only available truth,
		// and it must never claim contact beyond what still genuinely exists (B25's core
		// invariant: edges end at the current facet boundaries).
		const PlaneRelation relation = RelationEngine::computePairRelation(sideA.surface, sideB.surface, params);

		UpdatedEdgeSnapshot snapshot;
		if (buildEdgeSnapshot(edge, snapshot))
		{
			undoEntry.updatedEdgeSnapshots.push_back(std::move(snapshot));
		}
		const unsigned edgeUid = edge->getUniqueID();
		traceB27(QStringLiteral("CloseCorner/MaintainEdges/Delete: entry uid=%1 vertices=%2")
		             .arg(edgeUid)
		             .arg(edge->size()));
		const TrackedStatePurgeResult purgeResult = purgeEntityFromTrackedState(edgeUid, edge);
		traceB27(QStringLiteral("CloseCorner/MaintainEdges/Delete: after purge uid=%1 selectionCleanup=%2 highlightCleanup=%3 slotsCleared=%4 gestureAborted=%5")
		             .arg(edgeUid)
		             .arg(purgeResult.selectionCleared ? QStringLiteral("yes") : QStringLiteral("no"))
		             .arg(purgeResult.highlightCleared ? QStringLiteral("yes") : QStringLiteral("no"))
		             .arg(purgeResult.slotsCleared ? QStringLiteral("yes") : QStringLiteral("no"))
		             .arg(purgeResult.gestureAborted ? QStringLiteral("yes") : QStringLiteral("no")));
		traceB27(QStringLiteral("CloseCorner/MaintainEdges/Delete: before remove uid=%1 api=ccMainAppInterface::removeFromDB(autoDelete=true)")
		             .arg(edgeUid));
		m_app->removeFromDB(edge, true);
		traceB27(QStringLiteral("CloseCorner/MaintainEdges/Delete: after remove uid=%1").arg(edgeUid));

		if (!relation.hasEdge)
		{
			traceB27(QStringLiteral("CloseCorner/MaintainEdges: edgeUid=%1 result=deleted").arg(edgeUid));
			continue; // no real contact left -- deleted, not recreated (never merely hidden)
		}

		ccHObject* group = findInteractiveGroup(root);
		ccPolyline* rebuilt = createEdgeEntity(relation, sideA.entity, sideB.entity, true);
		if (rebuilt)
		{
			(group ? group : root)->addChild(rebuilt);
			undoEntry.createdEntityUids.push_back(rebuilt->getUniqueID());
			++result.maintainedCount;
			traceB27(QStringLiteral("CloseCorner/MaintainEdges: edgeUid=%1 result=updated newUid=%2 vertices=%3")
			             .arg(edgeUid)
			             .arg(rebuilt->getUniqueID())
			             .arg(rebuilt->size()));
		}
		else
		{
			traceB27(QStringLiteral("CloseCorner/MaintainEdges: edgeUid=%1 result=unchanged reason=rebuild-failed")
			             .arg(edgeUid));
		}
	}

	(void)skippedUnresolvable; // diagnostic only -- item 3 says "leave untouched", not "report"
	traceB27(QStringLiteral("CloseCorner/MaintainEdges: exit maintained=%1 skippedUnresolvable=%2")
	             .arg(result.maintainedCount)
	             .arg(skippedUnresolvable));
	return result;
}

int qPlaneRelations::rebuildCornersFromExistingEdges(ccHObject* root,
                                                     const std::vector<PlanarEntityAdapter::CollectedEntity>& collected,
                                                     const std::unordered_map<unsigned, unsigned>& supersessionRedirects,
                                                     const RelationParams& params,
                                                     QStringList* skippedEdgeNames) // R18: non-const (purge discipline)
{
	if (!root || !m_app)
	{
		return 0;
	}

	std::vector<PlanarSurface> surfaces;
	surfaces.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		surfaces.push_back(item.surface);
	}

	// R18 (replaces B7's "ALL edges under this root, regardless of Source"): corner input is
	// the Interactive subfolder's gesture edges ONLY. Auto intersection-edge entities are no
	// longer created (user decision 2026-07-12, option a), and legacy ones still present in a
	// pre-R18 scene must not resurrect corner markers on stale geometry (B32) -- they are
	// swept by the next Compute Relations run and never read here. Result: no corner marker
	// can exist without live interactive edges backing it (B32 impossible by construction).
	std::vector<PlaneRelation> relations;
	int stableIdFallbackCount = 0;
	collectResolvedEdgeRelations(findInteractiveGroup(root), collected, supersessionRedirects, relations, skippedEdgeNames, &stableIdFallbackCount);
	if (stableIdFallbackCount > 0)
	{
		// R20 verification trace (P22): confirms the SASR.EntityId fallback is actually doing
		// its job -- e.g. right after a .bin reload, where every runtime UID/redirect changed
		// (V82) but the persisted edges' SASR.Edge.FacetIdA/B still matched their source facets.
		traceB27(QStringLiteral("R20: %1 edge(s) under 'Interactive' resolved via the SASR.EntityId fallback (raw UID unresolvable, e.g. after a .bin reload).")
		             .arg(stableIdFallbackCount));
	}

	const std::vector<CornerPoint> corners = RelationEngine::computeCornerPoints(surfaces, relations, params);

	// Replace only the "auto" corner-point entities -- edges are never touched here.
	std::vector<ccHObject*> oldCorners;
	for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
	{
		ccHObject* child = root->getChild(i);
		if (child && child->getMetaData(kMetaType).toString() == QStringLiteral("CornerPoint")
		    && child->getMetaData(kMetaSource).toString() == QString(kSourceAuto))
		{
			oldCorners.push_back(child);
		}
	}
	for (ccHObject* child : oldCorners)
	{
		// R18: purge discipline (AGENTS.md delete-/lifetime fact), same as every other
		// plugin-initiated removal path.
		purgeEntityFromTrackedState(child->getUniqueID(), child);
		m_app->removeFromDB(child, true);
	}

	int cornerCount = 0;
	for (const CornerPoint& corner : corners)
	{
		ccHObject* entityA = collected[corner.indexA].entity;
		ccHObject* entityB = collected[corner.indexB].entity;
		ccHObject* entityC = collected[corner.indexC].entity;

		ccPointCloud* cornerEntity = createCornerEntity(corner, entityA, entityB, entityC);
		if (cornerEntity)
		{
			root->addChild(cornerEntity);
			++cornerCount;
		}
	}

	QVariantMap rootMetadata;
	rootMetadata[kMetaCornerCount] = cornerCount;
	root->setMetaData(rootMetadata, true);

	// R9k/B9: rebuildCornersFromExistingEdges() only ever reuses an existing root (it returns
	// early above if findExistingResultsRoot() found none) -- it never goes through
	// attachResultsRoot()'s addToDB(), so without this the new/replaced corner-point entities
	// sat in the DB tree unseen until an unrelated viewport change forced a repaint (V11).
	refreshResultsView();

	return cornerCount;
}

void qPlaneRelations::computeAndBuildResults(const RelationParams& params)
{
	if (!m_app)
	{
		return;
	}

	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());

	// M3: per-entity dump used to be unconditional ccLog::Print() console noise on every single
	// Compute Relations click, regardless of scene size -- moved into the traceB27() file-trace
	// channel (marker-file-gated), which is only ever consulted during an active investigation.
	traceB27(QStringLiteral("computeAndBuildResults: collected %1 planar entities").arg(collected.size()));
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		traceB27(QStringLiteral("  '%1' (%2, %3 boundary points)")
		             .arg(item.entity->getName(),
		                  item.entity->isKindOf(CC_TYPES::PLANE) ? "plane" : "facet")
		             .arg(item.surface.boundary.size()));
	}

	if (collected.size() < 2)
	{
		ccLog::Warning("[qPlaneRelations] Need at least 2 planar entities (ccPlane/ccFacet) in the selection.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("%1 entities collected -- need at least 2.").arg(collected.size()));
		}
		return;
	}

	// R8: results are scoped to the common ancestor of THIS run's source entities -- only a
	// previous results root under that same ancestor is replaced (found via metadata, not via
	// m_resultsRoot), so a run on a different cloud/scene doesn't wipe out unrelated results.
	std::vector<ccHObject*> sourceEntities;
	sourceEntities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		sourceEntities.push_back(item.entity);
	}
	ccHObject* commonParent = findCommonAncestor(sourceEntities);
	// R9d: replace only THIS run's own previous "auto" results -- an existing root (if any)
	// is reused in place, and only its direct children tagged PlaneRelations.Source=="auto"
	// are removed. Interactive edges (under the "Interactive" subfolder) and anything
	// without our tag (foreign/legacy content) survive untouched.
	ccHObject* root = findExistingResultsRoot(commonParent);
	bool isNewRoot = false;
	if (root)
	{
		std::vector<ccHObject*> autoChildren;
		for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
		{
			ccHObject* child = root->getChild(i);
			if (child && child->getMetaData(kMetaSource).toString() == QString(kSourceAuto))
			{
				autoChildren.push_back(child);
			}
		}
		for (ccHObject* child : autoChildren)
		{
			// R18: purge discipline (AGENTS.md delete-/lifetime fact) added to this sweep --
			// it now doubles as the deterministic legacy cleanup for pre-R18 scenes (old auto
			// "IntersectionEdge"/"CornerPoint" entities), so it must clear tracked state like
			// every other plugin-initiated removal path.
			purgeEntityFromTrackedState(child->getUniqueID(), child);
			m_app->removeFromDB(child, true);
		}
	}
	else
	{
		root = makeResultsGroup("Plane Relations");
		isNewRoot = true;
	}

	std::vector<PlanarSurface> surfaces;
	surfaces.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		surfaces.push_back(item.surface);
	}

	// R10f/B13: see onUpdateCornersRequested() -- same redirect for a source superseded by
	// Pick & Trim since the interactive edge referencing it was created.
	const std::unordered_map<unsigned, unsigned> supersessionRedirects =
	    PlanarEntityAdapter::collectSupersessionRedirects(m_app->getSelectedEntities());

	// R9h/B7: an auto pass must not create a duplicate edge for a pair already represented by
	// an interactive edge, and the corner step must still see that interactive edge. Resolve
	// the (untouched) Interactive subfolder's edges against THIS run's collection first.
	std::vector<PlaneRelation> manualRelations;
	QStringList skippedInteractiveEdges;
	int stableIdFallbackCount = 0;
	collectResolvedEdgeRelations(findInteractiveGroup(root), collected, supersessionRedirects, manualRelations, &skippedInteractiveEdges, &stableIdFallbackCount);
	if (stableIdFallbackCount > 0)
	{
		// R20 verification trace (P22): same fallback as rebuildCornersFromExistingEdges()'s own
		// trace call -- surfaced here too since Compute Relations is the entry point a user
		// actually clicks after reloading a project.
		traceB27(QStringLiteral("R20: %1 edge(s) under 'Interactive' resolved via the SASR.EntityId fallback (raw UID unresolvable, e.g. after a .bin reload).")
		             .arg(stableIdFallbackCount));
	}
	std::vector<std::pair<int, int>> excludePairs;
	excludePairs.reserve(manualRelations.size());
	for (const PlaneRelation& manual : manualRelations)
	{
		excludePairs.emplace_back(manual.indexA, manual.indexB);
	}

	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, params, excludePairs);
	const size_t autoRelationCount = relations.size();

	// R5/R6/R9h: corner points are computed from (and can extend) the pairwise edges above,
	// PLUS the interactive edges resolved as manual input -- must run before the auto edges are
	// turned into ccPolylines, so the extended geometry is what actually gets built. The manual
	// relations are only ever read here (never turned into entities of their own -- the
	// interactive edges already exist in the tree, untouched).
	std::vector<PlaneRelation> combined = relations;
	combined.insert(combined.end(), manualRelations.begin(), manualRelations.end());
	const std::vector<CornerPoint> corners = RelationEngine::computeCornerPoints(surfaces, combined, params);
	relations.assign(combined.begin(), combined.begin() + static_cast<long>(autoRelationCount));

	// R18 (user decision 2026-07-12, option a): Compute Relations no longer creates auto
	// intersection-edge entities or auto corner markers -- trimmed facet contours carry the
	// visual role, and the DXF export recomputes edge/corner geometry live at export time
	// (onExportDxfRequested()). The pairwise CLASSIFICATION below (table rows, status line)
	// is untouched; the status line's edge/corner counts now describe COMPUTED geometry, not
	// created entities (glossary: a Relation is a classification "optionally with a computed
	// edge" -- wording therefore unchanged).
	int edgeCount = 0;
	std::vector<RelationTableRow> tableRows;
	tableRows.reserve(relations.size());
	for (const PlaneRelation& relation : relations)
	{
		ccHObject* entityA = collected[relation.indexA].entity;
		ccHObject* entityB = collected[relation.indexB].entity;

		RelationTableRow row;
		row.nameA = entityA->getName();
		row.nameB = entityB->getName();
		row.type = relation.type;
		row.angleDeg = relation.angleDeg;
		row.hasDistance = (relation.type != RelationType::Intersecting);
		row.distance = relation.distance;
		row.hasEdge = relation.hasEdge;
		row.edgeLength = relation.edgeLength;
		row.orthogonal = relation.orthogonal;
		tableRows.push_back(row);

		if (relation.hasEdge)
		{
			++edgeCount;
		}
	}

	const int cornerCount = static_cast<int>(corners.size());

	if (m_dialog)
	{
		m_dialog->setRelationRows(tableRows);
	}

	QVariantMap rootMetadata;
	rootMetadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	rootMetadata[kMetaCollectionType] = QStringLiteral("RelationResults");
	rootMetadata[kMetaSourcePlugin] = QStringLiteral("qPlaneRelations");
	rootMetadata[kMetaEntityCount] = static_cast<int>(collected.size());
	rootMetadata[kMetaPairCount] = static_cast<int>(relations.size());
	rootMetadata[kMetaCornerCount] = cornerCount;
	root->setMetaData(rootMetadata, true);

	if (isNewRoot)
	{
		attachResultsRoot(root, commonParent);
	}
	m_resultsRoot = root;

	// R18: corner MARKERS are exclusively gesture-derived now. The auto sweep above removed
	// every existing "auto" corner entity (including pre-R18 legacy ones); rebuild the pool
	// from the Interactive subfolder's gesture edges via the same corner stage Close Corner/
	// Update Corners use -- so a Compute Relations run no longer wipes out a Close Corner
	// gesture's visible corner point. Runs AFTER attachResultsRoot() so a fresh root is
	// already part of the DB tree. Return value deliberately unused: the status line below
	// reports the COMPUTED corner count (classification), not the marker entity count.
	rebuildCornersFromExistingEdges(root, collected, supersessionRedirects, params, nullptr);

	// R9k/B9: unconditional -- the isNewRoot branch above already redraws via
	// attachResultsRoot()'s addToDB(autoRedraw=true default), but every subsequent run on the
	// same scope reuses `root` and only ever called addChild()/removeFromDB() on its children
	// (no redraw of its own, V11 finding), which is exactly the reported "Update Corners/second
	// Compute Relations doesn't show results until you zoom" symptom (B9, and B5's revised
	// hypothesis). Calling it here regardless of isNewRoot keeps this a single, central
	// post-mutation refresh instead of duplicating the call at every entity-creation site.
	refreshResultsView();

	// M3: status line/console wording translated to English (repo-wide convention, see
	// projectPlan.md glossary) -- was "N Entitaeten, M Paare, K Kanten, C Ecken" before.
	ccLog::Print(QString("[qPlaneRelations] %1 entities, %2 pairs, %3 edges, %4 corners.")
	                 .arg(collected.size())
	                 .arg(relations.size())
	                 .arg(edgeCount)
	                 .arg(cornerCount));
	ccLog::Print(QString("[qPlaneRelations] computeAndBuildResults() done: %1 relations, %2 edges, %3 corners, root %4.")
	                 .arg(relations.size())
	                 .arg(edgeCount)
	                 .arg(cornerCount)
	                 .arg(isNewRoot ? QStringLiteral("new") : QStringLiteral("reused")));
	if (m_dialog)
	{
		QString message = tr("%1 entities, %2 pairs, %3 edges, %4 corners.")
		                       .arg(collected.size())
		                       .arg(relations.size())
		                       .arg(edgeCount)
		                       .arg(cornerCount);
		if (!skippedInteractiveEdges.isEmpty())
		{
			// R10f/B13: was silent before -- names the count and the concrete reason.
			message += tr(" (%1 interactive edge(s) skipped for corner detection: source not in selection.)")
			               .arg(skippedInteractiveEdges.size());
		}
		m_dialog->setStatusMessage(message);
		logToConsole(message);
	}
}

// --- R9: interactive click-move-click mode ------------------------------------------------
//
// Deliberately does NOT go through ccPickingHub (that would toggle the window's persistent
// m_pickingMode, colliding with any other picking listener); instead it calls
// ccGLWindowInterface::startPicking(POINT_OR_TRIANGLE_PICKING) on demand, at confirmed click
// positions only (see projectPlan.md Abschnitt 3, F6-F10 facts). The camera interaction mode
// itself is left untouched -- only the signal flags needed to observe clicks/moves/releases
// are added on top (T4b/T16 pattern, AGENTS.md).

void qPlaneRelations::startInteractiveMode(InteractiveGesture gesture)
{
	if (m_interactiveModeActive || !m_app)
	{
		return;
	}

	ccGLWindowInterface* window = m_app->getActiveGLWindow();
	if (!window)
	{
		ccLog::Warning("[qPlaneRelations] No active 3D view -- cannot start Pick & Trim/Close Corner mode.");
		return;
	}

	if (!m_app->pickingHub())
	{
		ccLog::Warning("[qPlaneRelations] No picking hub available -- cannot start Pick & Trim/Close Corner mode.");
		return;
	}

	m_interactiveWindow = window;
	m_previousInteractionMode = window->getInteractionMode();

	connect(window->signalEmitter(), &ccGLWindowSignalEmitter::mouseMoved, this, &qPlaneRelations::onInteractiveMouseMoved, Qt::UniqueConnection);
	connect(window->signalEmitter(), &ccGLWindowSignalEmitter::aboutToClose, this, &qPlaneRelations::onInteractiveWindowAboutToClose, Qt::UniqueConnection);

	// Rotation/pan/zoom stay exactly as they were -- only additively enable the mouse-move
	// signal this mode needs for the rubber-band overlay (never INTERACT_SEND_ALL_SIGNALS,
	// see AGENTS.md). Picking itself goes through ccPickingHub below, which manages the
	// window's picking mode on its own.
	window->setInteractionMode(m_previousInteractionMode | ccGLWindowInterface::INTERACT_SIG_MOUSE_MOVED);

	// exclusive=true: this mode owns picking for as long as it's active (matches
	// ccTracePolylineTool/ccPointPairRegistrationDlg precedent). POINT_OR_TRIANGLE_PICKING,
	// never ENTITY_PICKING (see F6 fact) -- ccPlane/ccFacet are triangle-pickable.
	if (!m_app->pickingHub()->addListener(this, true, true, ccGLWindowInterface::POINT_OR_TRIANGLE_PICKING))
	{
		ccLog::Warning("[qPlaneRelations] Another tool is already using point/triangle picking -- stop it first.");
		window->setInteractionMode(m_previousInteractionMode);
		window->signalEmitter()->disconnect(this);
		m_interactiveWindow = nullptr;
		return;
	}

	if (m_escapeFilterWidget)
	{
		m_escapeFilterWidget->removeEventFilter(this);
	}
	m_escapeFilterWidget = window->asWidget();
	m_escapeFilterWidget->installEventFilter(this);

	m_hasAnchor = false;
	m_anchorEntity = nullptr;
	m_cornerAnchors.clear();
	m_frameAnchors.clear();
	m_frameAwaitingOrigin = false;
	m_pendingFrameName.clear();
	m_gesture = gesture;
	m_interactiveModeActive = true;
	updateUndoButtonState();

	if (m_dialog)
	{
		switch (gesture)
		{
		case InteractiveGesture::PickTrim:
			m_dialog->setPickTrimActive(true);
			m_dialog->setStatusMessage(tr("Pick & Trim: click the surface to keep/trim first."));
			break;
		case InteractiveGesture::CloseCorner:
			m_dialog->setCloseCornerActive(true);
			m_dialog->setStatusMessage(tr("Close Corner: click the first of three surfaces."));
			break;
		case InteractiveGesture::MarkHole:
			m_dialog->setMarkHoleActive(true);
			m_dialog->setStatusMessage(tr("Mark Hole: hover a facet, then click to place."));
			break;
		case InteractiveGesture::DefineFrame:
			m_dialog->setDefineFrameActive(true);
			m_dialog->setStatusMessage(tr("Define frame: click the floor facet."));
			break;
		}
	}
}

void qPlaneRelations::stopInteractiveMode()
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	cancelCurrentGesture();

	if (m_app && m_app->pickingHub())
	{
		m_app->pickingHub()->removeListener(this);
	}
	if (m_interactiveWindow)
	{
		m_interactiveWindow->signalEmitter()->disconnect(this);
		m_interactiveWindow->setInteractionMode(m_previousInteractionMode);
	}
	if (m_escapeFilterWidget)
	{
		m_escapeFilterWidget->removeEventFilter(this);
	}
	m_escapeFilterWidget = nullptr;
	m_interactiveWindow = nullptr;
	m_interactiveModeActive = false;

	// R11l/B24 (revises R9e): "Hide point clouds" is bound ONLY to the checkbox itself and to
	// the dialog closing (onDialogClosingWhileActive(), which does its own explicit
	// restoreObstructingClouds()/restorePlanarCandidates() independent of this function) --
	// NEITHER a tool/mode switch NOR stopping the interactive mode altogether (this function is
	// exactly what implements both) touches it anymore. Previously this unconditionally called
	// restoreObstructingClouds() + unchecked the box on every call, including the "switch mode"
	// callers below (stopInteractiveMode() then immediately startInteractiveMode() again) --
	// which meant clouds reappeared and had to be re-hidden by hand on every single mode switch
	// (B24). `m_hiddenCloudsPreviousVisibility` (see hideObstructingClouds()/
	// restoreObstructingClouds()) is deliberately mode-independent state already; simply not
	// touching it here is the whole fix.

	// R16: the ring preview is its own overlay (not part of cancelCurrentGesture()'s
	// showOverlay(false) above, which only ever manages the rubber-band/anchor-marker pair) --
	// torn down unconditionally here too, harmless no-op if Mark Hole was never the active
	// gesture (showHoleRingPreview(false) is idempotent, mirrors showOverlay()'s own contract).
	showHoleRingPreview(false);
	m_holeRingPreviewThrottle.invalidate();

	const InteractiveGesture endedGesture = m_gesture;
	m_gesture = InteractiveGesture::PickTrim;

	if (m_dialog)
	{
		// All four reset unconditionally -- only one could have been active, and this also
		// covers the "switch mode" callers (onPickTrimButtonClicked()/onCloseCornerButtonClicked()/
		// onMarkHoleButtonClicked()/onDefineFrameButtonClicked()) that call stopInteractiveMode()
		// on the OTHER mode before starting their own.
		m_dialog->setPickTrimActive(false);
		m_dialog->setCloseCornerActive(false);
		m_dialog->setMarkHoleActive(false);
		m_dialog->setDefineFrameActive(false);
		QString endedMessage;
		switch (endedGesture)
		{
		case InteractiveGesture::CloseCorner:
			endedMessage = tr("Close Corner mode ended.");
			break;
		case InteractiveGesture::MarkHole:
			endedMessage = tr("Mark Hole mode ended.");
			break;
		case InteractiveGesture::DefineFrame:
			endedMessage = tr("Define frame mode ended.");
			break;
		case InteractiveGesture::PickTrim:
		default:
			endedMessage = tr("Pick & Trim mode ended.");
			break;
		}
		m_dialog->setStatusMessage(endedMessage);
	}
}

std::vector<ccHObject*> qPlaneRelations::collectObstructingClouds() const
{
	std::vector<ccHObject*> clouds;
	if (!m_app)
	{
		return clouds;
	}
	ccHObject* dbRoot = m_app->dbRootObject();
	if (!dbRoot)
	{
		return clouds;
	}

	// R9j: every ccPointCloud in the ENTIRE DB tree can obstruct a pick, not just the
	// ancestor clouds of the currently selected candidates (R9e's original heuristic missed
	// sibling clouds -- e.g. a raw scan cloud sitting next to, not above, its SeededPlane
	// result planes -- confirmed practice-relevant, see session-handoff.md). Excluded: this
	// plugin's own results -- a whole "RelationResults" subtree is skipped without recursing
	// into it at all, which covers corner-point markers (themselves ccPointClouds!) and every
	// edge's own 2-point vertex cloud in one check, without needing per-node metadata lookups.
	std::vector<ccHObject*> toVisit;
	toVisit.push_back(dbRoot);
	while (!toVisit.empty())
	{
		ccHObject* node = toVisit.back();
		toVisit.pop_back();

		if (node->getMetaData(kMetaCollectionType).toString() == QStringLiteral("RelationResults"))
		{
			continue; // skip this results root AND everything under it
		}
		if (node != dbRoot && node->isKindOf(CC_TYPES::POINT_CLOUD))
		{
			clouds.push_back(node);
		}
		for (unsigned i = 0; i < node->getChildrenNumber(); ++i)
		{
			toVisit.push_back(node->getChild(i));
		}
	}

	return clouds;
}

void qPlaneRelations::hideObstructingClouds()
{
	if (!m_hiddenCloudsPreviousVisibility.empty())
	{
		// Already hidden -- don't clobber the remembered pre-hide state.
		return;
	}

	for (ccHObject* cloud : collectObstructingClouds())
	{
		m_hiddenCloudsPreviousVisibility.emplace_back(cloud, cloud->isVisible());
		cloud->setVisible(false);
	}

	if (m_app && !m_hiddenCloudsPreviousVisibility.empty())
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::restoreObstructingClouds()
{
	if (m_hiddenCloudsPreviousVisibility.empty())
	{
		return;
	}

	for (const std::pair<ccHObject*, bool>& entry : m_hiddenCloudsPreviousVisibility)
	{
		if (entry.first)
		{
			entry.first->setVisible(entry.second);
		}
	}
	m_hiddenCloudsPreviousVisibility.clear();

	if (m_app)
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::onHidePointCloudsToggled(bool checked)
{
	if (checked)
	{
		hideObstructingClouds();
	}
	else
	{
		restoreObstructingClouds();
	}
}

std::vector<ccHObject*> qPlaneRelations::collectPlanarCandidates() const
{
	std::vector<ccHObject*> entities;
	if (!m_app)
	{
		return entities;
	}

	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
	entities.reserve(collected.size());
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		entities.push_back(item.entity);
	}
	return entities;
}

void qPlaneRelations::hidePlanarCandidates()
{
	if (!m_hiddenPlanesPreviousVisibility.empty())
	{
		// Already hidden -- don't clobber the remembered pre-hide state.
		return;
	}

	for (ccHObject* candidate : collectPlanarCandidates())
	{
		// R10g/B14: hide the full visibility-relevant subtree (candidate + its facet
		// mesh/contour, if any), not just `candidate` itself -- otherwise a trimmed-facet
		// candidate's mesh/contour keep rendering regardless of the checkbox.
		std::vector<ccHObject*> nodes;
		collectVisibilityRelevantNodes(candidate, nodes);
		for (ccHObject* node : nodes)
		{
			m_hiddenPlanesPreviousVisibility.push_back({ node, node->isVisible(), candidate });
			node->setVisible(false);
		}
	}

	if (m_app && !m_hiddenPlanesPreviousVisibility.empty())
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::restorePlanarCandidates()
{
	if (m_hiddenPlanesPreviousVisibility.empty())
	{
		return;
	}

	for (const HiddenPlaneEntry& entry : m_hiddenPlanesPreviousVisibility)
	{
		// R10b: an entity remembered here from BEFORE a Pick & Trim superseded it must stay
		// hidden -- restoring its pre-hide visibility would silently resurrect a trimmed-away
		// source (see projectPlan.md R10b Punkt 5). The guard is always the top-level
		// candidate (R10g/B14: a mesh/contour child never carries the Superseded metadata
		// itself, only its owning facet does).
		if (entry.node && entry.guard && !entry.guard->getMetaData(kMetaSuperseded).toBool())
		{
			entry.node->setVisible(entry.previousVisibility);
		}
	}
	m_hiddenPlanesPreviousVisibility.clear();

	if (m_app)
	{
		m_app->redrawAll(false);
	}
}

void qPlaneRelations::onHidePlanesToggled(bool checked)
{
	// R9g/B6: deliberately independent of the interactive mode's lifecycle -- unlike "Hide
	// point clouds", NOT restored by stopInteractiveMode()/ESC (see PlaneRelationsDialog::
	// hidePlanesToggled doc comment and session-handoff.md R9g Befunde). A hidden planar
	// candidate keeps any prior setTempColor()/enableTempColor() anchor highlight untouched
	// -- setVisible() and the temp-color flags are independent in ccDrawableObject, so the
	// highlight reappears automatically once visibility is restored (verified by reading
	// ccHObject::draw()/ccDrawableObject.h, not just assumed -- see V-finding in the handoff).
	if (checked)
	{
		hidePlanarCandidates();
	}
	else
	{
		restorePlanarCandidates();
	}
}

void qPlaneRelations::cancelCurrentGesture()
{
	if (m_anchorEntity)
	{
		clearPlanarHighlight(m_anchorEntity);
	}
	m_anchorEntity = nullptr;
	m_hasAnchor = false;
	// R11b: clears every surface highlighted so far by an in-progress Close Corner gesture
	// (Pick Pair/Pick & Trim never populate m_cornerAnchors, so this is a no-op for them).
	for (const CornerAnchor& anchor : m_cornerAnchors)
	{
		if (m_app && anchor.entityUid != 0)
		{
			if (ccHObject* entity = m_app->dbRootObject() ? m_app->dbRootObject()->find(anchor.entityUid) : nullptr)
			{
				clearPlanarHighlight(entity);
			}
		}
	}
	m_cornerAnchors.clear();
	// S2: clears every surface highlighted so far by an in-progress Define Frame gesture (Pick &
	// Trim/Pick Pair/Close Corner never populate m_frameAnchors, so this is a no-op for them).
	for (const FrameAnchor& anchor : m_frameAnchors)
	{
		if (m_app && anchor.entityUid != 0)
		{
			if (ccHObject* entity = m_app->dbRootObject() ? m_app->dbRootObject()->find(anchor.entityUid) : nullptr)
			{
				clearPlanarHighlight(entity);
			}
		}
	}
	m_frameAnchors.clear();
	m_frameAwaitingOrigin = false;
	m_pendingFrameName.clear();
	updateUndoButtonState();
	showOverlay(false);
	if (m_interactiveWindow)
	{
		m_interactiveWindow->redraw(true, false);
	}
}

void qPlaneRelations::setAnchor(ccHObject* entity, const CCVector3& point3D)
{
	m_anchorEntity = entity;
	m_anchorPoint3D = point3D;
	m_hasAnchor = true;
	updateUndoButtonState();
	setPlanarHighlight(entity, ccColor::Rgb(255, 200, 0)); // Farbe A
}

void qPlaneRelations::showOverlay(bool visible)
{
	if (visible)
	{
		if (!m_interactiveWindow || m_rubberBand)
		{
			return;
		}

		m_rubberBandVertices = new ccPointCloud();
		m_rubberBandVertices->reserve(2);
		m_rubberBandVertices->addPoint(CCVector3(0, 0, 0));
		m_rubberBandVertices->addPoint(CCVector3(0, 0, 0));
		m_rubberBandVertices->setEnabled(false);

		m_rubberBand = new ccPolyline(m_rubberBandVertices);
		m_rubberBand->addChild(m_rubberBandVertices);
		m_rubberBand->reserve(2);
		m_rubberBand->addPointIndex(0, 2);
		m_rubberBand->setClosed(false);
		m_rubberBand->set2DMode(true);
		m_rubberBand->setForeground(true);
		m_rubberBand->setWidth(2);
		m_rubberBand->setTempColor(ccColor::Rgb(255, 200, 0));
		m_interactiveWindow->addToOwnDB(m_rubberBand);

		m_anchorMarkerVertices = new ccPointCloud();
		m_anchorMarkerVertices->reserve(4);
		for (int i = 0; i < 4; ++i)
		{
			m_anchorMarkerVertices->addPoint(CCVector3(0, 0, 0));
		}
		m_anchorMarkerVertices->setEnabled(false);

		m_anchorMarker = new ccPolyline(m_anchorMarkerVertices);
		m_anchorMarker->addChild(m_anchorMarkerVertices);
		m_anchorMarker->reserve(4);
		m_anchorMarker->addPointIndex(0, 4);
		m_anchorMarker->setClosed(true);
		m_anchorMarker->set2DMode(true);
		m_anchorMarker->setForeground(true);
		m_anchorMarker->setWidth(2);
		m_anchorMarker->setTempColor(ccColor::Rgb(255, 200, 0));
		m_interactiveWindow->addToOwnDB(m_anchorMarker);
	}
	else
	{
		if (m_interactiveWindow)
		{
			if (m_rubberBand)
			{
				m_interactiveWindow->removeFromOwnDB(m_rubberBand);
				delete m_rubberBand; // also deletes the child vertices cloud (default addChild flags)
			}
			if (m_anchorMarker)
			{
				m_interactiveWindow->removeFromOwnDB(m_anchorMarker);
				delete m_anchorMarker;
			}
		}
		m_rubberBand = nullptr;
		m_rubberBandVertices = nullptr;
		m_anchorMarker = nullptr;
		m_anchorMarkerVertices = nullptr;
	}
}

void qPlaneRelations::updateOverlay(int cursorX, int cursorY)
{
	if (!m_interactiveWindow || !m_rubberBand || !m_anchorMarker || !m_hasAnchor)
	{
		return;
	}

	// Fixed end: the anchor's 3D point, reprojected every call -- stays correct even if the
	// camera was rotated/panned/zoomed between the two clicks (ccTracePolylineTool pattern,
	// projectPlan.md Abschnitt 3 F6-F10 facts).
	ccGLCameraParameters camera;
	m_interactiveWindow->getGLCameraParameters(camera);
	CCVector3d anchor2D;
	camera.project(m_anchorPoint3D, anchor2D);
	const CCVector3 anchorCentered(static_cast<PointCoordinateType>(anchor2D.x - camera.viewport[2] / 2),
	                               static_cast<PointCoordinateType>(anchor2D.y - camera.viewport[3] / 2),
	                               0);

	// Moving end: the current cursor position, in the same centered screen coordinates.
	const QPointF cursorCentered = m_interactiveWindow->toCenteredGLCoordinates(cursorX, cursorY);
	const CCVector3 cursorPoint(static_cast<PointCoordinateType>(cursorCentered.x()),
	                           static_cast<PointCoordinateType>(cursorCentered.y()),
	                           0);

	*const_cast<CCVector3*>(m_rubberBandVertices->getPointPersistentPtr(0)) = anchorCentered;
	*const_cast<CCVector3*>(m_rubberBandVertices->getPointPersistentPtr(1)) = cursorPoint;

	constexpr PointCoordinateType kHalf = 4;
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(0)) = anchorCentered + CCVector3(-kHalf, -kHalf, 0);
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(1)) = anchorCentered + CCVector3(kHalf, -kHalf, 0);
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(2)) = anchorCentered + CCVector3(kHalf, kHalf, 0);
	*const_cast<CCVector3*>(m_anchorMarkerVertices->getPointPersistentPtr(3)) = anchorCentered + CCVector3(-kHalf, kHalf, 0);

	m_interactiveWindow->redraw(true, false);
}

bool qPlaneRelations::eventFilter(QObject* watched, QEvent* event)
{
	if (m_escapeFilterWidget && watched == m_escapeFilterWidget
	    && event->type() == QEvent::KeyPress
	    && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
	{
		if (m_hasAnchor)
		{
			// Stage 1: only abort the current gesture, the mode itself stays active.
			cancelCurrentGesture();
			if (m_dialog)
			{
				const QString message = (m_gesture == InteractiveGesture::CloseCorner)
				    ? tr("Close Corner: gesture cancelled -- click the first of three surfaces.")
				    : tr("Pick & Trim: gesture cancelled -- click the surface to keep/trim first.");
				m_dialog->setStatusMessage(message);
			}
		}
		else
		{
			// Stage 2: no gesture in progress -- exit the mode entirely.
			stopInteractiveMode();
		}
		return true;
	}

	return QObject::eventFilter(watched, event);
}

void qPlaneRelations::onPickTrimButtonClicked()
{
	// R10b/R11b: another gesture is active instead -- switch modes.
	if (m_interactiveModeActive && m_gesture != InteractiveGesture::PickTrim)
	{
		stopInteractiveMode();
		startInteractiveMode(InteractiveGesture::PickTrim);
		return;
	}

	if (!m_interactiveModeActive)
	{
		startInteractiveMode(InteractiveGesture::PickTrim);
	}
	else if (m_hasAnchor)
	{
		cancelCurrentGesture();
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick & Trim: gesture cancelled -- click the surface to keep/trim first."));
		}
	}
	else
	{
		stopInteractiveMode();
	}
}

void qPlaneRelations::onCloseCornerButtonClicked()
{
	// R10b/R11b: another gesture is active instead -- switch modes.
	if (m_interactiveModeActive && m_gesture != InteractiveGesture::CloseCorner)
	{
		stopInteractiveMode();
		startInteractiveMode(InteractiveGesture::CloseCorner);
		return;
	}

	if (!m_interactiveModeActive)
	{
		startInteractiveMode(InteractiveGesture::CloseCorner);
	}
	else if (!m_cornerAnchors.empty())
	{
		cancelCurrentGesture();
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Close Corner: gesture cancelled -- click the first of three surfaces."));
		}
	}
	else
	{
		stopInteractiveMode();
	}
}

void qPlaneRelations::onMarkHoleButtonClicked()
{
	// R16: another gesture is active instead -- switch modes (same convention as
	// onPickTrimButtonClicked()/onCloseCornerButtonClicked()).
	if (m_interactiveModeActive && m_gesture != InteractiveGesture::MarkHole)
	{
		stopInteractiveMode();
		startInteractiveMode(InteractiveGesture::MarkHole);
		return;
	}

	if (!m_interactiveModeActive)
	{
		startInteractiveMode(InteractiveGesture::MarkHole);
	}
	else
	{
		// R16: Mark Hole is a ONE-click gesture -- there is no in-progress-anchor "cancel just
		// the gesture" middle state (unlike Pick & Trim/Close Corner), so a second button click
		// while already active always exits the mode entirely.
		stopInteractiveMode();
	}
}

void qPlaneRelations::onDefineFrameButtonClicked()
{
	// S2: another gesture is active instead -- switch modes (same convention as
	// onPickTrimButtonClicked()/onCloseCornerButtonClicked()/onMarkHoleButtonClicked()).
	if (m_interactiveModeActive && m_gesture != InteractiveGesture::DefineFrame)
	{
		stopInteractiveMode();
		startInteractiveMode(InteractiveGesture::DefineFrame);
		return;
	}

	if (!m_interactiveModeActive)
	{
		startInteractiveMode(InteractiveGesture::DefineFrame);
	}
	else if (!m_frameAnchors.empty() || m_frameAwaitingOrigin)
	{
		cancelCurrentGesture();
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Define frame: gesture cancelled -- click the floor facet to start again."));
		}
	}
	else
	{
		stopInteractiveMode();
	}
}

void qPlaneRelations::onDeleteFrameRequested()
{
	if (!m_app || !m_dialog)
	{
		return;
	}

	const QString selected = m_dialog->selectedWorkingFrameName();
	if (selected.isEmpty())
	{
		const QString msg = tr("Delete frame: nothing selected (\"None\" is not a frame).");
		m_dialog->setStatusMessage(msg);
		return;
	}

	ccHObject* root = findWorkingFramesRoot();
	ccHObject* frameEntity = nullptr;
	if (root)
	{
		for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
		{
			ccHObject* child = root->getChild(i);
			if (child && child->getMetaData(kMetaType).toString() == QStringLiteral("WorkingFrame") && child->getName() == selected)
			{
				frameEntity = child;
				break;
			}
		}
	}

	if (!frameEntity)
	{
		const QString msg = tr("Delete frame: '%1' not found (already deleted?).").arg(selected);
		m_dialog->setStatusMessage(msg);
		logToConsole(msg);
		refreshWorkingFrameCombo();
		return;
	}

	// S2 spec (Johannes, 2026-07-19): frame creation is NOT undo-worthy -- Delete is sufficient,
	// no UndoEntry/RedoEntry involved (unlike every other entity this class creates).
	purgeEntityFromTrackedState(frameEntity->getUniqueID(), frameEntity);
	if (root->getMetaData(kMetaActiveWorkingFrameName).toString() == selected)
	{
		root->removeMetaData(kMetaActiveWorkingFrameName);
	}
	if (m_app)
	{
		m_app->removeFromDB(frameEntity, true);
		m_app->redrawAll(false);
	}

	const QString msg = tr("Delete frame: '%1' removed.").arg(selected);
	m_dialog->setStatusMessage(msg);
	logToConsole(msg);
	refreshWorkingFrameCombo();
}

void qPlaneRelations::onActiveWorkingFrameChanged(const QString& name)
{
	if (!m_dialog)
	{
		return;
	}

	// "(None)" -- no root needs to exist for this; if one does, clear its stored selection so a
	// later reload doesn't resurrect a stale active frame.
	if (name.isEmpty())
	{
		if (ccHObject* root = findWorkingFramesRoot())
		{
			root->removeMetaData(kMetaActiveWorkingFrameName);
		}
		m_dialog->setStatusMessage(tr("Active frame: none (project coordinates)."));
		return;
	}

	ccHObject* root = findOrCreateWorkingFramesRoot();
	if (!root)
	{
		return;
	}
	root->setMetaData(kMetaActiveWorkingFrameName, name);
	m_dialog->setStatusMessage(tr("Active frame: '%1'.").arg(name));
}

void qPlaneRelations::onDialogClosingWhileActive()
{
	if (m_interactiveModeActive)
	{
		stopInteractiveMode();
	}
	// R9e: restore cloud visibility even if the checkbox was left checked with the
	// interactive mode not (or no longer) active -- closing the dialog is also a
	// "mode end" per the R9e acceptance criteria.
	restoreObstructingClouds();
	// R9g: "Hide planes" is independent of the interactive mode (see onHidePlanesToggled()),
	// but closing the dialog entirely is still one of its two documented restore triggers.
	restorePlanarCandidates();
	if (m_dialog)
	{
		m_dialog->setHidePointCloudsChecked(false);
		m_dialog->setHidePlanesChecked(false);
	}
	// R11a Punkt 3: the undo stack is scoped to one dialog session, same lifecycle as the
	// Hide-checkboxes' remembered state above -- cleared on every dialog close.
	m_undoStack.clear();
	// R11h: the redo stack shares the same session-scoped lifecycle.
	m_redoStack.clear();
	updateUndoButtonState();
}

void qPlaneRelations::onInteractiveMouseMoved(int x, int y, Qt::MouseButtons buttons)
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	if (buttons != Qt::NoButton)
	{
		// Dragging (camera rotation/pan/zoom) -- no rubber-band/ring update; the window's own
		// click-vs-drag discrimination independently ensures a drag never reaches
		// onItemPicked() either (see the class-level R9 doc comment in the header).
		if (m_gesture == InteractiveGesture::MarkHole)
		{
			showHoleRingPreview(false);
		}
		return;
	}

	// R16: Mark Hole's cursor-ring preview -- separate branch, no anchor state involved (unlike
	// Pick & Trim/Close Corner's updateOverlay(), which only ever runs once an anchor is set).
	if (m_gesture == InteractiveGesture::MarkHole)
	{
		updateHoleRingPreview(x, y);
		return;
	}

	if (m_hasAnchor)
	{
		updateOverlay(x, y);
	}
}

void qPlaneRelations::onInteractiveWindowAboutToClose(ccGLWindowInterface* window)
{
	if (m_interactiveModeActive && window == m_interactiveWindow)
	{
		// The window is going away -- its own-DB overlay children go with it; just drop our
		// references instead of touching a (soon to be) dead window.
		m_interactiveWindow = nullptr;
		stopInteractiveMode();
	}
}

void qPlaneRelations::onItemPicked(const ccPickingListener::PickedItem& pickedItem)
{
	if (!m_interactiveModeActive)
	{
		return;
	}

	// R11b: Close Corner's three-click gesture is different enough (anchor LIST rather
	// than a single anchor, no forced-edge/trim resolve at click 2) that it gets its own
	// handler rather than threading a third branch through every guard clause below (V29:
	// minimally invasive for the existing, already-validated two-click modes).
	if (m_gesture == InteractiveGesture::CloseCorner)
	{
		handleCloseCornerPick(pickedItem);
		return;
	}
	// R16: Mark Hole's one-click gesture -- same "own handler, no anchor state" reasoning as
	// Close Corner above, just simpler (resolves on the very first pick).
	if (m_gesture == InteractiveGesture::MarkHole)
	{
		handleMarkHolePick(pickedItem);
		return;
	}
	// S2: Define Frame -- own handler (floor/wall anchor list with resolved PlanarSurface, plus
	// an optional third origin-picking stage), same "different enough" reasoning as Close Corner.
	if (m_gesture == InteractiveGesture::DefineFrame)
	{
		handleDefineFramePick(pickedItem);
		return;
	}

	ccHObject* entity = pickedItem.entity;
	const CCVector3& p3D = pickedItem.P3D;
	// R10d/V19: a hit on a facet's own polygon mesh (own child, not the facet itself) is
	// promoted to its facet ancestor here, once, before any of the validity checks below --
	// the 3D pick point (p3D, kept as the original hit position) is unaffected.
	if (entity && !(entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET)))
	{
		if (ccHObject* facetAncestor = resolveFacetAncestor(entity))
		{
			entity = facetAncestor;
		}
	}
	const bool validPlanar = entity && (entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET));
	// R9e/V4: a point-cloud hit reaches onItemPicked() like any other pick (never silently
	// dropped) -- give it a specific hint (B1 finding) instead of the generic "missed"
	// wording used for an empty-space click.
	const bool hitPointCloud = entity && entity->isKindOf(CC_TYPES::POINT_CLOUD);
	// R12a: this point on only ever reached for Pick & Trim now (Close Corner diverted above,
	// Pick Pair removed) -- no more per-gesture prefix/message branching needed.
	const QString modePrefix = tr("Pick & Trim");

	if (!m_hasAnchor)
	{
		if (!validPlanar)
		{
			if (m_dialog)
			{
				m_dialog->setStatusMessage(hitPointCloud
				    ? tr("%1: hit a point cloud -- pick a planar surface, or hide point clouds.").arg(modePrefix)
				    : tr("%1: click missed a plane -- try again.").arg(modePrefix));
			}
			return;
		}

		// The anchor's pick point IS the keep point for the target surface (m_anchorPoint3D,
		// set by setAnchor() below) -- no separate storage needed.
		setAnchor(entity, p3D);
		showOverlay(true);
		updateOverlay(pickedItem.clickPoint.x(), pickedItem.clickPoint.y());
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Pick & Trim: keep side of '%1' set -- click the cutting surface.").arg(entity->getName()));
		}
		return;
	}

	// R11f/V32/B20: defensive guard, BEFORE any m_anchorEntity dereference below -- see
	// isEntityAlive()'s doc comment for why a raw anchor pointer can (in principle, if
	// something outside this class's own removal paths deletes it) go stale between clicks.
	if (!isEntityAlive(m_anchorEntity))
	{
		{
			const QString msg = tr("%1: the anchor surface is no longer valid -- gesture cancelled.").arg(modePrefix);
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		cancelCurrentGesture();
		return;
	}

	// An anchor is already set -- this is (an attempt at) click 2.
	if (!validPlanar)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(hitPointCloud
			    ? tr("%1: hit a point cloud -- anchor on '%2' kept, pick a planar surface or hide point clouds.").arg(modePrefix, m_anchorEntity->getName())
			    : tr("%1: click missed -- anchor on '%2' kept, pick the second plane.").arg(modePrefix, m_anchorEntity->getName()));
		}
		return;
	}
	if (entity == m_anchorEntity)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("%1: same plane clicked again -- anchor kept, pick a different plane.").arg(modePrefix));
		}
		return;
	}

	// A real, different plane: brief highlight, then resolve the gesture and always tear it
	// down afterwards -- the mode stays active for the next pair.
	setPlanarHighlight(entity, ccColor::Rgb(0, 200, 255)); // Farbe B

	const bool trimBoth = m_dialog && m_dialog->trimBothSides();
	const unsigned anchorUid = m_anchorEntity ? m_anchorEntity->getUniqueID() : 0;
	const unsigned cutterUid = entity ? entity->getUniqueID() : 0;
	clearPlanarHighlight(entity);
	cancelCurrentGesture();
	performTrim(anchorUid, m_anchorPoint3D, cutterUid, p3D, trimBoth);
}

void qPlaneRelations::handleCloseCornerPick(const ccPickingListener::PickedItem& pickedItem)
{
	ccHObject* entity = pickedItem.entity;
	const CCVector3& p3D = pickedItem.P3D;
	// Same facet-ancestor promotion as the two-click modes (R10d/V19).
	if (entity && !(entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET)))
	{
		if (ccHObject* facetAncestor = resolveFacetAncestor(entity))
		{
			entity = facetAncestor;
		}
	}
	const bool validPlanar = entity && (entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET));
	const bool hitPointCloud = entity && entity->isKindOf(CC_TYPES::POINT_CLOUD);

	if (!validPlanar)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(hitPointCloud
			    ? tr("Close Corner: hit a point cloud -- pick a planar surface, or hide point clouds.")
			    : tr("Close Corner: click missed a plane -- try again."));
		}
		return;
	}

	// R11b Umsetzungspunkt 2: double-pick of the same entity doesn't count as a click.
	for (const CornerAnchor& anchor : m_cornerAnchors)
	{
		if (anchor.entityUid == entity->getUniqueID())
		{
			if (m_dialog)
			{
				m_dialog->setStatusMessage(tr("Close Corner: '%1' already picked -- click a different surface.").arg(entity->getName()));
			}
			return;
		}
	}

	// A genuinely new surface: highlight it (a corner-specific color, distinct from Pick
	// Pair's/Pick & Trim's Farbe A/B) and record it -- every previously picked surface's
	// highlight (set on an earlier call) is left untouched, so all so-far-clicked surfaces
	// stay visibly marked (R11b spec requirement).
	setPlanarHighlight(entity, ccColor::Rgb(120, 255, 120));
	CornerAnchor anchor;
	anchor.entityUid = entity->getUniqueID();
	anchor.point3D = p3D;
	m_cornerAnchors.push_back(anchor);

	// R11b/V29: the rubber band always tracks the MOST RECENT anchor -- reuses the existing
	// single-anchor overlay machinery (m_anchorPoint3D/m_hasAnchor) as-is, since it already
	// only ever draws relative to one 3D point (see showOverlay()/updateOverlay()).
	m_anchorPoint3D = p3D;
	m_hasAnchor = true;
	updateUndoButtonState();

	if (m_cornerAnchors.size() < 3)
	{
		showOverlay(true); // no-op if already shown (showOverlay() is idempotent, see its own body)
		updateOverlay(pickedItem.clickPoint.x(), pickedItem.clickPoint.y());
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Close Corner: %1/3 surfaces picked -- click the next one.").arg(m_cornerAnchors.size()));
		}
		return;
	}

	// Third click: resolve immediately, no intermediate dialog (R11b Umsetzungspunkt 3).
	const CornerAnchor first = m_cornerAnchors[0];
	const CornerAnchor second = m_cornerAnchors[1];
	const CornerAnchor third = m_cornerAnchors[2];
	traceB27(QStringLiteral("CloseCorner/Click3: entry firstUid=%1 secondUid=%2 thirdUid=%3")
	             .arg(first.entityUid)
	             .arg(second.entityUid)
	             .arg(third.entityUid));
	// R11f/V32/B20: same defensive guard as the two-click modes -- `first`/`second` were
	// picked at earlier clicks (`third` is the just-picked entity, always valid, see
	// isEntityAlive()'s doc comment).
	ccHObject* firstEntity = m_app && first.entityUid != 0 ? m_app->dbRootObject()->find(first.entityUid) : nullptr;
	ccHObject* secondEntity = m_app && second.entityUid != 0 ? m_app->dbRootObject()->find(second.entityUid) : nullptr;
	if (!isEntityAlive(firstEntity) || !isEntityAlive(secondEntity))
	{
		{
			const QString msg = tr("Close Corner: an earlier-picked surface is no longer valid -- gesture cancelled.");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		cancelCurrentGesture();
		return;
	}
	traceB27(QStringLiteral("CloseCorner/Click3: afterAliveGuards firstUid=%1 secondUid=%2 thirdUid=%3")
	             .arg(first.entityUid)
	             .arg(second.entityUid)
	             .arg(third.entityUid));
	traceB27(QStringLiteral("CloseCorner/Click3: entityKinds firstTrimFacet=%1 secondTrimFacet=%2 thirdTrimFacet=%3")
	             .arg(isTrimFacetEntity(firstEntity) ? QStringLiteral("yes") : QStringLiteral("no"))
	             .arg(isTrimFacetEntity(secondEntity) ? QStringLiteral("yes") : QStringLiteral("no"))
	             .arg(isTrimFacetEntity(entity) ? QStringLiteral("yes") : QStringLiteral("no")));
	const bool trimAll = m_dialog && m_dialog->trimAllSurfaces();
	cancelCurrentGesture();
	performCloseCorner(first.entityUid, first.point3D,
	                   second.entityUid, second.point3D,
	                   third.entityUid, third.point3D, trimAll);
}

// --- R16 (Bohrungsmarker): "Mark Hole" (one-click gesture) --------------------------------

void qPlaneRelations::showHoleRingPreview(bool visible)
{
	if (visible)
	{
		if (!m_interactiveWindow || m_holeRingPreview)
		{
			return;
		}

		// Same 2D-mode screen-space overlay technique as m_anchorMarker (a closed polyline of
		// centered-GL-coordinate vertices) -- but the vertex COUNT here is fixed at
		// kHoleRingSegmentCount (a ring, not a 4-point square), and its radius is recomputed
		// every updateHoleRingPreview() call from the dialog's live "Hole diameter" value.
		constexpr unsigned kHoleRingSegmentCount = 32;
		m_holeRingVertices = new ccPointCloud();
		m_holeRingVertices->reserve(kHoleRingSegmentCount);
		for (unsigned i = 0; i < kHoleRingSegmentCount; ++i)
		{
			m_holeRingVertices->addPoint(CCVector3(0, 0, 0));
		}
		m_holeRingVertices->setEnabled(false);

		m_holeRingPreview = new ccPolyline(m_holeRingVertices);
		m_holeRingPreview->addChild(m_holeRingVertices);
		m_holeRingPreview->reserve(kHoleRingSegmentCount);
		m_holeRingPreview->addPointIndex(0, kHoleRingSegmentCount);
		m_holeRingPreview->setClosed(true);
		m_holeRingPreview->set2DMode(true);
		m_holeRingPreview->setForeground(true);
		m_holeRingPreview->setWidth(2);
		m_holeRingPreview->setTempColor(ccColor::Rgb(255, 150, 0));
		m_holeRingPreview->setVisible(false); // hidden until the first successful hover hit
		m_interactiveWindow->addToOwnDB(m_holeRingPreview);
	}
	else
	{
		if (m_interactiveWindow && m_holeRingPreview)
		{
			m_interactiveWindow->removeFromOwnDB(m_holeRingPreview);
			delete m_holeRingPreview; // also deletes the child vertices cloud (default addChild flags)
		}
		m_holeRingPreview = nullptr;
		m_holeRingVertices = nullptr;
		if (m_interactiveWindow)
		{
			m_interactiveWindow->redraw(true, false);
		}
	}
}

void qPlaneRelations::updateHoleRingPreview(int cursorX, int cursorY)
{
	if (!m_interactiveWindow || !m_app || !m_dialog)
	{
		return;
	}

	// AGENTS.md Hover-Vorschau-Fakten (T4b): this is the FIRST hover path in Reiter 2, and this
	// handler picks (ray/plane intersections below) on every call it doesn't throttle away --
	// the Zeit-Gate is built in from the start, not retrofitted after a reported lag.
	constexpr qint64 kHoleRingPreviewMinIntervalMs = 30; // same kSeedPreviewMinIntervalMs precedent
	if (m_holeRingPreviewThrottle.isValid() && m_holeRingPreviewThrottle.elapsed() < kHoleRingPreviewMinIntervalMs)
	{
		return; // drop this event; a subsequent (or the final) mouseMoved event will supersede it
	}
	m_holeRingPreviewThrottle.start();

	// R16/P10 "billigerer Weg": rather than a full ccPickingHub triangle pick per hover event
	// (async round-trip, designed for genuine clicks) or a `pointPicking()` octree query (meant
	// for raw point clouds, not planar facets), this reprojects the cursor as a camera ray and
	// intersects it directly against the CURRENTLY SELECTED planar entities' own planes (same
	// qBroom precedent AGENTS.md references: "Ebenen-Intersection statt Cloud-Pick"). Selected
	// entities are typically a handful of facets/planes -- cheap even every 30 ms, no octree
	// build/traversal needed at all.
	ccGLCameraParameters camera;
	m_interactiveWindow->getGLCameraParameters(camera);
	const QPointF cornerPos = m_interactiveWindow->toCornerGLCoordinates(cursorX, cursorY);
	CCVector3d rayNear;
	CCVector3d rayFar;
	if (!camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 0.0), rayNear)
	    || !camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 1.0), rayFar))
	{
		showHoleRingPreview(false);
		return;
	}
	const CCVector3d rayDirection = rayFar - rayNear;

	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());

	// Nearest valid hit (smallest ray parameter t >= 0, i.e. closest to the camera) across every
	// candidate surface -- mirrors "whichever facet is actually under the cursor" even when
	// several selected facets overlap in screen space.
	bool haveHit = false;
	CCVector3d bestHit(0, 0, 0);
	CCVector3d bestNormal(0, 0, 1);
	double bestT = std::numeric_limits<double>::max();
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		CCVector3d hit;
		if (!RelationEngine::intersectRayWithPlane(rayNear, rayDirection, item.surface.normal, item.surface.d, hit))
		{
			continue;
		}
		// Only in front of the camera (t in [0,1] would be between near/far clip planes, but any
		// t > 0 along this direction is "in front of" rayNear -- consistent with how the qBroom
		// precedent uses the same near/far unproject pair as two points ON the ray, not a
		// normalized [0,1] depth range).
		const double t = rayDirection.norm() > 1e-12 ? (hit - rayNear).norm() / rayDirection.norm() : -1.0;
		if (t < 0.0)
		{
			continue;
		}
		if (!RelationEngine::isPointInsideConvexPolygon(hit, item.surface.boundary, m_dialog->relationParams().proximityGate))
		{
			continue; // cursor ray crosses this plane, but outside the facet's own boundary
		}
		if (t < bestT)
		{
			bestT = t;
			bestHit = hit;
			bestNormal = item.surface.normal;
			haveHit = true;
		}
	}

	if (!haveHit)
	{
		showHoleRingPreview(false);
		return;
	}

	showHoleRingPreview(true); // no-op if already shown (idempotent, mirrors showOverlay())
	if (!m_holeRingPreview)
	{
		return;
	}

	// Build the ring's 3D circle (in the hovered facet's plane) then project every vertex to the
	// same centered-screen-coordinate frame updateOverlay() uses for the rubber band/anchor
	// marker, so all this mode's overlays share one visual convention.
	const double diameterMeters = m_dialog->holeDiameterMeters();
	const std::vector<CCVector3d> circle3D = buildCirclePolygon(bestHit, bestNormal, diameterMeters);
	const unsigned vertexCount = std::min(static_cast<unsigned>(circle3D.size()), m_holeRingVertices->size());
	for (unsigned i = 0; i < vertexCount; ++i)
	{
		CCVector3d projected2D;
		camera.project(circle3D[i], projected2D);
		const CCVector3 centered(static_cast<PointCoordinateType>(projected2D.x - camera.viewport[2] / 2),
		                         static_cast<PointCoordinateType>(projected2D.y - camera.viewport[3] / 2),
		                         0);
		*const_cast<CCVector3*>(m_holeRingVertices->getPointPersistentPtr(i)) = centered;
	}
	m_holeRingPreview->setVisible(true);
	m_interactiveWindow->redraw(true, false);
}

std::vector<CCVector3d> qPlaneRelations::buildCirclePolygon(const CCVector3d& center, const CCVector3d& normal,
                                                            double diameterMeters, int segmentCount)
{
	std::vector<CCVector3d> polygon;
	if (segmentCount < 3 || diameterMeters <= 0.0)
	{
		return polygon;
	}

	const double normalLength = normal.norm();
	if (normalLength < 1e-12)
	{
		return polygon;
	}
	const CCVector3d unitNormal = normal * (1.0 / normalLength);

	// Any vector not parallel to unitNormal, then Gram-Schmidt it into the plane -- same
	// "build an in-plane frame from a normal" approach RelationEngine.cpp's buildPlaneFrame()
	// uses internally (kept local here since that helper is in an anonymous namespace).
	CCVector3d arbitrary(1, 0, 0);
	if (std::abs(unitNormal.dot(arbitrary)) > 0.9)
	{
		arbitrary = CCVector3d(0, 1, 0);
	}
	CCVector3d u = arbitrary - unitNormal * unitNormal.dot(arbitrary);
	u.normalize();
	const CCVector3d v = unitNormal.cross(u);

	const double radius = diameterMeters / 2.0;
	polygon.reserve(static_cast<size_t>(segmentCount));
	for (int i = 0; i < segmentCount; ++i)
	{
		const double angle = 2.0 * 3.14159265358979323846 * static_cast<double>(i) / static_cast<double>(segmentCount);
		polygon.push_back(center + u * (radius * std::cos(angle)) + v * (radius * std::sin(angle)));
	}
	return polygon;
}

ccHObject* qPlaneRelations::findOrCreateHolesRoot(ccHObject* parent)
{
	if (!parent)
	{
		return nullptr;
	}

	for (unsigned i = 0; i < parent->getChildrenNumber(); ++i)
	{
		ccHObject* child = parent->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QString(kCollectionTypeHolesRoot))
		{
			return child;
		}
	}

	ccHObject* holesRoot = makeResultsGroup(kHolesRootName);
	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaCollectionType] = QString(kCollectionTypeHolesRoot);
	holesRoot->setMetaData(metadata, true);
	// Same "already-parented, then addToDB()" pattern as attachResultsRoot()'s other callers.
	attachResultsRoot(holesRoot, parent);
	return holesRoot;
}

int qPlaneRelations::nextHoleNumber(ccHObject* holesRoot) const
{
	// R16: 1-based, scoped to this Holes root -- simply the current child count + 1 (children
	// are never renumbered/reordered elsewhere in this class, same convention as every other
	// auto-named entity here). Deleting a hole (if a future task adds that) would leave a gap
	// rather than collide -- acceptable, matches how e.g. seed IDs are handled elsewhere
	// (T6: "keine Re-Nummerierung").
	return holesRoot ? static_cast<int>(holesRoot->getChildrenNumber()) + 1 : 1;
}

ccHObject* qPlaneRelations::createHoleEntity(ccHObject* sourceFacet, const CCVector3d& centerOnPlane,
                                             const CCVector3d& facetNormal, double diameterMeters,
                                             const CCVector3d& viewerPosition)
{
	if (!m_app || !sourceFacet)
	{
		return nullptr;
	}

	ccHObject* commonParent = findCommonAncestor({ sourceFacet });
	ccHObject* resultsRoot = findExistingResultsRoot(commonParent);
	if (!resultsRoot)
	{
		resultsRoot = makeResultsGroup("Plane Relations");
		QVariantMap rootMetadata;
		rootMetadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
		rootMetadata[kMetaCollectionType] = QStringLiteral("RelationResults");
		rootMetadata[kMetaSourcePlugin] = QStringLiteral("qPlaneRelations");
		resultsRoot->setMetaData(rootMetadata, true);
		attachResultsRoot(resultsRoot, commonParent);
		m_resultsRoot = resultsRoot;
	}

	ccHObject* holesRoot = findOrCreateHolesRoot(resultsRoot);
	if (!holesRoot)
	{
		return nullptr;
	}

	// R16 Umsetzungspunkt 3c: the circle polyline (facet plane, at the click point).
	const std::vector<CCVector3d> circle3D = buildCirclePolygon(centerOnPlane, facetNormal, diameterMeters);
	if (circle3D.size() < 3)
	{
		return nullptr; // degenerate (shouldn't happen -- diameter/segment count are both fixed)
	}

	// R16: the normal used for the 20 mm marker line is oriented toward the viewer's position AT
	// THE MOMENT OF THE CLICK (P10 spec) -- computed once here, reused for both the line geometry
	// and the metadata below, so the two can never disagree.
	const CCVector3d orientedNormal = RelationEngine::orientNormalTowardViewer(facetNormal, centerOnPlane, viewerPosition);

	const int holeNumber = nextHoleNumber(holesRoot);
	const QString holeGroupName = QString("Hole %1").arg(holeNumber, 2, 10, QChar('0'));
	ccHObject* holeGroup = makeResultsGroup(holeGroupName);

	// --- (a) circle polyline ---------------------------------------------------------------
	ccPointCloud* circleVertices = new ccPointCloud();
	if (!circleVertices->reserve(static_cast<unsigned>(circle3D.size())))
	{
		delete circleVertices;
		delete holeGroup;
		return nullptr;
	}
	for (const CCVector3d& p : circle3D)
	{
		circleVertices->addPoint(toCCVector3(p));
	}
	ccPolyline* circlePolyline = new ccPolyline(circleVertices);
	circlePolyline->addChild(circleVertices);
	circlePolyline->reserve(static_cast<unsigned>(circle3D.size()));
	circlePolyline->addPointIndex(0, static_cast<unsigned>(circle3D.size()));
	circlePolyline->setClosed(true);
	circlePolyline->setName(holeGroupName + QStringLiteral(" Circle"));
	circlePolyline->setColor(kCornerColor); // magenta, consistent with other plugin-drawn markers
	circlePolyline->showColors(true);
	circlePolyline->setWidth(2);
	holeGroup->addChild(circlePolyline);

	// --- (b) center point --------------------------------------------------------------------
	ccPointCloud* centerCloud = new ccPointCloud();
	centerCloud->reserve(1);
	centerCloud->addPoint(toCCVector3(centerOnPlane));
	centerCloud->setName(holeGroupName + QStringLiteral(" Center"));
	centerCloud->setPointSize(kCornerPointSize);
	centerCloud->setColor(kCornerColor);
	centerCloud->showColors(true);
	centerCloud->setVisible(true);
	centerCloud->lockVisibility(false);
	holeGroup->addChild(centerCloud);

	// --- (c) 20 mm normal-direction line, toward the viewer -----------------------------------
	const double lineLength = DxfUnits::holeNormalLineLengthMeters();
	const CCVector3d lineEnd = centerOnPlane + orientedNormal * lineLength;
	ccPointCloud* lineVertices = new ccPointCloud();
	lineVertices->reserve(2);
	lineVertices->addPoint(toCCVector3(centerOnPlane));
	lineVertices->addPoint(toCCVector3(lineEnd));
	ccPolyline* normalLine = new ccPolyline(lineVertices);
	normalLine->addChild(lineVertices);
	normalLine->reserve(2);
	normalLine->addPointIndex(0, 2);
	normalLine->setClosed(false);
	normalLine->setName(holeGroupName + QStringLiteral(" Normal"));
	normalLine->setColor(kCornerColor);
	normalLine->showColors(true);
	normalLine->setWidth(2);
	holeGroup->addChild(normalLine);

	// --- metadata (R16: X0-Schnittstellen-Dokument reads these keys) -------------------------
	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = QStringLiteral("Hole");
	metadata[kMetaHoleSourceFacetUniqueId] = sourceFacet->getUniqueID();
	metadata[kMetaHoleSourceFacetName] = sourceFacet->getName();
	metadata[kMetaHoleCenterX] = centerOnPlane.x;
	metadata[kMetaHoleCenterY] = centerOnPlane.y;
	metadata[kMetaHoleCenterZ] = centerOnPlane.z;
	metadata[kMetaHoleDiameter] = diameterMeters;
	metadata[kMetaHoleNormalX] = orientedNormal.x;
	metadata[kMetaHoleNormalY] = orientedNormal.y;
	metadata[kMetaHoleNormalZ] = orientedNormal.z;
	holeGroup->setMetaData(metadata, true);

	// R17: inserted collapsed under the Holes root (autoExpand=false), same convention as a
	// trimmed facet's contour/mesh children.
	attachResultsRoot(holeGroup, holesRoot, false);

	return holeGroup;
}

void qPlaneRelations::handleMarkHolePick(const ccPickingListener::PickedItem& pickedItem)
{
	ccHObject* entity = pickedItem.entity;
	const CCVector3& p3D = pickedItem.P3D;
	traceB27(QStringLiteral("MarkHole/Click: entry pickedEntity=%1 clickPoint=(%2,%3)")
	             .arg(entity ? entity->getName() : QStringLiteral("<null>"))
	             .arg(pickedItem.clickPoint.x())
	             .arg(pickedItem.clickPoint.y()));
	// Same facet-ancestor promotion as the other two gestures (R10d/V19).
	if (entity && !(entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET)))
	{
		if (ccHObject* facetAncestor = resolveFacetAncestor(entity))
		{
			entity = facetAncestor;
		}
	}
	bool validPlanar = entity && (entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET));
	const bool hitPointCloud = entity && entity->isKindOf(CC_TYPES::POINT_CLOUD);

	// B35: pickedItem.entity comes from ccPickingHub's TRIANGLE pick -- a ccFacet built without
	// CGAL (Delaunay2dMesh::Available()==false, this build's CMakeCache: CCCORELIB_USE_CGAL=OFF,
	// see ensureFacetPolygonMesh()'s doc comment) has NO polygon mesh at all unless it was created
	// or restored by THIS class's own Pick & Trim/Close Corner/undo paths -- a facet from any other
	// source (loaded project, another plugin, or simply never trimmed yet) is visually present but
	// has nothing for a triangle pick to hit, so `entity` silently comes back null/wrong here even
	// though the user's cursor is squarely on the facet's visible surface. Fallback: re-resolve the
	// SAME click via ray/plane intersection against the CURRENT selection's planar entities --
	// identical candidate source and math as updateHoleRingPreview() (never a snapshot frozen at
	// dialog-open time, P16 Anforderung 2), so if the ring preview showed a ring here a moment ago,
	// the click resolves the same facet.
	PlanarSurface surface;
	CCVector3d centerOnPlane(p3D.x, p3D.y, p3D.z);
	bool haveSurface = false;
	if (validPlanar && PlanarEntityAdapter::fromEntity(entity, surface))
	{
		haveSurface = true;
		traceB27(QStringLiteral("MarkHole/Click: resolved via PickingHub triangle-pick entity='%1'").arg(entity->getName()));
	}
	else if (m_interactiveWindow && m_app)
	{
		traceB27(QStringLiteral("MarkHole/Click: PickingHub pick unusable (validPlanar=%1) -- falling back to ray/plane intersection")
		             .arg(validPlanar ? "yes" : "no"));
		ccGLCameraParameters camera;
		m_interactiveWindow->getGLCameraParameters(camera);
		const QPointF cornerPos = m_interactiveWindow->toCornerGLCoordinates(pickedItem.clickPoint.x(), pickedItem.clickPoint.y());
		CCVector3d rayNear;
		CCVector3d rayFar;
		if (camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 0.0), rayNear)
		    && camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 1.0), rayFar))
		{
			const CCVector3d rayDirection = rayFar - rayNear;
			const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
			    PlanarEntityAdapter::collect(m_app->getSelectedEntities());
			traceB27(QStringLiteral("MarkHole/Click: fallback candidate count=%1").arg(collected.size()));

			bool haveHit = false;
			double bestT = std::numeric_limits<double>::max();
			ccHObject* bestEntity = nullptr;
			PlanarSurface bestSurface;
			CCVector3d bestHit(0, 0, 0);
			for (const PlanarEntityAdapter::CollectedEntity& item : collected)
			{
				CCVector3d hit;
				if (!RelationEngine::intersectRayWithPlane(rayNear, rayDirection, item.surface.normal, item.surface.d, hit))
				{
					continue;
				}
				const double t = rayDirection.norm() > 1e-12 ? (hit - rayNear).norm() / rayDirection.norm() : -1.0;
				if (t < 0.0)
				{
					continue;
				}
				if (!RelationEngine::isPointInsideConvexPolygon(hit, item.surface.boundary, m_dialog ? m_dialog->relationParams().proximityGate : 0.0))
				{
					continue;
				}
				if (t < bestT)
				{
					bestT = t;
					bestHit = hit;
					bestEntity = item.entity;
					bestSurface = item.surface;
					haveHit = true;
				}
			}

			if (haveHit)
			{
				entity = bestEntity;
				surface = bestSurface;
				centerOnPlane = bestHit;
				validPlanar = true;
				haveSurface = true;
				traceB27(QStringLiteral("MarkHole/Click: fallback resolved entity='%1'").arg(entity->getName()));
			}
			else
			{
				traceB27(QStringLiteral("MarkHole/Click: fallback found no candidate under cursor (collected=%1)").arg(collected.size()));
			}
		}
	}

	if (!haveSurface)
	{
		QString msg;
		if (hitPointCloud)
		{
			msg = tr("Mark Hole: hit a point cloud -- pick a planar surface, or hide point clouds.");
		}
		else
		{
			const std::vector<PlanarEntityAdapter::CollectedEntity> selectedPlanar =
			    m_app ? PlanarEntityAdapter::collect(m_app->getSelectedEntities()) : std::vector<PlanarEntityAdapter::CollectedEntity>();
			// B35: distinguish "nothing is even selectable" from "cursor missed the facet" -- a
			// silent identical message for both left users unable to tell why nothing happened.
			msg = selectedPlanar.empty()
			    ? tr("Mark Hole: no planar entities selected -- select facet(s)/plane(s) before clicking.")
			    : tr("Mark Hole: no planar entity under cursor -- click on a selected facet's surface.");
		}
		traceB27(QStringLiteral("MarkHole/Click: exit no-op message=\"%1\"").arg(msg));
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		return;
	}

	// R16: project the click point into the facet's own plane (ray/plane intersection, "R16-
	// Muster") rather than trusting pickedItem.P3D as already-in-plane -- P3D is the actual 3D
	// hit on the mesh triangle, which DOES already lie in the facet's plane by construction, but
	// re-deriving it via the same intersectRayWithPlane() the hover preview uses keeps both code
	// paths' center point mathematically identical (no risk of the placed marker's center
	// silently differing by floating-point noise from what the ring preview last showed). Skipped
	// when centerOnPlane already came from the ray/plane fallback above (already exact).
	if (m_interactiveWindow && entity == pickedItem.entity)
	{
		ccGLCameraParameters camera;
		m_interactiveWindow->getGLCameraParameters(camera);
		const QPointF cornerPos = m_interactiveWindow->toCornerGLCoordinates(pickedItem.clickPoint.x(), pickedItem.clickPoint.y());
		CCVector3d rayNear;
		CCVector3d rayFar;
		if (camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 0.0), rayNear)
		    && camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 1.0), rayFar))
		{
			CCVector3d reprojectedHit;
			if (RelationEngine::intersectRayWithPlane(rayNear, rayFar - rayNear, surface.normal, surface.d, reprojectedHit))
			{
				centerOnPlane = reprojectedHit;
			}
		}
	}

	const double diameterMeters = m_dialog ? m_dialog->holeDiameterMeters() : DxfUnits::millimetersToMeters(100.0);
	// R16 spec: normal oriented toward the viewport/camera AT THE MOMENT OF THE CLICK -- the
	// camera center of the window that just delivered this pick.
	const CCVector3d viewerPosition = m_interactiveWindow
	    ? m_interactiveWindow->getViewportParameters().getCameraCenter()
	    : CCVector3d(0, 0, 0);

	ccHObject* holeGroup = createHoleEntity(entity, centerOnPlane, surface.normal, diameterMeters, viewerPosition);
	if (!holeGroup)
	{
		const QString msg = tr("Mark Hole: failed to create the hole marker for '%1'.").arg(entity->getName());
		traceB27(QStringLiteral("MarkHole/Click: exit createHoleEntity failed entity='%1'").arg(entity->getName()));
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		return;
	}

	refreshResultsView();

	const QString msg = tr("Mark Hole: '%1' placed on '%2'.").arg(holeGroup->getName(), entity->getName());
	traceB27(QStringLiteral("MarkHole/Click: exit success holeGroup='%1' sourceEntity='%2'").arg(holeGroup->getName(), entity->getName()));
	if (m_dialog)
	{
		m_dialog->setStatusMessage(msg);
	}
	logToConsole(msg);
	// R16 spec: one click places a hole, the mode stays active for the next one (no automatic
	// exit) -- consistent with Pick & Trim/Close Corner, which also stay active after resolving.
}

// --- S2 (Arbeitskoordinatensystem): "Define frame" (two- or three-click gesture) ---------

void qPlaneRelations::handleDefineFramePick(const ccPickingListener::PickedItem& pickedItem)
{
	ccHObject* entity = pickedItem.entity;

	// --- Stage 3: awaiting the origin click (any click, projected onto the floor plane) -------
	if (m_frameAwaitingOrigin)
	{
		if (m_frameAnchors.size() < 2)
		{
			// Defensive -- m_frameAwaitingOrigin is only ever set once both anchors exist.
			cancelCurrentGesture();
			return;
		}

		const PlanarSurface floorSurface = m_frameAnchors[0].surface; // copy -- cancelCurrentGesture() below clears m_frameAnchors
		CCVector3d originPoint;
		bool haveOrigin = false;
		if (m_interactiveWindow)
		{
			ccGLCameraParameters camera;
			m_interactiveWindow->getGLCameraParameters(camera);
			const QPointF cornerPos = m_interactiveWindow->toCornerGLCoordinates(pickedItem.clickPoint.x(), pickedItem.clickPoint.y());
			CCVector3d rayNear;
			CCVector3d rayFar;
			if (camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 0.0), rayNear)
			    && camera.unproject(CCVector3d(cornerPos.x(), cornerPos.y(), 1.0), rayFar))
			{
				// R16-Muster: ray/plane intersection against the FLOOR's plane -- the origin click
				// need not land on the floor facet's own picked triangle, just cross its plane.
				haveOrigin = RelationEngine::intersectRayWithPlane(rayNear, rayFar - rayNear, floorSurface.normal, floorSurface.d, originPoint);
			}
		}

		if (!haveOrigin)
		{
			if (m_dialog)
			{
				m_dialog->setStatusMessage(tr("Define frame: click did not cross the floor plane -- try again."));
			}
			return;
		}

		const FrameAnchor floorAnchor = m_frameAnchors[0];
		const FrameAnchor wallAnchor = m_frameAnchors[1];
		const QString name = m_pendingFrameName;
		cancelCurrentGesture();
		finalizeWorkingFrame(name, floorAnchor.surface.normal, floorAnchor.centroid, floorAnchor.entityName,
		                     wallAnchor.surface.normal, wallAnchor.entityName, &originPoint);
		return;
	}

	// Same facet-ancestor promotion as the other gestures (R10d/V19).
	if (entity && !(entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET)))
	{
		if (ccHObject* facetAncestor = resolveFacetAncestor(entity))
		{
			entity = facetAncestor;
		}
	}
	const bool validPlanar = entity && (entity->isKindOf(CC_TYPES::PLANE) || entity->isA(CC_TYPES::FACET));
	const bool hitPointCloud = entity && entity->isKindOf(CC_TYPES::POINT_CLOUD);
	const QString stageLabel = m_frameAnchors.empty() ? tr("Define frame") : tr("Define frame (wall)");

	if (!validPlanar)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(hitPointCloud
			    ? tr("%1: hit a point cloud -- pick a planar surface, or hide point clouds.").arg(stageLabel)
			    : tr("%1: click missed a plane -- try again.").arg(stageLabel));
		}
		return;
	}

	if (!m_frameAnchors.empty() && entity->getUniqueID() == m_frameAnchors[0].entityUid)
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Define frame: '%1' already picked as the floor -- click a different (wall) surface.").arg(entity->getName()));
		}
		return;
	}

	PlanarSurface surface;
	if (!PlanarEntityAdapter::fromEntity(entity, surface))
	{
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("%1: could not read a plane from '%2' -- try a different surface.").arg(stageLabel, entity->getName()));
		}
		return;
	}

	double area = 0.0;
	CCVector3d centroid;
	PlaneRegularizer::computePolygonAreaAndCentroid(surface.boundary, area, centroid);

	FrameAnchor anchor;
	anchor.entityUid = entity->getUniqueID();
	anchor.entityName = entity->getName();
	anchor.surface = surface;
	anchor.centroid = centroid;

	if (m_frameAnchors.empty())
	{
		setPlanarHighlight(entity, ccColor::Rgb(255, 200, 0)); // Farbe A, same as Pick & Trim's anchor
		m_frameAnchors.push_back(anchor);
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Define frame: floor '%1' picked -- click the wall facet.").arg(entity->getName()));
		}
		return;
	}

	// Second click (wall): degeneracy-check first (ignoring origin) -- a parallel wall must not
	// even open the naming dialog (Roadmap S2 spec: "Fehlermeldung in Statuszeile, KS wird nicht
	// angelegt"). The floor anchor is kept -- only the wall pick itself is rejected, so the user
	// can simply click a different wall without restarting the whole gesture.
	const FrameAnchor& floorAnchor = m_frameAnchors[0];
	const WorkingFrameBuildResult probe = WorkingFrame::build(floorAnchor.surface.normal, floorAnchor.centroid, surface.normal);
	if (probe.status != WorkingFrameBuildStatus::Success)
	{
		const QString msg = tr("Define frame: '%1' is parallel to the floor -- pick a different wall.").arg(entity->getName());
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		return;
	}

	setPlanarHighlight(entity, ccColor::Rgb(0, 200, 255)); // Farbe B, same as Pick & Trim's cutter
	m_frameAnchors.push_back(anchor);

	// Default name: "Frame N" -- N is however many WorkingFrame entities already exist (same
	// running-counter convention as nextHoleNumber(), no re-numbering on delete).
	int nextNumber = 1;
	if (ccHObject* root = findWorkingFramesRoot())
	{
		nextNumber = static_cast<int>(root->getChildrenNumber()) + 1;
	}
	const QString defaultName = tr("Frame %1").arg(nextNumber);

	DefineWorkingFrameDialog nameDialog(defaultName, m_dialog);
	if (nameDialog.exec() != QDialog::Accepted)
	{
		cancelCurrentGesture();
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Define frame: cancelled -- click the floor facet to start again."));
		}
		return;
	}

	const QString name = nameDialog.frameName();
	if (nameDialog.useFloorCentroidOrigin())
	{
		const FrameAnchor floorAnchorCopy = m_frameAnchors[0];
		const FrameAnchor wallAnchorCopy = m_frameAnchors[1];
		cancelCurrentGesture();
		finalizeWorkingFrame(name, floorAnchorCopy.surface.normal, floorAnchorCopy.centroid, floorAnchorCopy.entityName,
		                     wallAnchorCopy.surface.normal, wallAnchorCopy.entityName, nullptr);
		return;
	}

	// "Pick origin point" -- stay in the gesture, wait for the third click (Stage 3, above).
	m_pendingFrameName = name;
	m_frameAwaitingOrigin = true;
	if (m_dialog)
	{
		m_dialog->setStatusMessage(tr("Define frame: click a point on the floor to set the origin."));
	}
}

void qPlaneRelations::finalizeWorkingFrame(const QString& name, const CCVector3d& floorNormal, const CCVector3d& floorCentroid,
                                           const QString& floorName, const CCVector3d& wallNormal, const QString& wallName,
                                           const CCVector3d* customOrigin)
{
	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal, customOrigin);
	if (result.status != WorkingFrameBuildStatus::Success)
	{
		// Can only happen here if the origin click somehow raced a scene change between the
		// Stage-2 probe and this call -- defensive, not expected in practice.
		const QString msg = tr("Define frame: wall is parallel to the floor -- no frame created.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		stopInteractiveMode();
		return;
	}

	ccHObject* frameEntity = createWorkingFrameEntity(name, result.basis, floorName, wallName);
	if (!frameEntity)
	{
		const QString msg = tr("Define frame: failed to create the frame entity.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		stopInteractiveMode();
		return;
	}

	// The just-defined frame becomes active immediately (least astonishment).
	if (ccHObject* root = findWorkingFramesRoot())
	{
		root->setMetaData(kMetaActiveWorkingFrameName, name);
	}
	refreshWorkingFrameCombo();

	const QString msg = tr("Define frame: '%1' created (floor '%2', wall '%3') and set active.").arg(name, floorName, wallName);
	if (m_dialog)
	{
		m_dialog->setStatusMessage(msg);
	}
	logToConsole(msg);

	if (m_app)
	{
		m_app->redrawAll(false);
	}
	// S2: Define Frame is a one-shot gesture -- unlike Mark Hole, it exits automatically once a
	// frame has been created (see docs/session-handoff.md "S2 umgesetzt" for the documented
	// reasoning: defining several frames back-to-back is not a common workflow, and auto-exit
	// avoids "click 1 again" ambiguity right after a successful definition).
	stopInteractiveMode();
}

ccHObject* qPlaneRelations::createWorkingFrameEntity(const QString& name, const WorkingFrameBasis& basis,
                                                      const QString& floorName, const QString& wallName)
{
	ccHObject* root = findOrCreateWorkingFramesRoot();
	if (!root)
	{
		return nullptr;
	}

	ccHObject* frameEntity = makeResultsGroup(name);
	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaType] = QStringLiteral("WorkingFrame");
	metadata[kMetaFrameOriginX] = basis.origin.x;
	metadata[kMetaFrameOriginY] = basis.origin.y;
	metadata[kMetaFrameOriginZ] = basis.origin.z;
	metadata[kMetaFrameXAxisX] = basis.xAxis.x;
	metadata[kMetaFrameXAxisY] = basis.xAxis.y;
	metadata[kMetaFrameXAxisZ] = basis.xAxis.z;
	metadata[kMetaFrameYAxisX] = basis.yAxis.x;
	metadata[kMetaFrameYAxisY] = basis.yAxis.y;
	metadata[kMetaFrameYAxisZ] = basis.yAxis.z;
	metadata[kMetaFrameZAxisX] = basis.zAxis.x;
	metadata[kMetaFrameZAxisY] = basis.zAxis.y;
	metadata[kMetaFrameZAxisZ] = basis.zAxis.z;
	metadata[kMetaFrameSourceFloorName] = floorName;
	metadata[kMetaFrameSourceWallName] = wallName;
	frameEntity->setMetaData(metadata, true);

	// R17 convention: collapsed insertion (autoExpand=false) -- purely informational metadata
	// carrier, nothing under it the user needs to see pre-expanded.
	attachResultsRoot(frameEntity, root, false);
	return frameEntity;
}

ccHObject* qPlaneRelations::findWorkingFramesRoot() const
{
	if (!m_app || !m_app->dbRootObject())
	{
		return nullptr;
	}

	ccHObject* dbRoot = m_app->dbRootObject();
	for (unsigned i = 0; i < dbRoot->getChildrenNumber(); ++i)
	{
		ccHObject* child = dbRoot->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QString(kCollectionTypeWorkingFramesRoot))
		{
			return child;
		}
	}
	return nullptr;
}

ccHObject* qPlaneRelations::findOrCreateWorkingFramesRoot()
{
	if (ccHObject* existing = findWorkingFramesRoot())
	{
		return existing;
	}
	if (!m_app || !m_app->dbRootObject())
	{
		return nullptr;
	}

	ccHObject* root = makeResultsGroup(kWorkingFramesRootName);
	QVariantMap metadata;
	metadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
	metadata[kMetaCollectionType] = QString(kCollectionTypeWorkingFramesRoot);
	root->setMetaData(metadata, true);
	// S2: a project-wide singleton -- attached directly at the DB-tree top level (parent ==
	// m_app->dbRootObject(), see attachResultsRoot()'s own doc comment for why that's a plain
	// top-level entity rather than a child of it), NOT nested under any selection-scoped results
	// root.
	attachResultsRoot(root, m_app->dbRootObject());
	return root;
}

ccHObject* qPlaneRelations::findOrCreateEntityIdRegistryRoot()
{
	if (!m_app || !m_app->dbRootObject())
	{
		return nullptr;
	}

	ccHObject* dbRoot = m_app->dbRootObject();
	for (unsigned i = 0; i < dbRoot->getChildrenNumber(); ++i)
	{
		ccHObject* child = dbRoot->getChild(i);
		if (child && child->getMetaData(EntityIdRegistry::kMetaCollectionType).toString()
		                 == QString(EntityIdRegistry::kCollectionTypeValue))
		{
			return child;
		}
	}

	// R20: same project-wide-singleton pattern as findOrCreateWorkingFramesRoot() above, but a
	// pure metadata anchor (no children ever) -- SeededPlanePlugin has its own copy of this
	// method (same EntityIdRegistry.h constants) so whichever plugin half creates it first is
	// found by the other.
	ccHObject* root = makeResultsGroup(EntityIdRegistry::kRegistryRootName);
	QVariantMap metadata;
	metadata[EntityIdRegistry::kMetaCollectionType] = QString(EntityIdRegistry::kCollectionTypeValue);
	metadata[EntityIdRegistry::kMetaNextEntityId] = 1;
	root->setMetaData(metadata, true);
	root->setEnabled(false); // internal bookkeeping, never meant to be seen/edited by the user
	attachResultsRoot(root, dbRoot);
	return root;
}

int qPlaneRelations::allocateEntityId()
{
	ccHObject* root = findOrCreateEntityIdRegistryRoot();
	if (!root)
	{
		return 0; // no m_app/dbRoot -- should not happen in practice
	}
	const int currentNextFreeId = root->getMetaData(EntityIdRegistry::kMetaNextEntityId).toInt();
	const EntityIdRegistry::AllocationResult result = EntityIdRegistry::allocate(currentNextFreeId);
	root->setMetaData(EntityIdRegistry::kMetaNextEntityId, result.nextFreeId);
	return result.assignedId;
}

int qPlaneRelations::ensureEntityId(ccHObject* entity)
{
	if (!entity)
	{
		return 0;
	}
	if (entity->hasMetaData(EntityIdRegistry::kMetaEntityId))
	{
		const int existing = entity->getMetaData(EntityIdRegistry::kMetaEntityId).toInt();
		if (existing > 0)
		{
			return existing;
		}
	}
	const int freshId = allocateEntityId();
	entity->setMetaData(EntityIdRegistry::kMetaEntityId, freshId);
	return freshId;
}

void qPlaneRelations::refreshWorkingFrameCombo()
{
	if (!m_dialog)
	{
		return;
	}

	QStringList names;
	QString activeName;
	if (ccHObject* root = findWorkingFramesRoot())
	{
		for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
		{
			ccHObject* child = root->getChild(i);
			if (child && child->getMetaData(kMetaType).toString() == QStringLiteral("WorkingFrame"))
			{
				names.push_back(child->getName());
			}
		}
		activeName = root->getMetaData(kMetaActiveWorkingFrameName).toString();
		// Robust to the stored active name no longer matching any current child (deleted by other
		// means, stale metadata, or a project loaded from an older schema) -- falls back to
		// "(None)" rather than showing a selection that doesn't resolve to anything.
		if (!activeName.isEmpty() && !names.contains(activeName))
		{
			activeName.clear();
		}
	}
	m_dialog->setWorkingFrameNames(names, activeName);
}

bool qPlaneRelations::resolveActiveWorkingFrame(WorkingFrameBasis& outBasis, QString& outName) const
{
	if (!m_dialog)
	{
		return false;
	}
	const QString selected = m_dialog->selectedWorkingFrameName();
	if (selected.isEmpty())
	{
		return false; // "(None)" -- today's unchanged, byte-identical export behaviour.
	}

	ccHObject* root = findWorkingFramesRoot();
	if (!root)
	{
		return false;
	}

	for (unsigned i = 0; i < root->getChildrenNumber(); ++i)
	{
		ccHObject* child = root->getChild(i);
		if (!child || child->getMetaData(kMetaType).toString() != QStringLiteral("WorkingFrame") || child->getName() != selected)
		{
			continue;
		}

		WorkingFrameBasis basis;
		basis.origin = CCVector3d(child->getMetaData(kMetaFrameOriginX).toDouble(),
		                          child->getMetaData(kMetaFrameOriginY).toDouble(),
		                          child->getMetaData(kMetaFrameOriginZ).toDouble());
		basis.xAxis = CCVector3d(child->getMetaData(kMetaFrameXAxisX).toDouble(),
		                        child->getMetaData(kMetaFrameXAxisY).toDouble(),
		                        child->getMetaData(kMetaFrameXAxisZ).toDouble());
		basis.yAxis = CCVector3d(child->getMetaData(kMetaFrameYAxisX).toDouble(),
		                        child->getMetaData(kMetaFrameYAxisY).toDouble(),
		                        child->getMetaData(kMetaFrameYAxisZ).toDouble());
		basis.zAxis = CCVector3d(child->getMetaData(kMetaFrameZAxisX).toDouble(),
		                        child->getMetaData(kMetaFrameZAxisY).toDouble(),
		                        child->getMetaData(kMetaFrameZAxisZ).toDouble());
		outBasis = basis;
		outName = selected;
		return true;
	}

	return false; // selected name no longer found among the root's children -- fall back to "(None)".
}

void qPlaneRelations::performCloseCorner(unsigned firstUid, const CCVector3& firstPoint3D,
                                         unsigned secondUid, const CCVector3& secondPoint3D,
                                         unsigned thirdUid, const CCVector3& thirdPoint3D, bool trimAll)
{
	if (!m_app || firstUid == 0 || secondUid == 0 || thirdUid == 0)
	{
		return;
	}

	ccHObject* dbRoot = m_app->dbRootObject();
	ccHObject* firstEntity = dbRoot ? dbRoot->find(firstUid) : nullptr;
	ccHObject* secondEntity = dbRoot ? dbRoot->find(secondUid) : nullptr;
	ccHObject* thirdEntity = dbRoot ? dbRoot->find(thirdUid) : nullptr;
	if (!firstEntity || !secondEntity || !thirdEntity)
	{
		const QString msg = tr("Close Corner: one of the picked surfaces is no longer valid.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		return;
	}

	PlanarSurface surface1;
	PlanarSurface surface2;
	PlanarSurface surface3;
	if (!PlanarEntityAdapter::fromEntity(firstEntity, surface1)
	    || !PlanarEntityAdapter::fromEntity(secondEntity, surface2)
	    || !PlanarEntityAdapter::fromEntity(thirdEntity, surface3))
	{
		{
			const QString msg = tr("Close Corner: failed to read the geometry of one of the three surfaces.");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}

	const RelationParams params = m_dialog ? m_dialog->relationParams() : RelationParams();
	traceB27(QStringLiteral("CloseCorner: begin trimAll=%1 first=%2(%3) second=%4(%5) third=%6(%7)")
	             .arg(trimAll ? QStringLiteral("true") : QStringLiteral("false"))
	             .arg(firstEntity->getName()).arg(firstUid)
	             .arg(secondEntity->getName()).arg(secondUid)
	             .arg(thirdEntity->getName()).arg(thirdUid));

	RelationDiagnostics diagnostics;
	diagnostics.log = [this](const std::string& line) {
		traceB27(QString::fromStdString(line));
	};

	// Umsetzungspunkt 3a: degeneracy pre-check, BEFORE any trim is attempted -- same
	// determinant math computeCornerPoints() Stage 1 uses (see computeThreePlaneCorner()'s
	// own doc comment). Atomic: refusing here means nothing at all is created/changed.
	CCVector3d corner;
	const bool cornerOk = RelationEngine::computeThreePlaneCorner(surface1, surface2, surface3, corner);
	const ThreePlaneCornerTraceMetrics cornerMetrics = computeThreePlaneCornerTraceMetrics(surface1, surface2, surface3);
	traceB27(QStringLiteral("CloseCorner: computeThreePlaneCorner status=%1 corner=%2 det=%3 cond=%4")
	             .arg(cornerOk ? QStringLiteral("Success") : QStringLiteral("Degenerate"))
	             .arg(cornerOk ? formatVec3Full(corner) : QStringLiteral("n/a"))
	             .arg(formatReal(cornerMetrics.determinant))
	             .arg(cornerMetrics.conditionNumberAvailable ? formatReal(cornerMetrics.conditionNumber) : QStringLiteral("n/a")));
	if (!cornerOk)
	{
		{
			const QString msg = tr("Close Corner: '%1'/'%2'/'%3' don't form a valid corner (two or more are parallel/coplanar). No change made.")
			                        .arg(firstEntity->getName(), secondEntity->getName(), thirdEntity->getName());
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}

	// Umsetzungspunkt 3b: each targeted surface is trimmed TWICE, chained, from its own
	// original geometry -- against the other two planes in turn, keep side from its own
	// click point both times. Any non-Success status aborts the ENTIRE operation (checked
	// immediately after each call, before any entity is created).
	auto chainedTrim = [&](const PlanarSurface& target, const CCVector3& keepPoint,
	                       const PlanarSurface& cutterA, const PlanarSurface& cutterB) -> TrimResult {
		const CCVector3d keep = toCCVector3d(keepPoint);
		const TrimResult firstTrim = RelationEngine::trimConvexPolygon(target, cutterA, keep, params);
		if (firstTrim.status != TrimStatus::Success)
		{
			return firstTrim;
		}
		PlanarSurface intermediate;
		intermediate.normal = target.normal;
		intermediate.d = target.d;
		intermediate.boundary = firstTrim.polygon;
		return RelationEngine::trimConvexPolygon(intermediate, cutterB, keep, params);
	};

	const TrimResult trim1 = chainedTrim(surface1, firstPoint3D, surface2, surface3);
	traceB27(QStringLiteral("CloseCorner: chainedTrim surface=1 status=%1 inputVertices=%2 outputVertices=%3")
	             .arg(formatTrimStatus(trim1.status))
	             .arg(surface1.boundary.size())
	             .arg(trim1.polygon.size()));
	if (trim1.status != TrimStatus::Success)
	{
		{
			const QString msg = tr("Close Corner: '%1' %2. No change made.").arg(firstEntity->getName(), trimStatusMessage(trim1.status));
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}
	const TrimResult trim2 = chainedTrim(surface2, secondPoint3D, surface1, surface3);
	traceB27(QStringLiteral("CloseCorner: chainedTrim surface=2 status=%1 inputVertices=%2 outputVertices=%3")
	             .arg(formatTrimStatus(trim2.status))
	             .arg(surface2.boundary.size())
	             .arg(trim2.polygon.size()));
	if (trim2.status != TrimStatus::Success)
	{
		{
			const QString msg = tr("Close Corner: '%1' %2. No change made.").arg(secondEntity->getName(), trimStatusMessage(trim2.status));
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}
	TrimResult trim3;
	if (trimAll)
	{
		trim3 = chainedTrim(surface3, thirdPoint3D, surface1, surface2);
		traceB27(QStringLiteral("CloseCorner: chainedTrim surface=3 status=%1 inputVertices=%2 outputVertices=%3")
		             .arg(formatTrimStatus(trim3.status))
		             .arg(surface3.boundary.size())
		             .arg(trim3.polygon.size()));
		if (trim3.status != TrimStatus::Success)
		{
			{
				const QString msg = tr("Close Corner: '%1' %2. No change made.").arg(thirdEntity->getName(), trimStatusMessage(trim3.status));
				if (m_dialog)
				{
					m_dialog->setStatusMessage(msg);
				}
				logToConsole(msg);
			}
			return;
		}
	}

	// R11i/B21: the two constraints THIS Close Corner run's chained trims represent for each
	// surface (against its two cutters, keep side of its own click point) -- combined with
	// whatever constraints that surface's SOURCE already carries (earlier real trims) before
	// gating/clipping the corner expansion below.
	const std::vector<TrimConstraint> newConstraints1 = { makeConstraint(surface2, toCCVector3d(firstPoint3D)), makeConstraint(surface3, toCCVector3d(firstPoint3D)) };
	const std::vector<TrimConstraint> newConstraints2 = { makeConstraint(surface1, toCCVector3d(secondPoint3D)), makeConstraint(surface3, toCCVector3d(secondPoint3D)) };
	const std::vector<TrimConstraint> newConstraints3 = { makeConstraint(surface1, toCCVector3d(thirdPoint3D)), makeConstraint(surface2, toCCVector3d(thirdPoint3D)) };

	auto allConstraintsFor = [](ccHObject* entity, const std::vector<TrimConstraint>& added) {
		std::vector<TrimConstraint> all = PlanarEntityAdapter::readTrimConstraints(entity);
		all.insert(all.end(), added.begin(), added.end());
		return all;
	};

	// R11c (B17): the chained trims above stop at the polygon's OWN projected width along each
	// cutting line -- the corner's position on that line is set by the THIRD plane, which the
	// trim itself has no knowledge of, so `trim1`/`trim2`/`trim3`'s polygons can legitimately
	// fall short of actually touching `corner`. expandConvexPolygonToPoint() closes that gap
	// (a no-op if the trim already reached the corner, e.g. the "Trim all off" Dachsparren case
	// where surface 1/2 already meet AT the untouched surface 3's plane).
	// R11k (design revised from R11i/B21): gated/clipped against every real trim constraint the
	// surface has ever survived (its own prior history plus this run's own two chained trims) --
	// a constraint `corner` violates is no longer a refusal reason, it is OVERRIDDEN (see
	// expandConvexPolygonToPoint()'s own doc comment) and reported below.
	const std::vector<TrimConstraint> constraints1 = allConstraintsFor(firstEntity, newConstraints1);
	const std::vector<TrimConstraint> constraints2 = allConstraintsFor(secondEntity, newConstraints2);
	const std::vector<TrimConstraint> constraints3 = trimAll ? allConstraintsFor(thirdEntity, newConstraints3) : std::vector<TrimConstraint>();
	traceB27(QStringLiteral("CloseCorner: expand surface=1 constraintsRead=%1 inputVertices=%2")
	             .arg(constraints1.size())
	             .arg(trim1.polygon.size()));
	const ExpandToPointResult expanded1 =
	    RelationEngine::expandConvexPolygonToPoint(trim1.polygon, surface1.normal, surface1.d, corner, constraints1, &diagnostics);
	traceB27(QStringLiteral("CloseCorner: expand surface=1 status=%1 outputVertices=%2 overriddenConstraints=%3")
	             .arg(formatExpandStatus(expanded1.status))
	             .arg(expanded1.polygon.size())
	             .arg(expanded1.overriddenConstraints.size()));
	traceB27(QStringLiteral("CloseCorner: expand surface=2 constraintsRead=%1 inputVertices=%2")
	             .arg(constraints2.size())
	             .arg(trim2.polygon.size()));
	const ExpandToPointResult expanded2 =
	    RelationEngine::expandConvexPolygonToPoint(trim2.polygon, surface2.normal, surface2.d, corner, constraints2, &diagnostics);
	traceB27(QStringLiteral("CloseCorner: expand surface=2 status=%1 outputVertices=%2 overriddenConstraints=%3")
	             .arg(formatExpandStatus(expanded2.status))
	             .arg(expanded2.polygon.size())
	             .arg(expanded2.overriddenConstraints.size()));
	ExpandToPointResult expanded3;
	if (trimAll)
	{
		traceB27(QStringLiteral("CloseCorner: expand surface=3 constraintsRead=%1 inputVertices=%2")
		             .arg(constraints3.size())
		             .arg(trim3.polygon.size()));
		expanded3 = RelationEngine::expandConvexPolygonToPoint(trim3.polygon, surface3.normal, surface3.d, corner, constraints3, &diagnostics);
		traceB27(QStringLiteral("CloseCorner: expand surface=3 status=%1 outputVertices=%2 overriddenConstraints=%3")
		             .arg(formatExpandStatus(expanded3.status))
		             .arg(expanded3.polygon.size())
		             .arg(expanded3.overriddenConstraints.size()));
	}
	if (expanded1.status == ExpandStatus::GuardTripped
	    || expanded2.status == ExpandStatus::GuardTripped
	    || (trimAll && expanded3.status == ExpandStatus::GuardTripped))
	{
		const QString guardMessage =
		    expanded1.status == ExpandStatus::GuardTripped ? QString::fromStdString(expanded1.guardMessage)
		    : expanded2.status == ExpandStatus::GuardTripped ? QString::fromStdString(expanded2.guardMessage)
		                                                     : QString::fromStdString(expanded3.guardMessage);
		traceB27(QStringLiteral("CloseCorner: abort expandGuard message=%1").arg(guardMessage));
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Close Corner: diagnostic guard tripped during polygon expansion. See qPlaneRelations trace log."));
		}
		logToConsole(guardMessage);
		return;
	}
	const std::vector<CCVector3d>& polygon1 = expanded1.polygon;
	const std::vector<CCVector3d>& polygon2 = expanded2.polygon;
	const std::vector<CCVector3d>& polygon3 = expanded3.polygon;

	// R11k: how many prior trims got overridden overall, for the status/console line -- the
	// message doesn't need to attribute WHICH surface, just that Close Corner overrode something
	// the user should be aware of.
	const size_t overriddenCount = expanded1.overriddenConstraints.size() + expanded2.overriddenConstraints.size()
	                              + (trimAll ? expanded3.overriddenConstraints.size() : 0);
	if (overriddenCount > 0)
	{
		logToConsole(tr("Close Corner: %1 earlier trim(s) overridden while closing '%2'/'%3'/'%4'.")
		                 .arg(overriddenCount)
		                 .arg(firstEntity->getName(), secondEntity->getName(), thirdEntity->getName()));
	}

	// Umsetzungspunkt 3c: result facets -- exactly Pick & Trim's own helper (ccFacet::Create()
	// + ensureFacetPolygonMesh() + display propagation + sibling placement + provenance
	// metadata), reused as-is. R11k: overridden constraints are stripped from each new facet's
	// own chain (createTrimmedFacetEntity()'s `overriddenConstraints` param) so they don't haunt
	// a later operation on it as a ghost gate.
	traceB27(QStringLiteral("CloseCorner: createTrimmedFacetEntity surface=1 before inputVertices=%1").arg(polygon1.size()));
	ccHObject* newFirst = createTrimmedFacetEntity(firstEntity, surface1, polygon1, secondEntity, toCCVector3d(firstPoint3D),
	                                               newConstraints1, expanded1.overriddenConstraints);
	traceB27(QStringLiteral("CloseCorner: createTrimmedFacetEntity surface=1 after success=%1 newUid=%2")
	             .arg(newFirst ? QStringLiteral("true") : QStringLiteral("false"))
	             .arg(newFirst ? newFirst->getUniqueID() : 0));
	traceB27(QStringLiteral("CloseCorner: createTrimmedFacetEntity surface=2 before inputVertices=%1").arg(polygon2.size()));
	ccHObject* newSecond = createTrimmedFacetEntity(secondEntity, surface2, polygon2, firstEntity, toCCVector3d(secondPoint3D),
	                                                newConstraints2, expanded2.overriddenConstraints);
	traceB27(QStringLiteral("CloseCorner: createTrimmedFacetEntity surface=2 after success=%1 newUid=%2")
	             .arg(newSecond ? QStringLiteral("true") : QStringLiteral("false"))
	             .arg(newSecond ? newSecond->getUniqueID() : 0));
	if (trimAll)
	{
		traceB27(QStringLiteral("CloseCorner: createTrimmedFacetEntity surface=3 before inputVertices=%1").arg(polygon3.size()));
	}
	ccHObject* newThird = trimAll
	    ? createTrimmedFacetEntity(thirdEntity, surface3, polygon3, firstEntity, toCCVector3d(thirdPoint3D),
	                              newConstraints3, expanded3.overriddenConstraints)
	    : nullptr;
	if (trimAll)
	{
		traceB27(QStringLiteral("CloseCorner: createTrimmedFacetEntity surface=3 after success=%1 newUid=%2")
		             .arg(newThird ? QStringLiteral("true") : QStringLiteral("false"))
		             .arg(newThird ? newThird->getUniqueID() : 0));
	}
	if (!newFirst || !newSecond || (trimAll && !newThird))
	{
		{
			const QString msg = tr("Close Corner: failed to build the trimmed ccFacet(s).");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		if (newFirst)
		{
			m_app->removeFromDB(newFirst, true);
		}
		if (newSecond)
		{
			m_app->removeFromDB(newSecond, true);
		}
		if (newThird)
		{
			m_app->removeFromDB(newThird, true);
		}
		return;
	}

	// R11c/B18: one combined undo entry for the whole Close Corner -- built now (before
	// supersedeSource()) so its delete-vs-hide branch can record into it directly.
	UndoEntry undoEntry;
	undoEntry.description = trimAll
	    ? tr("Close Corner ('%1'/'%2'/'%3')").arg(firstEntity->getName(), secondEntity->getName(), thirdEntity->getName())
	    : tr("Close Corner ('%1'/'%2', '%3' untouched)").arg(firstEntity->getName(), secondEntity->getName(), thirdEntity->getName());

	const bool firstDeletes = isTrimFacetEntity(firstEntity);
	const bool secondDeletes = isTrimFacetEntity(secondEntity);
	const bool thirdDeletes = isTrimFacetEntity(thirdEntity);
	ccHObject* commonParent = findCommonAncestor({ firstEntity, secondEntity, thirdEntity });

	// R10b Punkt 5 / R10h / R11d (B18): a source is either an "original" (hidden + Superseded,
	// never deleted) or a plugin-owned trim facet from an earlier run (deleted outright) --
	// decided per source by supersedeSource() (consolidated shared helper, R11d -- previously
	// duplicated from performTrim()'s own local `supersede` lambda).
	supersedeSource(firstEntity, undoEntry);
	traceB27(QStringLiteral("CloseCorner: supersede entityUid=%1 action=%2")
	             .arg(firstUid)
	             .arg(firstDeletes ? QStringLiteral("deleted") : QStringLiteral("hidden")));
	supersedeSource(secondEntity, undoEntry);
	traceB27(QStringLiteral("CloseCorner: supersede entityUid=%1 action=%2")
	             .arg(secondUid)
	             .arg(secondDeletes ? QStringLiteral("deleted") : QStringLiteral("hidden")));
	if (trimAll)
	{
		supersedeSource(thirdEntity, undoEntry);
		traceB27(QStringLiteral("CloseCorner: supersede entityUid=%1 action=%2")
		             .arg(thirdUid)
		             .arg(thirdDeletes ? QStringLiteral("deleted") : QStringLiteral("hidden")));
	}

	ccHObject* effectiveThird = trimAll ? newThird : thirdEntity;

	ccHObject* root = findExistingResultsRoot(commonParent);
	if (!root)
	{
		root = makeResultsGroup("Plane Relations");
		QVariantMap rootMetadata;
		rootMetadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
		rootMetadata[kMetaCollectionType] = QStringLiteral("RelationResults");
		rootMetadata[kMetaSourcePlugin] = QStringLiteral("qPlaneRelations");
		root->setMetaData(rootMetadata, true);
		attachResultsRoot(root, commonParent);
		m_resultsRoot = root;
	}
	ccHObject* interactiveGroup = findOrCreateInteractiveGroup(root);

	undoEntry.createdEntityUids.push_back(newFirst->getUniqueID());
	undoEntry.createdEntityUids.push_back(newSecond->getUniqueID());
	if (trimAll)
	{
		undoEntry.createdEntityUids.push_back(newThird->getUniqueID());
	}

	// Umsetzungspunkt 3d / R11e (B18-Rest): one contact edge per pair -- created if none exists
	// yet (lineage-aware), else REPLACED/extended (createOrUpdatePairEdge(), never duplicated).
	// R11i/V34/B21: `corner` is passed as `hardClampPoint` (not just another candidate point,
	// see createOrUpdatePairEdge()'s own doc comment) -- a hard boundary on each pair's line, so
	// an old edge segment from before this run can never silently pull the result past it.
	// Pair (1,2): both sides always trimmed -- contact segment is the union of both trims'
	// contact points (same pattern as performTrim()'s "Trim both" contact edge).
	std::vector<unsigned> touchedEdgeUids;
	auto trackEdge = [&](ccPolyline* edge) {
		if (edge)
		{
			touchedEdgeUids.push_back(edge->getUniqueID());
		}
	};
	traceB27(QStringLiteral("CloseCorner: edge 1-2 before createOrUpdatePairEdge hardClamp=yes candidates=%1")
	             .arg(4));
	const size_t edgeCountBefore12 = touchedEdgeUids.size();
	trackEdge(createOrUpdatePairEdge(root, interactiveGroup, newFirst, surface1, newSecond, surface2,
	                                 { trim1.contactStart, trim1.contactEnd, trim2.contactStart, trim2.contactEnd }, params, undoEntry, &corner));
	traceB27(QStringLiteral("CloseCorner: edge 1-2 after createOrUpdatePairEdge touchedUid=%1")
	             .arg(touchedEdgeUids.size() > edgeCountBefore12 ? touchedEdgeUids.back() : 0));
	// Pairs (1,3) and (2,3): with "Trim all" on, both sides contributed a contact segment
	// (union, symmetric to pair (1,2)); with "Trim all" off, only the trimmed side (1 or 2)
	// has one -- surface 3 itself wasn't trimmed, so its own contact segment doesn't exist
	// (spec item 3d: "use the contact segment of the trimmed surface").
	{
		std::vector<CCVector3d> candidates = { trim1.contactStart, trim1.contactEnd };
		if (trimAll)
		{
			candidates.push_back(trim3.contactStart);
			candidates.push_back(trim3.contactEnd);
		}
		traceB27(QStringLiteral("CloseCorner: edge 1-3 before createOrUpdatePairEdge hardClamp=yes candidates=%1")
		             .arg(candidates.size()));
		const size_t edgeCountBefore13 = touchedEdgeUids.size();
		trackEdge(createOrUpdatePairEdge(root, interactiveGroup, newFirst, surface1, effectiveThird, surface3, candidates, params, undoEntry, &corner));
		traceB27(QStringLiteral("CloseCorner: edge 1-3 after createOrUpdatePairEdge touchedUid=%1")
		             .arg(touchedEdgeUids.size() > edgeCountBefore13 ? touchedEdgeUids.back() : 0));
	}
	{
		std::vector<CCVector3d> candidates = { trim2.contactStart, trim2.contactEnd };
		if (trimAll)
		{
			candidates.push_back(trim3.contactStart);
			candidates.push_back(trim3.contactEnd);
		}
		traceB27(QStringLiteral("CloseCorner: edge 2-3 before createOrUpdatePairEdge hardClamp=yes candidates=%1")
		             .arg(candidates.size()));
		const size_t edgeCountBefore23 = touchedEdgeUids.size();
		trackEdge(createOrUpdatePairEdge(root, interactiveGroup, newSecond, surface2, effectiveThird, surface3, candidates, params, undoEntry, &corner));
		traceB27(QStringLiteral("CloseCorner: edge 2-3 after createOrUpdatePairEdge touchedUid=%1")
		             .arg(touchedEdgeUids.size() > edgeCountBefore23 ? touchedEdgeUids.back() : 0));
	}

	// R11m/B25: this Close Corner shrank/replaced first/second(/third) -- any OTHER pair edge
	// whose lineage points to one of the OLD (now-superseded) entities must be re-derived from
	// current geometry too (the three calls above only ever touch these three specific pairs).
	const MaintainEdgesResult maintainResult = maintainAffectedEdges(root, commonParent, touchedEdgeUids, params, undoEntry);
	if (maintainResult.guardTripped)
	{
		traceB27(QStringLiteral("CloseCorner: abort edgeMaintenanceGuard message=%1").arg(maintainResult.guardMessage));
		refreshResultsView();
		pushUndoEntry(std::move(undoEntry));
		if (m_dialog)
		{
			m_dialog->setStatusMessage(tr("Close Corner: diagnostic guard tripped during edge maintenance; operation stopped early. See qPlaneRelations trace log."));
		}
		logToConsole(maintainResult.guardMessage);
		return;
	}

	// Umsetzungspunkt 3e: corner point via the existing corner stage (same core
	// rebuildCornersFromExistingEdges() "Update Corners" uses) -- Source="auto",
	// deterministically replaceable, no hand-placed special corner entity.
	const std::vector<ccHObject*> cornerSelection = { newFirst, newSecond, effectiveThird };
	const std::vector<PlanarEntityAdapter::CollectedEntity> collected = PlanarEntityAdapter::collect(cornerSelection);
	const std::unordered_map<unsigned, unsigned> supersessionRedirects =
	    PlanarEntityAdapter::collectSupersessionRedirects(cornerSelection);
	QStringList skippedEdges;
	const int cornerCount = rebuildCornersFromExistingEdges(root, collected, supersessionRedirects, params, &skippedEdges);

	traceB27(QStringLiteral("CloseCorner: before refreshResultsView"));
	refreshResultsView();

	// Umsetzungspunkt 3f: ONE combined undo entry for the whole operation -- corner-point
	// entities are deliberately NOT included in createdEntityUids (rebuildCornersFromExistingEdges()
	// replaces ALL "auto" corners under `root` based on whatever edges currently exist, not just
	// this action's own -- a targeted per-action corner undo would require re-deriving the
	// pre-action corner set, which the spec doesn't ask for). Instead (R11e/B19),
	// `undoEntry.cornerRootUid` lets onUndoRequested() simply clear every "auto" corner under
	// `root` after reverting everything else -- the corner stage recomputes cleanly the next
	// time any corner-producing action runs.
	undoEntry.cornerRootUid = root->getUniqueID();
	traceB27(QStringLiteral("CloseCorner: before pushUndoEntry rootUid=%1 createdUids=%2")
	             .arg(root->getUniqueID())
	             .arg(undoEntry.createdEntityUids.size()));
	pushUndoEntry(std::move(undoEntry));
	traceB27(QStringLiteral("CloseCorner: exit cornerCount=%1 refreshedEdges=%2").arg(cornerCount).arg(maintainResult.maintainedCount));

	if (m_dialog)
	{
		QString message = tr("Close Corner: '%1'/'%2'").arg(newFirst->getName(), newSecond->getName());
		if (trimAll)
		{
			message += tr("/'%1'").arg(newThird->getName());
		}
		message += tr(" trimmed, %1 corner(s).").arg(cornerCount);
		if (overriddenCount > 0)
		{
			message += tr(" %1 earlier trim(s) overridden.").arg(overriddenCount);
		}
		if (maintainResult.maintainedCount > 0)
		{
			message += tr(" %1 other edge(s) refreshed.").arg(maintainResult.maintainedCount);
		}
		m_dialog->setStatusMessage(message);
		logToConsole(message);
	}
}

void qPlaneRelations::performTrim(unsigned targetUid, const CCVector3& targetKeepPoint,
                                  unsigned cutterUid, const CCVector3& cutterKeepPoint, bool trimBoth)
{
	if (!m_app || targetUid == 0 || cutterUid == 0)
	{
		return;
	}

	ccHObject* dbRoot = m_app->dbRootObject();
	ccHObject* targetEntity = dbRoot ? dbRoot->find(targetUid) : nullptr;
	ccHObject* cutterEntity = dbRoot ? dbRoot->find(cutterUid) : nullptr;
	if (!targetEntity || !cutterEntity)
	{
		const QString msg = tr("Pick & Trim: one of the picked surfaces is no longer valid.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		return;
	}
	traceB27(QStringLiteral("performTrim: enter target=%1(%2) cutter=%3(%4) trimBoth=%5")
	             .arg(targetEntity->getName()).arg(targetUid)
	             .arg(cutterEntity->getName()).arg(cutterUid)
	             .arg(trimBoth ? QStringLiteral("true") : QStringLiteral("false")));

	PlanarSurface targetSurface;
	PlanarSurface cutterSurface;
	if (!PlanarEntityAdapter::fromEntity(targetEntity, targetSurface) || !PlanarEntityAdapter::fromEntity(cutterEntity, cutterSurface))
	{
		{
			const QString msg = tr("Pick & Trim: failed to read the geometry of '%1'/'%2'.").arg(targetEntity->getName(), cutterEntity->getName());
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}

	const RelationParams params = m_dialog ? m_dialog->relationParams() : RelationParams();
	RelationDiagnostics diagnostics;
	diagnostics.log = [this](const std::string& line) {
		traceB27(QString::fromStdString(line));
	};

	// R10e/V20-V22 diagnostic (B12 investigation, resolved -- root cause turned out to be
	// supersession visibility, not a trimConvexPolygon()/ccFacet contour classification bug,
	// see FROZEN qPlaneRelations/session-handoff.md). M3: these two lines used to be
	// unconditional ccLog::Print() console output on every single Pick & Trim call -- moved
	// into the existing traceB27() file-trace channel (marker-file-gated, same mechanism the
	// line right below already used) instead of leaving them as permanent production console
	// noise for an investigation that has since concluded.
	traceB27(QStringLiteral("performTrim: target '%1' (%2 boundary points) vs. cutter '%3' (%4 boundary points), trimBoth=%5")
	    .arg(targetEntity->getName()).arg(targetSurface.boundary.size())
	    .arg(cutterEntity->getName()).arg(cutterSurface.boundary.size())
	    .arg(trimBoth ? "true" : "false"));

	// Both trims (if "Trim both") are computed from the ORIGINAL, untouched geometry of both
	// entities -- order-independent, see projectPlan.md R10b Punkt 3b.
	const TrimResult targetTrim = RelationEngine::trimConvexPolygon(targetSurface, cutterSurface, toCCVector3d(targetKeepPoint), params);
	traceB27(QStringLiteral("performTrim: targetTrim status=%1 inputVertices=%2 outputVertices=%3")
	             .arg(formatTrimStatus(targetTrim.status))
	             .arg(targetSurface.boundary.size())
	             .arg(targetTrim.polygon.size()));
	if (targetTrim.status != TrimStatus::Success)
	{
		{
			const QString msg = tr("Pick & Trim: '%1' %2.").arg(targetEntity->getName(), trimStatusMessage(targetTrim.status));
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}

	TrimResult cutterTrim;
	if (trimBoth)
	{
		cutterTrim = RelationEngine::trimConvexPolygon(cutterSurface, targetSurface, toCCVector3d(cutterKeepPoint), params);
		traceB27(QStringLiteral("performTrim: cutterTrim status=%1 inputVertices=%2 outputVertices=%3")
		             .arg(formatTrimStatus(cutterTrim.status))
		             .arg(cutterSurface.boundary.size())
		             .arg(cutterTrim.polygon.size()));
		if (cutterTrim.status != TrimStatus::Success)
		{
			// Atomic: if either side fails, NEITHER is applied -- no partial trim.
			{
				const QString msg = tr("Pick & Trim: '%1' %2. No change made.").arg(cutterEntity->getName(), trimStatusMessage(cutterTrim.status));
				if (m_dialog)
				{
					m_dialog->setStatusMessage(msg);
				}
				logToConsole(msg);
			}
			return;
		}
	}

	// R11j/B21-Rest: the trim above only ever knows about the CURRENT cutter -- re-clip each
	// trimmed side against every OTHER real trim already applied to it (its own stored
	// constraints, excluding the current cutter's own plane) so the "extend" branch can no
	// longer silently regrow across an earlier real cut (see applyTrimConstraints()'s doc
	// comment, and B21-Rest/R11j in projectPlan.md). Computed for BOTH sides (if "Trim both")
	// before either facet is created, so a failure on either side aborts atomically.
	const std::vector<TrimConstraint> targetPriorConstraints =
	    withoutCutterPlane(PlanarEntityAdapter::readTrimConstraints(targetEntity), cutterSurface.normal, cutterSurface.d);
	const ApplyConstraintsResult clippedTarget = RelationEngine::applyTrimConstraints(
	    targetTrim.polygon, targetSurface.normal, targetSurface.d, targetPriorConstraints, &diagnostics);
	traceB27(QStringLiteral("performTrim: targetConstraintClip status=%1 constraints=%2 inputVertices=%3 outputVertices=%4")
	             .arg(formatApplyConstraintsStatus(clippedTarget.status))
	             .arg(targetPriorConstraints.size())
	             .arg(targetTrim.polygon.size())
	             .arg(clippedTarget.polygon.size()));
	if (clippedTarget.status == ApplyConstraintsStatus::GuardTripped)
	{
		const QString msg = tr("Pick & Trim: diagnostic guard tripped during constraint clipping. See qPlaneRelations trace log.");
		if (m_dialog)
		{
			m_dialog->setStatusMessage(msg);
		}
		logToConsole(msg);
		logToConsole(QString::fromStdString(clippedTarget.guardMessage));
		traceB27(QStringLiteral("performTrim: abort targetConstraintGuard message=%1").arg(QString::fromStdString(clippedTarget.guardMessage)));
		return;
	}
	if (clippedTarget.status == ApplyConstraintsStatus::Empty)
	{
		{
			const QString msg = tr("Pick & Trim: '%1' would vanish once earlier trims are respected. No change made.").arg(targetEntity->getName());
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}
	const bool targetFullyBlocked = polygonsMatch(clippedTarget.polygon, targetSurface.boundary);

	ApplyConstraintsResult clippedCutter;
	bool cutterFullyBlocked = false;
	if (trimBoth)
	{
		const std::vector<TrimConstraint> cutterPriorConstraints =
		    withoutCutterPlane(PlanarEntityAdapter::readTrimConstraints(cutterEntity), targetSurface.normal, targetSurface.d);
		clippedCutter = RelationEngine::applyTrimConstraints(
		    cutterTrim.polygon, cutterSurface.normal, cutterSurface.d, cutterPriorConstraints, &diagnostics);
		traceB27(QStringLiteral("performTrim: cutterConstraintClip status=%1 constraints=%2 inputVertices=%3 outputVertices=%4")
		             .arg(formatApplyConstraintsStatus(clippedCutter.status))
		             .arg(cutterPriorConstraints.size())
		             .arg(cutterTrim.polygon.size())
		             .arg(clippedCutter.polygon.size()));
		if (clippedCutter.status == ApplyConstraintsStatus::GuardTripped)
		{
			const QString msg = tr("Pick & Trim: diagnostic guard tripped during constraint clipping. See qPlaneRelations trace log.");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
			logToConsole(QString::fromStdString(clippedCutter.guardMessage));
			traceB27(QStringLiteral("performTrim: abort cutterConstraintGuard message=%1").arg(QString::fromStdString(clippedCutter.guardMessage)));
			return;
		}
		if (clippedCutter.status == ApplyConstraintsStatus::Empty)
		{
			{
				const QString msg = tr("Pick & Trim: '%1' would vanish once earlier trims are respected. No change made.").arg(cutterEntity->getName());
				if (m_dialog)
				{
					m_dialog->setStatusMessage(msg);
				}
				logToConsole(msg);
			}
			return;
		}
		cutterFullyBlocked = polygonsMatch(clippedCutter.polygon, cutterSurface.boundary);
	}

	if (targetFullyBlocked || cutterFullyBlocked)
	{
		// R11j/B21-Rest: this trim step's own effect (whatever trimConvexPolygon() computed) is
		// entirely undone once earlier constraints are re-applied -- net change is nothing.
		// Atomic no-op: no facet, no supersede, no edge change, on EITHER side.
		{
			const QString msg = tr("Pick & Trim: no change -- earlier trims already exclude this cut entirely.");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		return;
	}

	// R11i/B21: the constraint THIS trim step itself represents, for each side -- accumulated
	// onto the new facet's own chain by createTrimmedFacetEntity() (constraints(sourceEntity) +
	// this one).
	ccHObject* newTarget = createTrimmedFacetEntity(targetEntity, targetSurface, clippedTarget.polygon, cutterEntity,
	                                                toCCVector3d(targetKeepPoint), { makeConstraint(cutterSurface, toCCVector3d(targetKeepPoint)) });
	ccHObject* newCutter = trimBoth
	    ? createTrimmedFacetEntity(cutterEntity, cutterSurface, clippedCutter.polygon, targetEntity,
	                              toCCVector3d(cutterKeepPoint), { makeConstraint(targetSurface, toCCVector3d(cutterKeepPoint)) })
	    : nullptr;
	if (!newTarget || (trimBoth && !newCutter))
	{
		{
			const QString msg = tr("Pick & Trim: failed to build the trimmed ccFacet(s).");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
		}
		if (newTarget)
		{
			m_app->removeFromDB(newTarget, true);
		}
		if (newCutter)
		{
			m_app->removeFromDB(newCutter, true);
		}
		return;
	}

	// R11d/B18: one combined undo entry for the whole trim -- built now (before
	// supersedeSource()) so its delete-vs-hide branch can record into it directly.
	UndoEntry undoEntry;
	undoEntry.description = trimBoth
	    ? tr("trim of '%1'/'%2'").arg(targetEntity->getName(), cutterEntity->getName())
	    : tr("trim of '%1'").arg(targetEntity->getName());
	const bool targetDeletes = isTrimFacetEntity(targetEntity);
	const bool cutterDeletes = isTrimFacetEntity(cutterEntity);
	ccHObject* commonParent = findCommonAncestor({ targetEntity, cutterEntity });

	// R10b Punkt 5 / R10h (B12 root cause) / R11d (B18): a source is either an "original"
	// (hidden + Superseded, never deleted) or a plugin-owned trim facet from an earlier run
	// (deleted outright, see supersedeSource()'s doc comment) -- decided per source.
	supersedeSource(targetEntity, undoEntry);
	traceB27(QStringLiteral("performTrim: supersede targetUid=%1 action=%2")
	             .arg(targetUid)
	             .arg(targetDeletes ? QStringLiteral("deleted") : QStringLiteral("hidden")));
	if (trimBoth)
	{
		supersedeSource(cutterEntity, undoEntry);
		traceB27(QStringLiteral("performTrim: supersede cutterUid=%1 action=%2")
		             .arg(cutterUid)
		             .arg(cutterDeletes ? QStringLiteral("deleted") : QStringLiteral("hidden")));
	}

	// R11j/B21-Rest: contact segment derived from the POST-constraint-clip geometry (item 4) --
	// re-clipping against earlier constraints can shorten or entirely remove the contact edge
	// trimConvexPolygon() itself computed, so that raw contactStart/End can no longer be trusted
	// once clippedTarget/clippedCutter differ from targetTrim/cutterTrim.
	std::vector<CCVector3d> contactCandidates;
	CCVector3d targetContactStart;
	CCVector3d targetContactEnd;
	const bool targetHasContact = deriveContactSegmentOnPlane(clippedTarget.polygon, cutterSurface.normal, cutterSurface.d,
	                                                          targetContactStart, targetContactEnd);
	if (targetHasContact)
	{
		contactCandidates.push_back(targetContactStart);
		contactCandidates.push_back(targetContactEnd);
	}
	bool cutterHasContact = false;
	if (trimBoth)
	{
		CCVector3d cutterContactStart;
		CCVector3d cutterContactEnd;
		cutterHasContact = deriveContactSegmentOnPlane(clippedCutter.polygon, targetSurface.normal, targetSurface.d,
		                                               cutterContactStart, cutterContactEnd);
		if (cutterHasContact)
		{
			contactCandidates.push_back(cutterContactStart);
			contactCandidates.push_back(cutterContactEnd);
		}
	}
	const bool anyContactSurvives = targetHasContact || cutterHasContact;

	ccHObject* cutterForEdge = trimBoth ? newCutter : cutterEntity;
	const unsigned uidTarget = newTarget->getUniqueID();
	const unsigned uidCutter = cutterForEdge->getUniqueID();

	ccHObject* root = findExistingResultsRoot(commonParent);
	if (!root)
	{
		// Same lazy-create semantics as Pick Pair's onItemPicked() -- only a macro "Compute
		// Relations" run replaces a results root (R8); Pick & Trim creates one if needed.
		root = makeResultsGroup("Plane Relations");
		QVariantMap rootMetadata;
		rootMetadata[kMetaSchemaVersion] = kPlaneRelationsMetadataSchemaVersion;
		rootMetadata[kMetaCollectionType] = QStringLiteral("RelationResults");
		rootMetadata[kMetaSourcePlugin] = QStringLiteral("qPlaneRelations");
		root->setMetaData(rootMetadata, true);
		attachResultsRoot(root, commonParent);
		m_resultsRoot = root;
	}

	// R11e/B18-Rest: creates the pair's contact edge if none exists yet (lineage-aware), else
	// REPLACES it with THIS trim's own current contact segment (R11m/B25: no longer unioned with
	// the old edge's stale endpoints) -- never a duplicate edge for the same underlying pair
	// across re-trims.
	// R11j/B21-Rest (item 4): if no contact with the cutting plane survives the constraint
	// re-clip on EITHER side, skip edge creation/update entirely rather than feeding a
	// meaningless (or empty) contact segment in -- a status hint covers this for the user.
	ccHObject* interactiveGroup = findOrCreateInteractiveGroup(root);
	std::vector<unsigned> touchedEdgeUids;
	if (anyContactSurvives)
	{
		if (ccPolyline* touchedEdge = createOrUpdatePairEdge(root, interactiveGroup, newTarget, targetSurface, cutterForEdge, cutterSurface,
		                                                     contactCandidates, params, undoEntry))
		{
			touchedEdgeUids.push_back(touchedEdge->getUniqueID());
		}
	}

	// R11m/B25: this trim shrank/replaced newTarget (and newCutter, if trimBoth) -- any OTHER
	// pair edge whose lineage points to the OLD (now-superseded) entity/entities must be
	// re-derived from current geometry too (it was never revisited by the call above, since that
	// only touches the (target,cutter) pair itself).
	traceB27(QStringLiteral("performTrim: edge-maintenance enter touchedEdges=%1").arg(touchedEdgeUids.size()));
	const MaintainEdgesResult maintainResult = maintainAffectedEdges(root, commonParent, touchedEdgeUids, params, undoEntry);
	traceB27(QStringLiteral("performTrim: edge-maintenance exit maintained=%1 guard=%2")
	             .arg(maintainResult.maintainedCount)
	             .arg(maintainResult.guardTripped ? QStringLiteral("true") : QStringLiteral("false")));
	if (maintainResult.guardTripped)
	{
		undoEntry.createdEntityUids.push_back(uidTarget);
		if (trimBoth)
		{
			undoEntry.createdEntityUids.push_back(uidCutter);
		}
		pushUndoEntry(std::move(undoEntry));
		refreshResultsView();
		{
			const QString msg = tr("Pick & Trim: diagnostic guard tripped during edge maintenance; operation stopped early. See qPlaneRelations trace log.");
			if (m_dialog)
			{
				m_dialog->setStatusMessage(msg);
			}
			logToConsole(msg);
			logToConsole(maintainResult.guardMessage);
		}
		return;
	}

	// R11a (B15): one undo entry per completed trim -- the created facet(s) are removed on
	// undo, the superseded/deleted source(s) and the pair's contact edge (already recorded
	// into `undoEntry` by supersedeSource()/createOrUpdatePairEdge() above) are un-hidden,
	// recreated, or restored.
	{
		undoEntry.createdEntityUids.push_back(uidTarget);
		if (trimBoth)
		{
			undoEntry.createdEntityUids.push_back(uidCutter);
		}
		pushUndoEntry(std::move(undoEntry));
	}

	refreshResultsView();

	if (m_dialog)
	{
		QString message = tr("Pick & Trim: '%1' trimmed").arg(newTarget->getName());
		if (trimBoth)
		{
			message += tr(", '%1' trimmed").arg(newCutter->getName());
		}
		message += anyContactSurvives ? tr(", contact edge in place.")
		                              : tr(", but no contact with the cutting plane survives earlier trims -- no edge.");
		if (maintainResult.maintainedCount > 0)
		{
			message += tr(" %1 other edge(s) refreshed.").arg(maintainResult.maintainedCount);
		}
		m_dialog->setStatusMessage(message);
		logToConsole(message);
	}
	traceB27(QStringLiteral("performTrim: exit"));
}
