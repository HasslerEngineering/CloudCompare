#include "../include/RelationEngine.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace
{
	constexpr double kPi = 3.14159265358979323846;
	//! Guard against degenerate geometry (near-zero normals, near-parallel line solves).
	constexpr double kDegenerateEpsilon = 1e-12;
	//! R5: numeric non-degeneracy gate for three-plane intersections. |det(N_A,N_B,N_C)|
	//! (normals normalized) must reach at least this value; catches both near-parallel pairs
	//! within the triple and three normals that are merely coplanar (e.g. three planes
	//! sharing one common intersection line -- "book pages" -- have no unique corner).
	constexpr double kCornerDegenerateDetThreshold = 0.01;
	//! R5: tolerance for "is this corner parameter within the existing edge interval, or
	//! strictly beyond it" -- keeps an exactly-at-the-boundary corner from being reclassified
	//! as "beyond" by floating-point noise (which would trigger a spurious extension).
	constexpr double kExtensionEpsilon = 1e-9;

	struct Vec2
	{
		double x = 0.0;
		double y = 0.0;
	};

	inline double cross2(const Vec2& a, const Vec2& b)
	{
		return a.x * b.y - a.y * b.x;
	}

	inline double dot2(const Vec2& a, const Vec2& b)
	{
		return a.x * b.x + a.y * b.y;
	}

	size_t guardLimit(size_t expectedIterations)
	{
		return std::max<size_t>(1000000, std::max<size_t>(1, expectedIterations) * 10);
	}

	std::string makeGuardMessage(const char* site, size_t counter, size_t limit, const std::string& details)
	{
		std::ostringstream oss;
		oss.precision(17);
		oss << "GUARD TRIPPED: " << site << ", counter=" << counter << ", limit=" << limit;
		if (!details.empty())
		{
			oss << ", " << details;
		}
		return oss.str();
	}

	CCVector3d centroidOf(const std::vector<CCVector3d>& points)
	{
		CCVector3d sum(0, 0, 0);
		for (const CCVector3d& p : points)
		{
			sum += p;
		}
		return points.empty() ? sum : sum / static_cast<double>(points.size());
	}

	//! Gram-Schmidt in-plane frame (same approach as SeededPlane's RegionGrower: CC-free,
	//! any valid orthonormal frame of the plane will do).
	void buildPlaneFrame(const CCVector3d& normal, CCVector3d& u, CCVector3d& v)
	{
		CCVector3d seed = (std::fabs(normal.x) < 0.9) ? CCVector3d(1, 0, 0) : CCVector3d(0, 1, 0);
		u = seed - normal * seed.dot(normal);
		u.normalize();
		v = normal.cross(u);
	}

	//! E1a: Newell's method -- a polygon normal estimate that stays well-defined even when one
	//! vertex triple happens to be collinear (unlike a single cross(v1-v0, v2-v0)). Returns false
	//! (leaving `outNormal` untouched) if the accumulated normal is near zero, i.e. `polygon` has
	//! fewer than 3 points or all its vertices are (quasi-)collinear -- both are the degenerate
	//! cases isPointInsideConvexPolygon() must refuse rather than crash on.
	bool computeNewellNormal(const std::vector<CCVector3d>& polygon, CCVector3d& outNormal)
	{
		if (polygon.size() < 3)
		{
			return false;
		}

		CCVector3d sum(0, 0, 0);
		const size_t n = polygon.size();
		for (size_t i = 0; i < n; ++i)
		{
			const CCVector3d& curr = polygon[i];
			const CCVector3d& next = polygon[(i + 1) % n];
			sum.x += (curr.y - next.y) * (curr.z + next.z);
			sum.y += (curr.z - next.z) * (curr.x + next.x);
			sum.z += (curr.x - next.x) * (curr.y + next.y);
		}

		const double lengthSq = sum.dot(sum);
		if (lengthSq < kDegenerateEpsilon)
		{
			return false;
		}
		outNormal = sum / std::sqrt(lengthSq);
		return true;
	}

	//! Parameter interval of the (common) intersection line restricted to one surface.
	struct LineInterval
	{
		bool valid = false;
		double tMin = 0.0;
		double tMax = 0.0;
	};

	//! Computes the parameter interval of line (linePoint + t * lineDir) against the
	//! boundary polygon of `surface`, per the binding M1 semantics:
	//! - >= 1 boundary-edge crossings: interval = convex hull of the crossing parameters.
	//! - no crossing: if the min in-plane segment-to-line distance is within the proximity
	//!   gate, interval = projection of all polygon vertices onto the line; otherwise none.
	LineInterval computeSurfaceInterval(const PlanarSurface& surface,
	                                    const CCVector3d& linePoint,
	                                    const CCVector3d& lineDir,
	                                    double proximityGate)
	{
		LineInterval interval;

		const std::vector<CCVector3d>& boundary = surface.boundary;
		if (boundary.size() < 3)
		{
			return interval;
		}

		CCVector3d u;
		CCVector3d v;
		buildPlaneFrame(surface.normal, u, v);
		const CCVector3d origin = centroidOf(boundary);

		auto to2D = [&](const CCVector3d& p) -> Vec2 {
			const CCVector3d rel = p - origin;
			return { rel.dot(u), rel.dot(v) };
		};

		// The line lies in this surface's plane (up to noise); project its anchor onto the
		// plane so the 2D computation is exact even if the anchor is slightly off-plane.
		const double anchorOffset = surface.normal.dot(linePoint) - surface.d;
		const CCVector3d anchorOnPlane = linePoint - surface.normal * anchorOffset;
		const Vec2 l0 = to2D(anchorOnPlane);
		Vec2 dir2 = { lineDir.dot(u), lineDir.dot(v) };
		const double dir2Norm = std::sqrt(dot2(dir2, dir2));
		if (dir2Norm < kDegenerateEpsilon)
		{
			return interval;
		}
		dir2.x /= dir2Norm;
		dir2.y /= dir2Norm;

		// Common 3D parametrization for both surfaces of a pair (t along lineDir from
		// linePoint), so the two intervals can be intersected directly.
		auto tOf3D = [&](const CCVector3d& p) -> double {
			return (p - linePoint).dot(lineDir);
		};

		double tMin = std::numeric_limits<double>::max();
		double tMax = std::numeric_limits<double>::lowest();
		bool anyCrossing = false;
		double minLineDistance = std::numeric_limits<double>::max();

		const size_t n = boundary.size();
		for (size_t i = 0; i < n; ++i)
		{
			const Vec2 e0 = to2D(boundary[i]);
			const Vec2 e1 = to2D(boundary[(i + 1) % n]);
			const Vec2 edge = { e1.x - e0.x, e1.y - e0.y };

			const double denom = cross2(dir2, edge);
			if (std::fabs(denom) > kDegenerateEpsilon)
			{
				const Vec2 toE0 = { e0.x - l0.x, e0.y - l0.y };
				const double s = -cross2(dir2, toE0) / denom;
				if (s >= 0.0 && s <= 1.0)
				{
					const Vec2 q2 = { e0.x + s * edge.x, e0.y + s * edge.y };
					const CCVector3d q3 = origin + u * q2.x + v * q2.y;
					const double t = tOf3D(q3);
					tMin = std::min(tMin, t);
					tMax = std::max(tMax, t);
					anyCrossing = true;
				}
			}

			// Perpendicular in-plane distance of both endpoints to the infinite line. For a
			// segment that does not cross the line this is exactly the segment-to-line
			// distance (a crossing segment would have been caught above / has distance 0).
			const double d0 = std::fabs(cross2(dir2, { e0.x - l0.x, e0.y - l0.y }));
			const double d1 = std::fabs(cross2(dir2, { e1.x - l0.x, e1.y - l0.y }));
			minLineDistance = std::min(minLineDistance, std::min(d0, d1));
		}

		if (anyCrossing)
		{
			interval.valid = true;
			interval.tMin = tMin;
			interval.tMax = tMax;
			return interval;
		}

		// Proximity gate: the polygon misses the theoretical intersection line, but only
		// barely (e.g. a wall's lower boundary sits 2 cm off the floor plane because of
		// SLAM noise). Accept it and span the projection of the whole polygon.
		if (minLineDistance <= proximityGate)
		{
			for (const CCVector3d& p : boundary)
			{
				const double t = tOf3D(p);
				tMin = std::min(tMin, t);
				tMax = std::max(tMax, t);
			}
			interval.valid = true;
			interval.tMin = tMin;
			interval.tMax = tMax;
		}

		return interval;
	}

	//! Minimal distance from point `p` to the 3D segment [a,b].
	double distancePointToSegment(const CCVector3d& p, const CCVector3d& a, const CCVector3d& b)
	{
		const CCVector3d ab = b - a;
		const double abLengthSq = ab.dot(ab);
		double t = 0.0;
		if (abLengthSq > kDegenerateEpsilon)
		{
			t = (p - a).dot(ab) / abLengthSq;
			t = std::max(0.0, std::min(1.0, t));
		}
		const CCVector3d closest = a + ab * t;
		return (p - closest).norm();
	}

	//! Flat key for an (i,j) pair with i<j, for the relation lookup map in computeCornerPoints.
	inline uint64_t pairKey(int i, int j)
	{
		return (static_cast<uint64_t>(i) << 32) | static_cast<uint32_t>(j);
	}

	//! R10a: 2D convex hull (Andrew's monotone chain), CCW, first point not repeated at the
	//! end. Orientation-agnostic input; used only to rebuild a convex polygon after adding
	//! points in trimConvexPolygon()'s "extend" case, never to judge the *original* boundary's
	//! winding (Sutherland-Hodgman clipping preserves that directly instead).
	std::vector<Vec2> convexHull2D(std::vector<Vec2> points)
	{
		std::sort(points.begin(), points.end(), [](const Vec2& a, const Vec2& b) {
			if (std::fabs(a.x - b.x) > kDegenerateEpsilon)
			{
				return a.x < b.x;
			}
			return a.y < b.y;
		});
		points.erase(std::unique(points.begin(), points.end(),
		                        [](const Vec2& a, const Vec2& b) {
			                        return std::fabs(a.x - b.x) < kDegenerateEpsilon
			                               && std::fabs(a.y - b.y) < kDegenerateEpsilon;
		                        }),
		             points.end());

		const int n = static_cast<int>(points.size());
		if (n < 3)
		{
			return points;
		}

		auto crossOf = [](const Vec2& o, const Vec2& a, const Vec2& b) -> double {
			return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
		};

		std::vector<Vec2> hull(2 * n);
		int k = 0;
		for (int i = 0; i < n; ++i)
		{
			while (k >= 2 && crossOf(hull[k - 2], hull[k - 1], points[i]) <= 0)
			{
				--k;
			}
			hull[k++] = points[i];
		}
		const int lower = k + 1;
		for (int i = n - 2; i >= 0; --i)
		{
			while (k >= lower && crossOf(hull[k - 2], hull[k - 1], points[i]) <= 0)
			{
				--k;
			}
			hull[k++] = points[i];
		}
		hull.resize(static_cast<size_t>(k - 1)); // last point == first point
		return hull;
	}

	//! R11i (B21): Sutherland-Hodgman clip of a convex polygon (already in a plane's 2D frame)
	//! against the keep half-plane of the line (l0 + t*dir2, `dir2` unit): keep iff
	//! keepSign*cross2(dir2, p-l0) >= 0. Factored out of trimConvexPolygon()'s own crossing-case
	//! inline logic (left untouched there, R9a precedent) so expandConvexPolygonToPoint() can
	//! reuse the exact same clip math against an arbitrary number of stored prior constraints.
	bool clipPolygon2D(const std::vector<Vec2>& polygon2D, const Vec2& l0, const Vec2& dir2, double keepSign,
	                   std::vector<Vec2>& out, std::string* guardMessage,
	                   const RelationDiagnostics* diagnostics, const char* site)
	{
		auto signedSide = [&](const Vec2& p) -> double {
			return cross2(dir2, { p.x - l0.x, p.y - l0.y });
		};

		const size_t n = polygon2D.size();
		const size_t limit = guardLimit(n);
		size_t iterations = 0;
		out.clear();
		out.reserve(n + 2);
		for (size_t i = 0; i < n; ++i)
		{
			++iterations;
			if (iterations > limit)
			{
				const std::string message = makeGuardMessage(site, iterations, limit,
				                                            "polygonVertices=" + std::to_string(n));
				if (guardMessage)
				{
					*guardMessage = message;
				}
				if (diagnostics && diagnostics->log)
				{
					diagnostics->log(message);
				}
				out.clear();
				return false;
			}
			const Vec2& curr = polygon2D[i];
			const Vec2& next = polygon2D[(i + 1) % n];
			const double sCurr = signedSide(curr) * keepSign;
			const double sNext = signedSide(next) * keepSign;
			const bool currInside = sCurr >= -kExtensionEpsilon;
			const bool nextInside = sNext >= -kExtensionEpsilon;

			if (currInside)
			{
				out.push_back(curr);
			}
			if (currInside != nextInside)
			{
				const double denom = sCurr - sNext;
				if (std::fabs(denom) > kDegenerateEpsilon)
				{
					const double frac = sCurr / denom;
					out.push_back({ curr.x + frac * (next.x - curr.x), curr.y + frac * (next.y - curr.y) });
				}
			}
		}
		return true;
	}
}

