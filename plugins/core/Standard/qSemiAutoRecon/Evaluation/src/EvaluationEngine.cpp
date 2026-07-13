#include "../include/EvaluationEngine.h"

// E1a's already-CC-/Qt-free convex-polygon lateral test -- consumed here rather than
// reimplemented (see docs/prompts/P08-e1b-scoping-scalarfield.md's "entschiedene Design-Fragen").
// TrimRelations/include is on this target's include path (see Evaluation/CMakeLists.txt), same
// cross-module convention as EvaluationAdapter using PlanarEntityAdapter.h.
#include <RelationEngine.h>

#include <algorithm>
#include <cmath>

namespace EvaluationEngine
{
	EvaluationResult evaluateFacet(const CCVector3d& facetNormal, double facetD,
	                               const std::vector<CCVector3d>& facetBoundary,
	                               const std::vector<EvaluationCandidatePoint>& candidates,
	                               const EvaluationParams& params)
	{
		EvaluationResult result;

		CCVector3d normal = facetNormal;
		const double normalLength = normal.norm();
		if (normalLength < 1.0e-12)
		{
			return result; // degenerate facet normal -- empty result, no crash (see header doc).
		}
		normal /= normalLength;
		// facetD was defined against the CALLER's (possibly non-unit) normal -- rescale so
		// normal.dot(x) == facetD still holds for the now-normalized `normal`.
		const double d = facetD / normalLength;

		result.pointResults.reserve(candidates.size());

		double sum = 0.0;
		double sumSquares = 0.0;
		double maxAbsolute = 0.0;

		for (const EvaluationCandidatePoint& candidate : candidates)
		{
			if (!RelationEngine::isPointInsideConvexPolygon(candidate.position, facetBoundary,
			                                                 params.contourTolerance))
			{
				continue; // outside the facet's CURRENT contour -- not in scope (V70b).
			}

			// Analytic signed plane distance, same formula as PlaneFitter.cpp's RMS computation
			// (normal.dot(diff)) -- see V70b, no CCCoreLib::DistanceComputationTools needed.
			const double signedDistance = normal.dot(candidate.position) - d;
			if (std::fabs(signedDistance) > params.maxDistance)
			{
				continue; // outside the distance threshold -- not in scope.
			}

			EvaluationPointResult pointResult;
			pointResult.candidateId = candidate.candidateId;
			pointResult.signedDistance = signedDistance;
			result.pointResults.push_back(pointResult);

			sum += signedDistance;
			sumSquares += signedDistance * signedDistance;
			maxAbsolute = std::max(maxAbsolute, std::fabs(signedDistance));
		}

		const std::size_t count = result.pointResults.size();
		result.metrics.count = count;
		if (count > 0)
		{
			result.metrics.mean = sum / static_cast<double>(count);
			result.metrics.rms = std::sqrt(sumSquares / static_cast<double>(count));
			result.metrics.maxAbsolute = maxAbsolute;
		}
		// count == 0: metrics stay at their zero-initialized defaults (see header doc comment --
		// "no point in scope" is a valid, non-error outcome).

		return result;
	}
}
