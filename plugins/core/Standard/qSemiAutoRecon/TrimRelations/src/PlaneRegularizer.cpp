#include "../include/PlaneRegularizer.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr double kPi = 3.14159265358979323846;
	//! Guard against degenerate/near-zero vectors (mirrors RelationEngine.cpp's own
	//! kDegenerateEpsilon precedent, same order of magnitude).
	constexpr double kDegenerateEpsilon = 1e-12;

	double radToDeg(double rad)
	{
		return rad * 180.0 / kPi;
	}

	double degToRad(double deg)
	{
		return deg * kPi / 180.0;
	}

	//! Angle in degrees between two vectors ASSUMED unit -- clamped against acos()'s domain so
	//! floating-point overshoot at exactly parallel/antiparallel never produces a NaN.
	double angleBetweenUnitDeg(const CCVector3d& a, const CCVector3d& b)
	{
		double d = a.dot(b);
		d = std::max(-1.0, std::min(1.0, d));
		return radToDeg(std::acos(d));
	}

	//! Rodrigues' rotation formula: rotates `v` by `angleRad` about the unit axis `axis` (right-hand
	//! rule).
	CCVector3d rotateVectorAroundAxis(const CCVector3d& v, const CCVector3d& axis, double angleRad)
	{
		const double c = std::cos(angleRad);
		const double s = std::sin(angleRad);
		return v * c + axis.cross(v) * s + axis * (axis.dot(v) * (1.0 - c));
	}

	//! Same Gram-Schmidt in-plane-frame construction RelationEngine.cpp's buildPlaneFrame() uses
	//! (any valid orthonormal frame perpendicular to `up` will do -- there is no preferred "north"
	//! for a bare azimuth-family clustering, only internal consistency between azimuthDeg()/
	//! normalFromAzimuth() matters).
	void buildAzimuthFrame(const CCVector3d& up, CCVector3d& e1, CCVector3d& e2)
	{
		const CCVector3d seed = (std::fabs(up.x) < 0.9) ? CCVector3d(1, 0, 0) : CCVector3d(0, 1, 0);
		e1 = seed - up * seed.dot(up);
		e1.normalize();
		e2 = up.cross(e1);
	}

	//! Azimuth (degrees, range [0, 360)) of `tiltedUnitNormal` (assumed already perpendicular to
	//! `up`, i.e. a "vertical" wall normal) within the (e1, e2) frame built by buildAzimuthFrame().
	double azimuthDeg(const CCVector3d& tiltedUnitNormal, const CCVector3d& e1, const CCVector3d& e2)
	{
		double deg = radToDeg(std::atan2(tiltedUnitNormal.dot(e2), tiltedUnitNormal.dot(e1)));
		if (deg < 0.0)
		{
			deg += 360.0;
		}
		return deg;
	}

	//! Inverse of azimuthDeg() -- the unit normal (perpendicular to `up`) at the given azimuth.
	CCVector3d normalFromAzimuth(double azimuthDegValue, const CCVector3d& e1, const CCVector3d& e2)
	{
		const double rad = degToRad(azimuthDegValue);
		CCVector3d n = e1 * std::cos(rad) + e2 * std::sin(rad);
		n.normalize();
		return n;
	}

	//! Reduces `azimuthDegValue` to the [0, 90) representative of its mod-90 class.
	double mod90(double azimuthDegValue)
	{
		double m = std::fmod(azimuthDegValue, 90.0);
		if (m < 0.0)
		{
			m += 90.0;
		}
		return m;
	}

	//! Circular distance between two mod-90 azimuth classes (both already in [0, 90)).
	double circularDiffMod90(double a, double b)
	{
		const double diff = std::fabs(a - b);
		return std::min(diff, 90.0 - diff);
	}

	struct VerticalCandidate
	{
		int id = -1;
		double area = 0.0;
		CCVector3d originalUnitNormal;
		CCVector3d tiltedNormal;
		double azimuth = 0.0;
	};
}