namespace RelationEngine
{
	PlaneRelation computePairRelation(const PlanarSurface& a, const PlanarSurface& b,
	                                  const RelationParams& params)
	{
		PlaneRelation relation;

		CCVector3d n1 = a.normal;
		CCVector3d n2 = b.normal;
		n1.normalize();
		n2.normalize();

		// Orientation-free angle, folded to [0 deg, 90 deg].
		const double cosTheta = std::min(1.0, std::fabs(n1.dot(n2)));
		relation.angleDeg = std::acos(cosTheta) * 180.0 / kPi;

		if (relation.angleDeg <= params.parallelAngleToleranceDeg)
		{
			// Parallel or coplanar: distance per qFacets' formula min(|AB.N1|, |AB.N2|).
			const CCVector3d centerA = centroidOf(a.boundary);
			const CCVector3d centerB = centroidOf(b.boundary);
			const CCVector3d ab = centerB - centerA;
			relation.distance = std::min(std::fabs(ab.dot(n1)), std::fabs(ab.dot(n2)));
			relation.type = (relation.distance <= params.coplanarDistanceTolerance)
			                    ? RelationType::Coplanar
			                    : RelationType::Parallel;
			return relation;
		}

		relation.type = RelationType::Intersecting;
		relation.orthogonal = std::fabs(90.0 - relation.angleDeg) <= params.parallelAngleToleranceDeg;

		// Infinite intersection line: direction n1 x n2; anchor from the 2x2 system of the
		// two plane equations, solved in the { n1, n2 } basis.
		CCVector3d dir = n1.cross(n2);
		if (dir.norm() < kDegenerateEpsilon)
		{
			return relation; // numerically parallel after all -- no edge
		}
		dir.normalize();

		const double n12 = n1.dot(n2);
		const double det = 1.0 - n12 * n12;
		if (std::fabs(det) < kDegenerateEpsilon)
		{
			return relation;
		}
		// Normalize the plane constants to the normalized normals.
		const double d1 = a.d / a.normal.norm();
		const double d2 = b.d / b.normal.norm();
		const double alpha = (d1 - d2 * n12) / det;
		const double beta = (d2 - d1 * n12) / det;
		const CCVector3d linePoint = n1 * alpha + n2 * beta;

		const LineInterval intervalA = computeSurfaceInterval(a, linePoint, dir, params.proximityGate);
		const LineInterval intervalB = computeSurfaceInterval(b, linePoint, dir, params.proximityGate);
		if (!intervalA.valid || !intervalB.valid)
		{
			return relation;
		}

		const double tMin = std::max(intervalA.tMin, intervalB.tMin);
		const double tMax = std::min(intervalA.tMax, intervalB.tMax);
		const double length = tMax - tMin;
		if (length <= params.minEdgeLength)
		{
			return relation;
		}

		relation.hasEdge = true;
		relation.edgeStart = linePoint + dir * tMin;
		relation.edgeEnd = linePoint + dir * tMax;
		relation.edgeDirection = dir;
		relation.edgeLength = length;
		relation.clippedLength = length;
		return relation;
	}

