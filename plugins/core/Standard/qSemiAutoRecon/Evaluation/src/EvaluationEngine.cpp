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
	bool shouldReplaceDeviation(double oldValue, double newValue)
	{
		// NaN-safe: std::isnan(oldValue) covers "nothing written yet this run" (EvaluationAdapter's
		// per-run NaN-reset, E1b, unchanged by E2) without relying on NaN's own comparison semantics
		// (oldValue < newValue etc. would silently be false for NaN operands either way, but an
		// explicit isnan() check makes the "first writer" case a named branch rather than an
		// accidental fallthrough). newValue is never expected to be NaN (callers only pass an
		// already-computed signedDistance), but guarding only oldValue keeps the contract minimal
		// and matches what E2 actually needs (see EvaluationEngineTests).
		if (std::isnan(oldValue))
		{
			return true;
		}
		return std::fabs(newValue) < std::fabs(oldValue);
	}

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