namespace PlaneRegularizer
{
	std::vector<RegularizerSnapProposal> computeProposals(const std::vector<RegularizerPlaneInfo>& planes,
	                                                       double toleranceDeg,
	                                                       const CCVector3d& referenceUpAxis)
	{
		std::vector<RegularizerSnapProposal> proposals;

		CCVector3d up = referenceUpAxis;
		if (up.norm() < kDegenerateEpsilon)
		{
			return proposals; // no usable reference axis -- nothing classifiable
		}
		up.normalize();

		CCVector3d e1;
		CCVector3d e2;
		buildAzimuthFrame(up, e1, e2);

		std::vector<VerticalCandidate> verticals;

		for (const RegularizerPlaneInfo& plane : planes)
		{
			CCVector3d n = plane.normal;
			if (n.norm() < kDegenerateEpsilon)
			{
				continue; // degenerate input, silently skipped (never a crash)
			}
			n.normalize();

			const double dot = std::max(-1.0, std::min(1.0, n.dot(up)));
			const double angleToUpDeg = radToDeg(std::acos(std::fabs(dot)));

			if (angleToUpDeg <= toleranceDeg)
			{
				// Priority 1: horizontal -- snap to +/-up, whichever side the original normal
				// already (however slightly) leaned toward, so a floor's/ceiling's facing
				// direction is never flipped by this purely-orientation-fixing step.
				const CCVector3d newNormal = up * (dot >= 0.0 ? 1.0 : -1.0);
				RegularizerSnapProposal proposal;
				proposal.id = plane.id;
				proposal.kind = RegularizerSnapKind::Horizontal;
				proposal.newNormal = newNormal;
				proposal.deviationDeg = angleBetweenUnitDeg(n, newNormal);
				proposals.push_back(proposal);
				continue;
			}

			const double tiltDeviationDeg = 90.0 - angleToUpDeg;
			if (tiltDeviationDeg <= toleranceDeg)
			{
				// Priority 2: vertical candidate -- tip the normal exactly into the plane
				// perpendicular to `up` (kill its up-component), keep the azimuth-family
				// assignment for a second pass below (needs every vertical candidate collected
				// first, since D5's leader choice depends on all of them).
				const CCVector3d upComponent = up * n.dot(up);
				CCVector3d tilted = n - upComponent;
				if (tilted.norm() < kDegenerateEpsilon)
				{
					continue; // shouldn't happen given the angle gate above, guard anyway
				}
				tilted.normalize();

				VerticalCandidate candidate;
				candidate.id = plane.id;
				candidate.area = plane.area;
				candidate.originalUnitNormal = n;
				candidate.tiltedNormal = tilted;
				candidate.azimuth = azimuthDeg(tilted, e1, e2);
				verticals.push_back(candidate);
			}
			// else: outside both tolerances -- real skew, not a snap candidate, omitted entirely.
		}

		// D5: greedy, largest-area-first family assignment. `order` visits candidates by
		// descending area (ties broken by lower id, for determinism); the first unassigned
		// candidate in that order becomes a new family's leader.
		std::vector<size_t> order(verticals.size());
		for (size_t i = 0; i < verticals.size(); ++i)
		{
			order[i] = i;
		}
		std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
			if (verticals[a].area != verticals[b].area)
			{
				return verticals[a].area > verticals[b].area;
			}
			return verticals[a].id < verticals[b].id;
		});

		std::vector<bool> assigned(verticals.size(), false);
		std::vector<size_t> leaderIndex(verticals.size(), 0);

		for (size_t orderedIndex : order)
		{
			if (assigned[orderedIndex])
			{
				continue;
			}
			assigned[orderedIndex] = true;
			leaderIndex[orderedIndex] = orderedIndex;
			const double leaderMod90 = mod90(verticals[orderedIndex].azimuth);

			for (size_t candidateIndex : order)
			{
				if (assigned[candidateIndex])
				{
					continue;
				}
				const double diff = circularDiffMod90(mod90(verticals[candidateIndex].azimuth), leaderMod90);
				if (diff <= toleranceDeg)
				{
					assigned[candidateIndex] = true;
					leaderIndex[candidateIndex] = orderedIndex;
				}
			}
		}

		for (size_t i = 0; i < verticals.size(); ++i)
		{
			const VerticalCandidate& candidate = verticals[i];
			const VerticalCandidate& leader = verticals[leaderIndex[i]];
			const bool isLeader = (leaderIndex[i] == i);

			CCVector3d finalNormal;
			if (isLeader)
			{
				// D5: the leader is never itself azimuth-rotated -- its tilted normal IS the
				// family's exact grid.
				finalNormal = candidate.tiltedNormal;
			}
			else
			{
				// Snap this member's FULL (not mod-90) azimuth to the nearest of
				// {leaderAzimuth + k*90} -- preserves which cardinal direction it already faced.
				const double deltaFromLeader = candidate.azimuth - leader.azimuth;
				const double k = std::round(deltaFromLeader / 90.0);
				const double targetAzimuth = leader.azimuth + k * 90.0;
				finalNormal = normalFromAzimuth(targetAzimuth, e1, e2);
			}

			RegularizerSnapProposal proposal;
			proposal.id = candidate.id;
			proposal.kind = RegularizerSnapKind::Vertical;
			proposal.newNormal = finalNormal;
			proposal.deviationDeg = angleBetweenUnitDeg(candidate.originalUnitNormal, finalNormal);
			proposal.isFamilyLeader = isLeader;
			proposal.familyLeaderId = leader.id;
			proposals.push_back(proposal);
		}

		return proposals;
	}

	std::vector<CCVector3d> rotateBoundaryToNormal(const std::vector<CCVector3d>& boundary,
	                                                const CCVector3d& centroid,
	                                                const CCVector3d& oldNormal,
	                                                const CCVector3d& newNormal)
	{
		CCVector3d oldN = oldNormal;
		CCVector3d newN = newNormal;
		if (oldN.norm() < kDegenerateEpsilon || newN.norm() < kDegenerateEpsilon)
		{
			return boundary;
		}
		oldN.normalize();
		newN.normalize();

		CCVector3d axis = oldN.cross(newN);
		const double axisNorm = axis.norm();
		if (axisNorm < kDegenerateEpsilon)
		{
			// Already (quasi-)aligned -- nothing to rotate (see doc comment: never interpreted as
			// a needed 180 deg flip, out of scope for S1's small tolerances).
			return boundary;
		}
		axis = axis / axisNorm;
		const double angleRad = std::acos(std::max(-1.0, std::min(1.0, oldN.dot(newN))));

		std::vector<CCVector3d> rotated;
		rotated.reserve(boundary.size());
		for (const CCVector3d& p : boundary)
		{
			const CCVector3d relative = p - centroid;
			rotated.push_back(centroid + rotateVectorAroundAxis(relative, axis, angleRad));
		}
		return rotated;
	}

	void computePolygonAreaAndCentroid(const std::vector<CCVector3d>& boundary, double& outArea, CCVector3d& outCentroid)
	{
		outArea = 0.0;
		outCentroid = CCVector3d(0, 0, 0);
		if (boundary.size() < 3)
		{
			return;
		}

		// Vertex-average centroid -- matches RelationEngine.cpp's own centroidOf() convention (see
		// this function's header doc comment for the rationale).
		CCVector3d sum(0, 0, 0);
		for (const CCVector3d& p : boundary)
		{
			sum += p;
		}
		outCentroid = sum / static_cast<double>(boundary.size());

		// 3D polygon area via the standard "sum of cross products about an interior origin"
		// formula (here: the centroid just computed) -- correct for any planar polygon, convex or
		// not, regardless of vertex ordering/winding (the sign cancels out via the final norm()).
		CCVector3d areaVector(0, 0, 0);
		const size_t n = boundary.size();
		for (size_t i = 0; i < n; ++i)
		{
			const CCVector3d a = boundary[i] - outCentroid;
			const CCVector3d b = boundary[(i + 1) % n] - outCentroid;
			areaVector += a.cross(b);
		}
		outArea = 0.5 * areaVector.norm();
	}
}