	std::vector<PlaneRelation> computeRelations(const std::vector<PlanarSurface>& surfaces,
	                                            const RelationParams& params,
	                                            const std::vector<std::pair<int, int>>& excludePairs)
	{
		std::vector<PlaneRelation> relations;
		const size_t count = surfaces.size();
		if (count < 2)
		{
			return relations;
		}

		// R9h: pairs already represented by a manual/interactive edge are skipped entirely --
		// no relation entry is produced for them (not even a classify-only one).
		std::unordered_set<uint64_t> excluded;
		excluded.reserve(excludePairs.size());
		for (const std::pair<int, int>& pair : excludePairs)
		{
			excluded.insert(pairKey(std::min(pair.first, pair.second), std::max(pair.first, pair.second)));
		}

		// Cheap prefilter for the O(n^2) loop: axis-aligned bounding boxes, widened by the
		// proximity gate on both sides. If an edge exists, some point of each boundary lies
		// within the gate of a common line point, so the box gap is at most 2 * gate.
		struct Box
		{
			CCVector3d minCorner;
			CCVector3d maxCorner;
		};
		std::vector<Box> boxes(count);
		for (size_t i = 0; i < count; ++i)
		{
			Box& box = boxes[i];
			box.minCorner = CCVector3d(std::numeric_limits<double>::max(),
			                           std::numeric_limits<double>::max(),
			                           std::numeric_limits<double>::max());
			box.maxCorner = CCVector3d(std::numeric_limits<double>::lowest(),
			                           std::numeric_limits<double>::lowest(),
			                           std::numeric_limits<double>::lowest());
			for (const CCVector3d& p : surfaces[i].boundary)
			{
				for (int k = 0; k < 3; ++k)
				{
					box.minCorner.u[k] = std::min(box.minCorner.u[k], p.u[k]);
					box.maxCorner.u[k] = std::max(box.maxCorner.u[k], p.u[k]);
				}
			}
		}

		auto boxGap = [](const Box& a, const Box& b) -> double {
			double squared = 0.0;
			for (int k = 0; k < 3; ++k)
			{
				const double gap = std::max({ 0.0,
				                              a.minCorner.u[k] - b.maxCorner.u[k],
				                              b.minCorner.u[k] - a.maxCorner.u[k] });
				squared += gap * gap;
			}
			return std::sqrt(squared);
		};

		for (size_t i = 0; i + 1 < count; ++i)
		{
			for (size_t j = i + 1; j < count; ++j)
			{
				if (excluded.count(pairKey(static_cast<int>(i), static_cast<int>(j))) != 0)
				{
					continue;
				}

				PlaneRelation relation;
				if (boxGap(boxes[i], boxes[j]) > 2.0 * params.proximityGate)
				{
					// Too far apart for any real edge -- classify only (no clipping math).
					RelationParams classifyOnly = params;
					classifyOnly.proximityGate = -1.0; // no interval can pass the gate
					relation = computePairRelation(surfaces[i], surfaces[j], classifyOnly);
				}
				else
				{
					relation = computePairRelation(surfaces[i], surfaces[j], params);
				}
				relation.indexA = static_cast<int>(i);
				relation.indexB = static_cast<int>(j);
				relations.push_back(relation);
			}
		}

		return relations;
	}

	std::vector<CornerPoint> computeCornerPoints(const std::vector<PlanarSurface>& surfaces,
	                                             std::vector<PlaneRelation>& relations,
	                                             const RelationParams& params)
	{
		std::vector<CornerPoint> corners;
		const size_t count = surfaces.size();
		if (count < 3)
		{
			return corners;
		}

		// Lookup relations by (i,j), i<j -- computeRelations() produces exactly one entry per
		// pair, but we don't assume a specific ordering here (defensive against future callers
		// passing a filtered/reordered relations vector).
		std::unordered_map<uint64_t, size_t> relationByPair;
		relationByPair.reserve(relations.size());
		for (size_t r = 0; r < relations.size(); ++r)
		{
			relationByPair[pairKey(relations[r].indexA, relations[r].indexB)] = r;
		}

		// Stage 1: validated three-plane corner points.
		for (size_t i = 0; i + 2 < count; ++i)
		{
			CCVector3d nA = surfaces[i].normal;
			nA.normalize();

			for (size_t j = i + 1; j + 1 < count; ++j)
			{
				CCVector3d nB = surfaces[j].normal;
				nB.normalize();

				for (size_t k = j + 1; k < count; ++k)
				{
					CCVector3d nC = surfaces[k].normal;
					nC.normalize();

					// Gate 1: numeric non-degeneracy (also catches any two parallel normals
					// within the triple, since that makes two rows linearly dependent).
					const double det = nA.dot(nB.cross(nC));
					if (std::fabs(det) < kCornerDegenerateDetThreshold)
					{
						continue;
					}

					// Gate 2: topological plausibility -- at least 2 of the 3 pairs must have
					// a real edge (proof of actual surface contact). Deliberately not gated on
					// polygon proximity: the use case is exactly the corner *beyond*
					// incompletely grown polygons.
					const auto itAB = relationByPair.find(pairKey(static_cast<int>(i), static_cast<int>(j)));
					const auto itAC = relationByPair.find(pairKey(static_cast<int>(i), static_cast<int>(k)));
					const auto itBC = relationByPair.find(pairKey(static_cast<int>(j), static_cast<int>(k)));
					const bool hasAB = itAB != relationByPair.end() && relations[itAB->second].hasEdge;
					const bool hasAC = itAC != relationByPair.end() && relations[itAC->second].hasEdge;
					const bool hasBC = itBC != relationByPair.end() && relations[itBC->second].hasEdge;
					const int edgeCount = (hasAB ? 1 : 0) + (hasAC ? 1 : 0) + (hasBC ? 1 : 0);
					if (edgeCount < 2)
					{
						continue;
					}

					// Three-plane intersection point (Cramer's rule via cross products),
					// following the same equation convention as PlanarSurface::d
					// (normal . x = d).
					const double dA = surfaces[i].d;
					const double dB = surfaces[j].d;
					const double dC = surfaces[k].d;
					const CCVector3d position =
					    (nB.cross(nC) * dA + nC.cross(nA) * dB + nA.cross(nB) * dC) / det;

					// Gate 3: distance sanity against every existing edge of this triple.
					bool withinDistance = true;
					if (hasAB)
					{
						const PlaneRelation& r = relations[itAB->second];
						withinDistance &= distancePointToSegment(position, r.edgeStart, r.edgeEnd) <= params.maxCornerDistance;
					}
					if (hasAC)
					{
						const PlaneRelation& r = relations[itAC->second];
						withinDistance &= distancePointToSegment(position, r.edgeStart, r.edgeEnd) <= params.maxCornerDistance;
					}
					if (hasBC)
					{
						const PlaneRelation& r = relations[itBC->second];
						withinDistance &= distancePointToSegment(position, r.edgeStart, r.edgeEnd) <= params.maxCornerDistance;
					}
					if (!withinDistance)
					{
						continue;
					}

					CornerPoint corner;
					corner.position = position;
					corner.indexA = static_cast<int>(i);
					corner.indexB = static_cast<int>(j);
					corner.indexC = static_cast<int>(k);
					corner.edgeCount = edgeCount;
					corners.push_back(corner);
				}
			}
		}

		// Gate 4 (R7): shadowing. A candidate that lies beyond a given end of one of its
		// triple's real edges is rejected if a *nearer* gate-1..3 candidate lies beyond that
		// same end -- unless the candidate falls inside the edge's clipped interval (T-junction
		// contact, e.g. E8), which is always admissible regardless of other candidates on that
		// line. Accepted only if admissible on every real edge of the triple (AND). Single pass
		// over the fixed candidate set from stage 1 above -- rejecting a shadowed candidate
		// could in theory free one further behind it, but a fixpoint iteration is deliberately
		// not implemented until a real scene forces it (M2 simplification).
		{
			std::vector<bool> admissible(corners.size(), true);

			for (const auto& entry : relationByPair)
			{
				const PlaneRelation& r = relations[entry.second];
				if (!r.hasEdge)
				{
					continue;
				}

				std::vector<size_t> beyondStart;
				std::vector<size_t> beyondEnd;
				for (size_t c = 0; c < corners.size(); ++c)
				{
					const CornerPoint& corner = corners[c];
					const bool referencesPair =
					    (corner.indexA == r.indexA || corner.indexB == r.indexA || corner.indexC == r.indexA)
					    && (corner.indexA == r.indexB || corner.indexB == r.indexB || corner.indexC == r.indexB);
					if (!referencesPair)
					{
						continue;
					}

					const double t = (corner.position - r.edgeStart).dot(r.edgeDirection);
					if (t < -kExtensionEpsilon)
					{
						beyondStart.push_back(c);
					}
					else if (t > r.edgeLength + kExtensionEpsilon)
					{
						beyondEnd.push_back(c);
					}
					// else: inside the clipped interval -- T-junction case, always admissible.
				}

				auto rejectAllButNearest = [&](const std::vector<size_t>& group, bool towardStart) {
					if (group.size() <= 1)
					{
						return;
					}
					size_t bestIdx = group.front();
					double bestT = (corners[bestIdx].position - r.edgeStart).dot(r.edgeDirection);
					for (size_t idx : group)
					{
						const double t = (corners[idx].position - r.edgeStart).dot(r.edgeDirection);
						if (towardStart ? (t > bestT) : (t < bestT))
						{
							bestT = t;
							bestIdx = idx;
						}
					}
					for (size_t idx : group)
					{
						if (idx != bestIdx)
						{
							admissible[idx] = false;
						}
					}
				};
				rejectAllButNearest(beyondStart, true);
				rejectAllButNearest(beyondEnd, false);
			}

			std::vector<CornerPoint> acceptedCorners;
			acceptedCorners.reserve(corners.size());
			for (size_t c = 0; c < corners.size(); ++c)
			{
				if (admissible[c])
				{
					acceptedCorners.push_back(corners[c]);
				}
			}
			corners = std::move(acceptedCorners);
		}

		// Stage 2: extend each intersecting edge outward to the nearest accepted corner
		// beyond either end. Never shortens (a corner within the interval is a no-op).
		if (params.extendEdges)
		{
			for (PlaneRelation& relation : relations)
			{
				if (!relation.hasEdge)
				{
					continue;
				}

				bool extendStart = false;
				double bestStartT = 0.0;
				bool extendEnd = false;
				double bestEndT = relation.edgeLength;

				for (const CornerPoint& corner : corners)
				{
					const bool referencesPair =
					    (corner.indexA == relation.indexA || corner.indexB == relation.indexA || corner.indexC == relation.indexA)
					    && (corner.indexA == relation.indexB || corner.indexB == relation.indexB || corner.indexC == relation.indexB);
					if (!referencesPair)
					{
						continue;
					}

					// Corner points lie exactly on this pair's intersection line by
					// construction, so a direct projection onto edgeDirection is exact.
					const double t = (corner.position - relation.edgeStart).dot(relation.edgeDirection);
					if (t < -kExtensionEpsilon)
					{
						if (!extendStart || t > bestStartT)
						{
							bestStartT = t;
							extendStart = true;
						}
					}
					else if (t > relation.edgeLength + kExtensionEpsilon)
					{
						if (!extendEnd || t < bestEndT)
						{
							bestEndT = t;
							extendEnd = true;
						}
					}
				}

				if (extendStart || extendEnd)
				{
					const CCVector3d originalStart = relation.edgeStart;
					const CCVector3d dir = relation.edgeDirection;
					if (extendStart)
					{
						relation.edgeStart = originalStart + dir * bestStartT;
						relation.extendedStart = true;
					}
					if (extendEnd)
					{
						relation.edgeEnd = originalStart + dir * bestEndT;
						relation.extendedEnd = true;
					}
					relation.edgeLength = (relation.edgeEnd - relation.edgeStart).norm();
				}
			}
		}

		return corners;
	}

	ForcedEdgeResult computeForcedEdge(const PlanarSurface& a, const PlanarSurface& b,
	                                   const RelationParams& params)
	{
		ForcedEdgeResult result;

		CCVector3d n1 = a.normal;
		CCVector3d n2 = b.normal;
		n1.normalize();
		n2.normalize();

		const double cosTheta = std::min(1.0, std::fabs(n1.dot(n2)));
		const double angleDeg = std::acos(cosTheta) * 180.0 / kPi;
		if (angleDeg <= params.parallelAngleToleranceDeg)
		{
			// Parallel/coplanar -- no intersection line, nothing to force.
			return result;
		}

		CCVector3d dir = n1.cross(n2);
		if (dir.norm() < kDegenerateEpsilon)
		{
			return result; // numerically parallel after all
		}
		dir.normalize();

		const double n12 = n1.dot(n2);
		const double det = 1.0 - n12 * n12;
		if (std::fabs(det) < kDegenerateEpsilon)
		{
			return result;
		}
		const double d1 = a.d / a.normal.norm();
		const double d2 = b.d / b.normal.norm();
		const double alpha = (d1 - d2 * n12) / det;
		const double beta = (d2 - d1 * n12) / det;
		const CCVector3d linePoint = n1 * alpha + n2 * beta;

		// Interval = union of both boundaries' vertex projections onto the line (not their
		// M1-clipped intersection, and no proximity gate) -- the edge spans both surfaces,
		// including any gap between them.
		double tMin = std::numeric_limits<double>::max();
		double tMax = std::numeric_limits<double>::lowest();
		for (const std::vector<CCVector3d>* boundary : { &a.boundary, &b.boundary })
		{
			for (const CCVector3d& p : *boundary)
			{
				const double t = (p - linePoint).dot(dir);
				tMin = std::min(tMin, t);
				tMax = std::max(tMax, t);
			}
		}

		PlaneRelation relation;
		relation.type = RelationType::Intersecting;
		relation.angleDeg = angleDeg;
		relation.orthogonal = std::fabs(90.0 - angleDeg) <= params.parallelAngleToleranceDeg;
		relation.hasEdge = true;
		relation.edgeStart = linePoint + dir * tMin;
		relation.edgeEnd = linePoint + dir * tMax;
		relation.edgeDirection = dir;
		relation.edgeLength = tMax - tMin;
		relation.clippedLength = relation.edgeLength; // no separate clipping stage here
		relation.forced = true;

		result.reason = ForcedEdgeReason::Success;
		result.relation = relation;
		return result;
	}

	TrimResult trimConvexPolygon(const PlanarSurface& target, const PlanarSurface& cutter,
	                             const CCVector3d& keepPoint, const RelationParams& params)
	{
		TrimResult result;

		if (target.boundary.size() < 3)
		{
			return result; // nothing to trim; reported as Parallel (default), see header doc
		}

		CCVector3d nTarget = target.normal;
		CCVector3d nCutter = cutter.normal;
		nTarget.normalize();
		nCutter.normalize();

		// Same quasi-parallel gate as computePairRelation()/computeForcedEdge() (deliberately
		// duplicated rather than factored out, per the R9a precedent -- see projectPlan.md
		// Abschnitt 3, "bewusst keine Refaktorierung").
		const double cosTheta = std::min(1.0, std::fabs(nTarget.dot(nCutter)));
		const double angleDeg = std::acos(cosTheta) * 180.0 / kPi;
		if (angleDeg <= params.parallelAngleToleranceDeg)
		{
			result.status = TrimStatus::Parallel;
			return result;
		}

		CCVector3d dir = nTarget.cross(nCutter);
		if (dir.norm() < kDegenerateEpsilon)
		{
			result.status = TrimStatus::Parallel;
			return result;
		}
		dir.normalize();

		const double n12 = nTarget.dot(nCutter);
		const double det = 1.0 - n12 * n12;
		if (std::fabs(det) < kDegenerateEpsilon)
		{
			result.status = TrimStatus::Parallel;
			return result;
		}
		const double d1 = target.d / target.normal.norm();
		const double d2 = cutter.d / cutter.normal.norm();
		const double alpha = (d1 - d2 * n12) / det;
		const double beta = (d2 - d1 * n12) / det;
		const CCVector3d linePoint = nTarget * alpha + nCutter * beta;

		// In-plane 2D frame of the target surface (same pattern as computeSurfaceInterval()).
		CCVector3d u;
		CCVector3d v;
		buildPlaneFrame(target.normal, u, v);
		const CCVector3d origin = centroidOf(target.boundary);

		auto to2D = [&](const CCVector3d& p) -> Vec2 {
			const CCVector3d rel = p - origin;
			return { rel.dot(u), rel.dot(v) };
		};
		auto to3D = [&](const Vec2& p) -> CCVector3d {
			return origin + u * p.x + v * p.y;
		};

		// Project the line anchor onto the target plane (exact even if the 2x2 solve's anchor
		// is slightly off-plane).
		const double anchorOffset = target.normal.dot(linePoint) - target.d;
		const CCVector3d anchorOnPlane = linePoint - target.normal * anchorOffset;
		const Vec2 l0 = to2D(anchorOnPlane);
		Vec2 dir2 = { dir.dot(u), dir.dot(v) };
		const double dir2Norm = std::sqrt(dot2(dir2, dir2));
		if (dir2Norm < kDegenerateEpsilon)
		{
			result.status = TrimStatus::Parallel;
			return result;
		}
		dir2.x /= dir2Norm;
		dir2.y /= dir2Norm;

		auto signedSide = [&](const Vec2& p) -> double {
			return cross2(dir2, { p.x - l0.x, p.y - l0.y });
		};
		auto tOf = [&](const Vec2& p) -> double {
			return dot2(dir2, { p.x - l0.x, p.y - l0.y });
		};
		auto lineToPoint = [&](double t) -> Vec2 {
			return { l0.x + t * dir2.x, l0.y + t * dir2.y };
		};

		// keepPoint's side decides which half-plane survives. Reuses kExtensionEpsilon (the
		// existing "is this exactly on the boundary" tolerance, in the same real-world length
		// units) for the "exactly on the line" ambiguous case.
		const double keepOffset = target.normal.dot(keepPoint) - target.d;
		const CCVector3d keepOnPlane = keepPoint - target.normal * keepOffset;
		const Vec2 keep2D = to2D(keepOnPlane);
		const double keepSide = signedSide(keep2D);
		if (std::fabs(keepSide) < kExtensionEpsilon)
		{
			result.status = TrimStatus::AmbiguousSide;
			return result;
		}
		const double keepSign = (keepSide > 0.0) ? 1.0 : -1.0;

		std::vector<Vec2> polygon2D;
		polygon2D.reserve(target.boundary.size());
		for (const CCVector3d& p : target.boundary)
		{
			polygon2D.push_back(to2D(p));
		}

		double minSigned = std::numeric_limits<double>::max();
		double maxSigned = std::numeric_limits<double>::lowest();
		for (const Vec2& p : polygon2D)
		{
			const double s = signedSide(p) * keepSign;
			minSigned = std::min(minSigned, s);
			maxSigned = std::max(maxSigned, s);
		}

		std::vector<Vec2> resultPolygon2D;
		std::vector<Vec2> contactPoints2D;

		if (minSigned < -kExtensionEpsilon && maxSigned > kExtensionEpsilon)
		{
			// Case (a): the line crosses the polygon -- Sutherland-Hodgman clip against the
			// keep half-plane (keepSign * signedSide(p) >= 0). Convex stays convex; the
			// contact segment is exactly the new edge created on the line.
			const size_t n = polygon2D.size();
			for (size_t i = 0; i < n; ++i)
			{
				const Vec2& curr = polygon2D[i];
				const Vec2& next = polygon2D[(i + 1) % n];
				const double sCurr = signedSide(curr) * keepSign;
				const double sNext = signedSide(next) * keepSign;
				const bool currInside = sCurr >= -kExtensionEpsilon;
				const bool nextInside = sNext >= -kExtensionEpsilon;

				if (currInside)
				{
					resultPolygon2D.push_back(curr);
				}
				if (currInside != nextInside)
				{
					const double denom = sCurr - sNext;
					if (std::fabs(denom) > kDegenerateEpsilon)
					{
						const double frac = sCurr / denom;
						const Vec2 crossPoint = { curr.x + frac * (next.x - curr.x),
						                         curr.y + frac * (next.y - curr.y) };
						resultPolygon2D.push_back(crossPoint);
						contactPoints2D.push_back(crossPoint);
					}
				}
			}
		}
		else if (minSigned >= -kExtensionEpsilon)
		{
			// Case (b): the polygon lies entirely on the keep side, the line is beyond it --
			// extend (see projectPlan.md R10-Vorentscheidungen "Verlaengern"). The two
			// direction-extremal boundary points are projected onto the line; the new polygon
			// is the convex hull of the original boundary plus those two projections.
			double tMin = std::numeric_limits<double>::max();
			double tMax = std::numeric_limits<double>::lowest();
			for (const Vec2& p : polygon2D)
			{
				const double t = tOf(p);
				tMin = std::min(tMin, t);
				tMax = std::max(tMax, t);
			}
			const Vec2 projMin = lineToPoint(tMin);
			const Vec2 projMax = lineToPoint(tMax);
			contactPoints2D.push_back(projMin);
			contactPoints2D.push_back(projMax);

			std::vector<Vec2> hullInput = polygon2D;
			hullInput.push_back(projMin);
			hullInput.push_back(projMax);
			resultPolygon2D = convexHull2D(hullInput);
		}
		else
		{
			// Case (c): the polygon lies entirely on the discard side -- refuse, never
			// silently vanish the surface.
			result.status = TrimStatus::WouldVanish;
			return result;
		}

		// Drop near-duplicate consecutive/wrap-around vertices (numeric noise, e.g. the line
		// grazing a single corner). A degenerate result (< 3 distinct vertices, or fewer than
		// 2 contact points) is treated the same as TrimStatus::WouldVanish -- documented R10a
		// simplification: nothing geometrically meaningful survives either way.
		std::vector<Vec2> cleaned;
		cleaned.reserve(resultPolygon2D.size());
		for (const Vec2& p : resultPolygon2D)
		{
			if (cleaned.empty() || (p.x - cleaned.back().x) * (p.x - cleaned.back().x)
			                           + (p.y - cleaned.back().y) * (p.y - cleaned.back().y)
			                           > kExtensionEpsilon * kExtensionEpsilon)
			{
				cleaned.push_back(p);
			}
		}
		if (cleaned.size() >= 2)
		{
			const double dx = cleaned.back().x - cleaned.front().x;
			const double dy = cleaned.back().y - cleaned.front().y;
			if (dx * dx + dy * dy <= kExtensionEpsilon * kExtensionEpsilon)
			{
				cleaned.pop_back();
			}
		}
		if (cleaned.size() < 3 || contactPoints2D.size() < 2)
		{
			result.status = TrimStatus::WouldVanish;
			return result;
		}

		result.status = TrimStatus::Success;
		result.polygon.reserve(cleaned.size());
		for (const Vec2& p : cleaned)
		{
			result.polygon.push_back(to3D(p));
		}

		// Contact segment ordered by line parameter (Start = smaller t, End = larger),
		// consistent with the edgeStart/edgeEnd convention used elsewhere in this file.
		double contactTMin = std::numeric_limits<double>::max();
		double contactTMax = std::numeric_limits<double>::lowest();
		Vec2 contactAtMin = contactPoints2D.front();
		Vec2 contactAtMax = contactPoints2D.front();
		for (const Vec2& p : contactPoints2D)
		{
			const double t = tOf(p);
			if (t < contactTMin)
			{
				contactTMin = t;
				contactAtMin = p;
			}
			if (t > contactTMax)
			{
				contactTMax = t;
				contactAtMax = p;
			}
		}
		result.contactStart = to3D(contactAtMin);
		result.contactEnd = to3D(contactAtMax);

		return result;
	}

	bool computeThreePlaneCorner(const PlanarSurface& a, const PlanarSurface& b, const PlanarSurface& c,
	                             CCVector3d& outCorner)
	{
		CCVector3d nA = a.normal;
		CCVector3d nB = b.normal;
		CCVector3d nC = c.normal;
		nA.normalize();
		nB.normalize();
		nC.normalize();

		// Same Gate 1 as computeCornerPoints() Stage 1: catches both two quasi-parallel
		// normals within the triple (linearly dependent rows) and three merely coplanar
		// normals (e.g. three planes sharing a common line, "book pages") in one threshold.
		const double det = nA.dot(nB.cross(nC));
		if (std::fabs(det) < kCornerDegenerateDetThreshold)
		{
			return false;
		}

		// Three-plane intersection point (Cramer's rule via cross products), same equation
		// convention as PlanarSurface::d (normal . x = d) and computeCornerPoints() Stage 1.
		outCorner = (nB.cross(nC) * a.d + nC.cross(nA) * b.d + nA.cross(nB) * c.d) / det;
		return true;
	}

	ExpandToPointResult expandConvexPolygonToPoint(const std::vector<CCVector3d>& polygon,
	                                               const CCVector3d& normal, double d,
	                                               const CCVector3d& point,
	                                               const std::vector<TrimConstraint>& constraints,
	                                               const RelationDiagnostics* diagnostics)
	{
		ExpandToPointResult result;
		if (polygon.size() < 3)
		{
			result.polygon = polygon;
			return result;
		}

		CCVector3d n = normal;
		n.normalize();

		// R11k (design revised, replaces R11i's atomic refusal): split constraints into those
		// `point` respects (still clipped against below, exactly as R11i did) and those it
		// violates (overridden -- excluded from the clip, reported back so the caller can build
		// a status message/console line and strip them from the resulting facet's own chain).
		std::vector<TrimConstraint> respectedConstraints;
		respectedConstraints.reserve(constraints.size());
		for (const TrimConstraint& c : constraints)
		{
			const double cNorm = c.normal.norm();
			if (cNorm < kDegenerateEpsilon)
			{
				continue;
			}
			if ((c.normal.dot(point) - c.d) / cNorm < -kExtensionEpsilon)
			{
				result.overriddenConstraints.push_back(c);
			}
			else
			{
				respectedConstraints.push_back(c);
			}
		}

		CCVector3d u;
		CCVector3d v;
		buildPlaneFrame(n, u, v);
		const CCVector3d origin = centroidOf(polygon);

		auto to2D = [&](const CCVector3d& p) -> Vec2 {
			const CCVector3d rel = p - origin;
			return { rel.dot(u), rel.dot(v) };
		};
		auto to3D = [&](const Vec2& p) -> CCVector3d {
			return origin + u * p.x + v * p.y;
		};

		// Project the point onto this plane -- tolerates small off-plane noise (a three-plane
		// corner point lies on this plane by construction, but not necessarily to the last bit).
		const double offset = n.dot(point) - d;
		const CCVector3d pointOnPlane = point - n * offset;

		std::vector<Vec2> hullInput;
		hullInput.reserve(polygon.size() + 1);
		for (const CCVector3d& p : polygon)
		{
			hullInput.push_back(to2D(p));
		}
		hullInput.push_back(to2D(pointOnPlane));

		std::vector<Vec2> hull = convexHull2D(hullInput);

		// R11i (B21) / R11k: clip the expanded hull back against every RESPECTED prior constraint
		// (overridden ones already excluded above), restricted to THIS plane -- hull(polygon +
		// point) alone can reach across a constraint's line on the side AWAY from `point`
		// (nothing in the hull construction itself prevents that).
		const size_t constraintLimit = guardLimit(respectedConstraints.size());
		size_t constraintIterations = 0;
		for (const TrimConstraint& c : respectedConstraints)
		{
			++constraintIterations;
			if (constraintIterations > constraintLimit)
			{
				result.status = ExpandStatus::GuardTripped;
				result.polygon.clear();
				result.guardMessage = makeGuardMessage("expandConvexPolygonToPoint.constraintLoop",
				                                       constraintIterations, constraintLimit,
				                                       "constraints=" + std::to_string(respectedConstraints.size())
				                                       + ", hullVertices=" + std::to_string(hull.size()));
				if (diagnostics && diagnostics->log)
				{
					diagnostics->log(result.guardMessage);
				}
				return result;
			}
			if (hull.size() < 3)
			{
				break;
			}
			CCVector3d cn = c.normal;
			const double cNorm = cn.norm();
			if (cNorm < kDegenerateEpsilon)
			{
				continue;
			}
			cn /= cNorm;
			const double cd = c.d / cNorm;

			CCVector3d dir = n.cross(cn);
			if (dir.norm() < kDegenerateEpsilon)
			{
				continue; // constraint plane (near-)parallel to this plane -- no line to clip against here
			}
			dir.normalize();

			const double n12 = n.dot(cn);
			const double det = 1.0 - n12 * n12;
			if (std::fabs(det) < kDegenerateEpsilon)
			{
				continue;
			}
			const double alpha = (d - cd * n12) / det;
			const double beta = (cd - d * n12) / det;
			const CCVector3d linePoint = n * alpha + cn * beta;

			const double anchorOffset = n.dot(linePoint) - d;
			const CCVector3d anchorOnPlane = linePoint - n * anchorOffset;
			const Vec2 l0 = to2D(anchorOnPlane);
			Vec2 dir2 = { dir.dot(u), dir.dot(v) };
			const double dir2Norm = std::sqrt(dot2(dir2, dir2));
			if (dir2Norm < kDegenerateEpsilon)
			{
				continue;
			}
			dir2.x /= dir2Norm;
			dir2.y /= dir2Norm;

			// Which local sign corresponds to the constraint's keep side: evaluate a point one
			// unit off the line, perpendicular to dir2 (cross2(dir2, perp) == +1 for unit dir2),
			// against the constraint's own (global) plane equation.
			const Vec2 perp = { -dir2.y, dir2.x };
			const Vec2 testLocal = { l0.x + perp.x, l0.y + perp.y };
			const CCVector3d testGlobal = to3D(testLocal);
			const double keepSign = (cn.dot(testGlobal) - cd >= 0.0) ? 1.0 : -1.0;

			std::vector<Vec2> clippedHull;
			if (!clipPolygon2D(hull, l0, dir2, keepSign, clippedHull, &result.guardMessage, diagnostics,
			                   "clipPolygon2D(expandConvexPolygonToPoint)"))
			{
				result.status = ExpandStatus::GuardTripped;
				result.polygon.clear();
				return result;
			}
			hull = std::move(clippedHull);
		}

		result.polygon.reserve(hull.size());
		for (const Vec2& p : hull)
		{
			result.polygon.push_back(to3D(p));
		}
		return result;
	}

	ApplyConstraintsResult applyTrimConstraints(const std::vector<CCVector3d>& polygon,
	                                            const CCVector3d& normal, double d,
	                                            const std::vector<TrimConstraint>& constraints,
	                                            const RelationDiagnostics* diagnostics)
	{
		ApplyConstraintsResult result;
		if (polygon.size() < 3)
		{
			result.status = ApplyConstraintsStatus::Empty;
			return result;
		}

		CCVector3d n = normal;
		n.normalize();

		CCVector3d u;
		CCVector3d v;
		buildPlaneFrame(n, u, v);
		const CCVector3d origin = centroidOf(polygon);

		auto to2D = [&](const CCVector3d& p) -> Vec2 {
			const CCVector3d rel = p - origin;
			return { rel.dot(u), rel.dot(v) };
		};
		auto to3D = [&](const Vec2& p) -> CCVector3d {
			return origin + u * p.x + v * p.y;
		};

		std::vector<Vec2> clipped;
		clipped.reserve(polygon.size());
		for (const CCVector3d& p : polygon)
		{
			clipped.push_back(to2D(p));
		}

		// Same per-constraint clip loop as expandConvexPolygonToPoint()'s own constraint pass
		// (duplicated rather than shared, R9a precedent) -- restricted to THIS plane, one
		// Sutherland-Hodgman pass per constraint.
		const size_t constraintLimit = guardLimit(constraints.size());
		size_t constraintIterations = 0;
		for (const TrimConstraint& c : constraints)
		{
			++constraintIterations;
			if (constraintIterations > constraintLimit)
			{
				result.status = ApplyConstraintsStatus::GuardTripped;
				result.polygon.clear();
				result.guardMessage = makeGuardMessage("applyTrimConstraints.constraintLoop",
				                                       constraintIterations, constraintLimit,
				                                       "constraints=" + std::to_string(constraints.size())
				                                       + ", polygonVertices=" + std::to_string(clipped.size()));
				if (diagnostics && diagnostics->log)
				{
					diagnostics->log(result.guardMessage);
				}
				return result;
			}
			if (clipped.size() < 3)
			{
				break;
			}
			CCVector3d cn = c.normal;
			const double cNorm = cn.norm();
			if (cNorm < kDegenerateEpsilon)
			{
				continue;
			}
			cn /= cNorm;
			const double cd = c.d / cNorm;

			CCVector3d dir = n.cross(cn);
			if (dir.norm() < kDegenerateEpsilon)
			{
				continue; // constraint plane (near-)parallel to this plane -- no line to clip against here
			}
			dir.normalize();

			const double n12 = n.dot(cn);
			const double det = 1.0 - n12 * n12;
			if (std::fabs(det) < kDegenerateEpsilon)
			{
				continue;
			}
			const double alpha = (d - cd * n12) / det;
			const double beta = (cd - d * n12) / det;
			const CCVector3d linePoint = n * alpha + cn * beta;

			const double anchorOffset = n.dot(linePoint) - d;
			const CCVector3d anchorOnPlane = linePoint - n * anchorOffset;
			const Vec2 l0 = to2D(anchorOnPlane);
			Vec2 dir2 = { dir.dot(u), dir.dot(v) };
			const double dir2Norm = std::sqrt(dot2(dir2, dir2));
			if (dir2Norm < kDegenerateEpsilon)
			{
				continue;
			}
			dir2.x /= dir2Norm;
			dir2.y /= dir2Norm;

			// Which local sign corresponds to the constraint's keep side (same technique as
			// expandConvexPolygonToPoint()): evaluate a point one unit off the line,
			// perpendicular to dir2, against the constraint's own (global) plane equation.
			const Vec2 perp = { -dir2.y, dir2.x };
			const Vec2 testLocal = { l0.x + perp.x, l0.y + perp.y };
			const CCVector3d testGlobal = to3D(testLocal);
			const double keepSign = (cn.dot(testGlobal) - cd >= 0.0) ? 1.0 : -1.0;

			std::vector<Vec2> clippedNext;
			if (!clipPolygon2D(clipped, l0, dir2, keepSign, clippedNext, &result.guardMessage, diagnostics,
			                   "clipPolygon2D(applyTrimConstraints)"))
			{
				result.status = ApplyConstraintsStatus::GuardTripped;
				result.polygon.clear();
				return result;
			}
			clipped = std::move(clippedNext);
		}

		// Drop near-duplicate consecutive/wrap-around vertices, same cleanup as
		// trimConvexPolygon()'s own post-clip pass.
		std::vector<Vec2> cleaned;
		cleaned.reserve(clipped.size());
		for (const Vec2& p : clipped)
		{
			if (cleaned.empty() || (p.x - cleaned.back().x) * (p.x - cleaned.back().x)
			                           + (p.y - cleaned.back().y) * (p.y - cleaned.back().y)
			                           > kExtensionEpsilon * kExtensionEpsilon)
			{
				cleaned.push_back(p);
			}
		}
		if (cleaned.size() >= 2)
		{
			const double dx = cleaned.back().x - cleaned.front().x;
			const double dy = cleaned.back().y - cleaned.front().y;
			if (dx * dx + dy * dy <= kExtensionEpsilon * kExtensionEpsilon)
			{
				cleaned.pop_back();
			}
		}
		if (cleaned.size() < 3)
		{
			result.status = ApplyConstraintsStatus::Empty;
			return result;
		}

		result.status = ApplyConstraintsStatus::Success;
		result.polygon.reserve(cleaned.size());
		for (const Vec2& p : cleaned)
		{
			result.polygon.push_back(to3D(p));
		}
		return result;
	}

	bool isPointInsideConvexPolygon(const CCVector3d& point, const std::vector<CCVector3d>& polygon3D,
	                                double tolerance)
	{
		CCVector3d normal;
		if (!computeNewellNormal(polygon3D, normal))
		{
			return false;
		}

		CCVector3d u;
		CCVector3d v;
		buildPlaneFrame(normal, u, v);
		const CCVector3d origin = centroidOf(polygon3D);

		auto to2D = [&](const CCVector3d& p) -> Vec2 {
			const CCVector3d rel = p - origin;
			return { rel.dot(u), rel.dot(v) };
		};

		// Project `point` onto the polygon's plane first -- only the lateral position is judged,
		// the plane-normal distance is deliberately not part of this test (see header doc comment).
		const double planeD = normal.dot(origin);
		const double offset = normal.dot(point) - planeD;
		const CCVector3d pointOnPlane = point - normal * offset;
		const Vec2 p2 = to2D(pointOnPlane);

		// Same per-edge cross2 sign test clipPolygon2D() uses, but self-contained: the polygon's
		// own winding is unknown/orientation-free (facets are stored without a fixed CW/CCW
		// convention, same as elsewhere in this file), so instead of assuming a keepSign, each
		// edge's sign is checked for internal consistency against the polygon's own centroid
		// (2D-projected origin is (0,0) by construction), which is guaranteed to lie strictly
		// inside a non-degenerate convex polygon.
		const size_t n = polygon3D.size();
		for (size_t i = 0; i < n; ++i)
		{
			const Vec2 e0 = to2D(polygon3D[i]);
			const Vec2 e1 = to2D(polygon3D[(i + 1) % n]);
			const Vec2 edge = { e1.x - e0.x, e1.y - e0.y };
			const double edgeLengthSq = dot2(edge, edge);
			if (edgeLengthSq < kDegenerateEpsilon)
			{
				continue; // zero-length edge (duplicate vertex) -- no constraint to test.
			}

			// Centroid side, as a sign (+1/-1); the centroid is exactly on the line only for a
			// degenerate (collinear/zero-area) polygon, which computeNewellNormal() already
			// rejected above, so centroidSide is expected to be well away from zero here.
			const Vec2 toCentroid = { -e0.x, -e0.y };
			const double centroidSide = cross2(edge, toCentroid);
			const double keepSign = (centroidSide >= 0.0) ? 1.0 : -1.0;

			const Vec2 toPoint = { p2.x - e0.x, p2.y - e0.y };
			const double side = cross2(edge, toPoint) * keepSign;
			// Normalize by edge length so `tolerance` is a real distance in the polygon's plane,
			// not an area-like cross-product magnitude that scales with edge length.
			const double distance = side / std::sqrt(edgeLengthSq);
			if (distance < -tolerance)
			{
				return false;
			}
		}
		return true;
	}

	bool intersectRayWithPlane(const CCVector3d& rayOrigin, const CCVector3d& rayDirection,
	                          const CCVector3d& normal, double d, CCVector3d& outPoint)
	{
		CCVector3d unitNormal = normal;
		const double normalLength = unitNormal.norm();
		if (normalLength < kDegenerateEpsilon)
		{
			return false; // degenerate plane, nothing to intersect against
		}
		unitNormal /= normalLength;
		// `d` was expressed against the ORIGINAL (possibly non-unit) `normal` -- rescale it the
		// same way so normal.x = d still holds for the now-unit normal.
		const double unitD = d / normalLength;

		const double denom = unitNormal.dot(rayDirection);
		if (std::abs(denom) < kDegenerateEpsilon)
		{
			return false; // ray (quasi-)parallel to the plane -- no (unique) intersection
		}

		const double t = (unitD - unitNormal.dot(rayOrigin)) / denom;
		outPoint = rayOrigin + rayDirection * t;
		return true;
	}

	CCVector3d orientNormalTowardViewer(const CCVector3d& normal, const CCVector3d& pointOnPlane,
	                                    const CCVector3d& viewerPosition)
	{
		const double normalLength = normal.norm();
		if (normalLength < kDegenerateEpsilon)
		{
			return normal; // degenerate -- nothing sensible to flip
		}
		const CCVector3d unitNormal = normal * (1.0 / normalLength);
		const CCVector3d towardViewer = viewerPosition - pointOnPlane;
		return (unitNormal.dot(towardViewer) >= 0.0) ? unitNormal : -unitNormal;
	}
}
