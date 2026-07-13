#include "../include/EvaluationAdapter.h"

// The only qCC_db-facing conversion this module needs: reads a ccFacet's LIVE plane+contour
// (works around ccFacet::getSurface()'s documented unreliability, same as TrimRelations does).
#include <PlanarEntityAdapter.h>

#include <ccFacet.h>
#include <ccHObject.h>
#include <ccHObjectCaster.h>
#include <ccLog.h>
#include <ccMainAppInterface.h>
#include <ccOctree.h>
#include <ccOctreeProxy.h>
#include <ccPointCloud.h>
#include <ccProgressDialog.h>
#include <ccScalarField.h>
#include <ScalarField.h>

#include <QMainWindow>
#include <QString>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace EvaluationAdapter
{
	const char* const kDeviationScalarFieldName = "SASR_Deviation";

	namespace
	{
		// V70b: source-cloud scan pattern, PATTERN-reused (not code-reused, see header doc
		// comment) from qPlaneRelations::collectObstructingClouds() (qPlaneRelations.cpp). Excludes
		// BOTH tabs' own results subtrees -- Evaluation must never mistake a results root's own
		// internal point clouds (SeededPlane's corner-marker ccPointClouds, a facet's own contour
		// vertex cloud) for a real scene/source cloud.
		const char* const kMetaRelationsCollectionType = "PlaneRelations.CollectionType";
		const char* const kRelationsCollectionValue = "RelationResults";
		const char* const kMetaSeededPlaneCollectionType = "SeededPlane.CollectionType";
		const char* const kSeededPlaneCollectionValue = "SeededPlaneResults";

		bool isResultsRoot(const ccHObject* node)
		{
			if (!node)
			{
				return false;
			}
			if (node->getMetaData(kMetaRelationsCollectionType).toString() == QString(kRelationsCollectionValue))
			{
				return true;
			}
			if (node->getMetaData(kMetaSeededPlaneCollectionType).toString() == QString(kSeededPlaneCollectionValue))
			{
				return true;
			}
			return false;
		}

		//! Full DB-tree scan for ccPointCloud candidates, excluding both results subtrees entirely
		//! (skipped WITHOUT recursing into them, same as collectObstructingClouds()).
		std::vector<ccPointCloud*> collectSourceClouds(ccHObject* dbRoot)
		{
			std::vector<ccPointCloud*> clouds;
			if (!dbRoot)
			{
				return clouds;
			}

			std::vector<ccHObject*> toVisit;
			toVisit.push_back(dbRoot);
			while (!toVisit.empty())
			{
				ccHObject* node = toVisit.back();
				toVisit.pop_back();

				if (isResultsRoot(node))
				{
					continue; // skip this results root AND everything under it.
				}
				if (node != dbRoot && node->isKindOf(CC_TYPES::POINT_CLOUD))
				{
					if (ccPointCloud* cloud = ccHObjectCaster::ToPointCloud(node))
					{
						clouds.push_back(cloud);
					}
				}
				for (unsigned i = 0; i < node->getChildrenNumber(); ++i)
				{
					toVisit.push_back(node->getChild(i));
				}
			}
			return clouds;
		}

		//! ensureCloudOctree() pattern (SeededPlanePlugin.cpp), reimplemented standalone (Evaluation
		//! stays decoupled from SeededPlanePlugin) -- builds the cloud's octree on demand and caches
		//! it as a child proxy the same way, so a later "Compute distances" run on the same cloud
		//! reuses it instead of rebuilding.
		ccOctree::Shared ensureCloudOctree(ccPointCloud* cloud, ccMainAppInterface* app)
		{
			if (!cloud)
			{
				return ccOctree::Shared(nullptr);
			}
			if (ccOctree::Shared existing = cloud->getOctree())
			{
				return existing;
			}

			ccProgressDialog progressDialog(false, app ? app->getMainWindow() : nullptr);
			ccOctree::Shared octree = cloud->computeOctree(&progressDialog);
			if (!octree)
			{
				ccLog::Warning(QString("[EvaluationAdapter] Failed to compute octree for cloud '%1'.").arg(cloud->getName()));
				return ccOctree::Shared(nullptr);
			}

			if (cloud->getParent() && app)
			{
				app->addToDB(static_cast<ccHObject*>(cloud->getOctreeProxy()), false, false, false, false);
			}
			return octree;
		}

		//! Bounding sphere (center + radius) of a facet's boundary polygon -- deliberately the
		//! simple "centroid + max vertex distance" sphere (not a minimal enclosing sphere): this is
		//! only a cheap octree pre-filter (P08 step (b)), the exact scope test happens afterwards in
		//! EvaluationEngine::evaluateFacet(). A slightly oversized sphere only means a few extra
		//! candidate points get the (cheap) exact test -- never a correctness issue.
		void boundingSphere(const std::vector<CCVector3d>& boundary, CCVector3d& outCenter, double& outRadius)
		{
			outCenter = CCVector3d(0, 0, 0);
			outRadius = 0.0;
			if (boundary.empty())
			{
				return;
			}

			for (const CCVector3d& p : boundary)
			{
				outCenter += p;
			}
			outCenter /= static_cast<double>(boundary.size());

			for (const CCVector3d& p : boundary)
			{
				outRadius = std::max(outRadius, (p - outCenter).norm());
			}
		}

		//! T2 pattern: (re)uses an existing SF of this name if present, else creates it. Returns
		//! nullptr on allocation failure (mirrors addScalarField()'s own -1/nullptr conventions).
		CCCoreLib::ScalarField* ensureDeviationScalarField(ccPointCloud* cloud)
		{
			int sfIdx = cloud->getScalarFieldIndexByName(kDeviationScalarFieldName);
			if (sfIdx < 0)
			{
				sfIdx = cloud->addScalarField(kDeviationScalarFieldName);
			}
			if (sfIdx < 0)
			{
				return nullptr;
			}
			return cloud->getScalarField(sfIdx);
		}
	}

	std::vector<FacetEvaluationOutcome> evaluateSelectedFacets(const std::vector<ccFacet*>& facets,
	                                                            ccHObject* dbRoot,
	                                                            const EvaluationParams& params,
	                                                            ccMainAppInterface* app)
	{
		std::vector<FacetEvaluationOutcome> outcomes;
		outcomes.reserve(facets.size());
		for (ccFacet* facet : facets)
		{
			FacetEvaluationOutcome outcome;
			outcome.facet = facet;
			outcomes.push_back(outcome);
		}

		std::vector<ccPointCloud*> sourceClouds = collectSourceClouds(dbRoot);
		if (sourceClouds.empty() || facets.empty())
		{
			return outcomes; // P08: "kein Punkt im Scope" -- metrics.count stays 0 for every facet.
		}

		// NaN-reset (projectPlan.md "Evaluation-Reiter" NaN-Entscheidung): every candidate source
		// cloud's OWN SASR_Deviation field (if any) is fully reset to NaN ONCE, up front, before
		// this call writes anything -- never per-facet (that would re-NaN a cloud's earlier facets'
		// results within the SAME call).
		std::unordered_map<ccPointCloud*, CCCoreLib::ScalarField*> touchedFields;
		for (ccPointCloud* cloud : sourceClouds)
		{
			if (CCCoreLib::ScalarField* sf = ensureDeviationScalarField(cloud))
			{
				sf->fill(CCCoreLib::NAN_VALUE);
				touchedFields[cloud] = sf;
			}
		}

		std::unordered_set<ccPointCloud*> touchedThisCall;

		for (std::size_t facetIndex = 0; facetIndex < facets.size(); ++facetIndex)
		{
			ccFacet* facet = facets[facetIndex];
			FacetEvaluationOutcome& outcome = outcomes[facetIndex];

			PlanarSurface surface;
			if (!facet || !PlanarEntityAdapter::fromFacet(facet, surface))
			{
				continue; // degenerate/unreadable facet -- metrics.count stays 0 (no crash).
			}

			CCVector3d sphereCenter;
			double sphereRadius = 0.0;
			boundingSphere(surface.boundary, sphereCenter, sphereRadius);

			// Across all source clouds, gather (candidate point, source cloud, cloud-local point
			// index) triples inside the facet's bounding sphere, then hand them to the CC-free
			// engine in one call so its metrics cover the facet as a whole (not per-cloud).
			std::vector<EvaluationCandidatePoint> candidates;
			// candidateId encodes (cloudSlot << needs no bit tricks -- see below) the source cloud
			// via a side table, since EvaluationCandidatePoint::candidateId is a single flat index
			// the CC-free core never interprets.
			std::vector<std::pair<ccPointCloud*, unsigned>> candidateOrigins;

			for (ccPointCloud* cloud : sourceClouds)
			{
				ccOctree::Shared octree = ensureCloudOctree(cloud, app);
				if (!octree)
				{
					continue;
				}

				const unsigned char level = octree->findBestLevelForAGivenNeighbourhoodSizeExtraction(
					static_cast<PointCoordinateType>(sphereRadius > 0.0 ? sphereRadius : 1.0e-6));

				CCCoreLib::DgmOctree::NeighboursSet neighbours;
				const CCVector3 center(static_cast<PointCoordinateType>(sphereCenter.x),
				                        static_cast<PointCoordinateType>(sphereCenter.y),
				                        static_cast<PointCoordinateType>(sphereCenter.z));
				octree->getPointsInSphericalNeighbourhood(
					center, static_cast<PointCoordinateType>(sphereRadius), neighbours, level);

				for (const CCCoreLib::DgmOctree::PointDescriptor& neighbour : neighbours)
				{
					EvaluationCandidatePoint candidate;
					candidate.position = CCVector3d(neighbour.point->x, neighbour.point->y, neighbour.point->z);
					candidate.candidateId = candidateOrigins.size();
					candidates.push_back(candidate);
					candidateOrigins.emplace_back(cloud, neighbour.pointIndex);
				}
			}

			const EvaluationResult result =
				EvaluationEngine::evaluateFacet(surface.normal, surface.d, surface.boundary, candidates, params);
			outcome.metrics = result.metrics;

			// Attribute the in-scope points back to their owning source cloud's scalar field.
			// outcome.sourceCloud is set to whichever cloud contributed the FIRST in-scope point
			// (informational only -- a facet's evaluation can in principle span multiple source
			// clouds, but P08 does not need a multi-cloud outcome type; see doc comment).
			//
			// E2: if this point already got a value from an EARLIER facet in this same call
			// (overlapping scopes, e.g. an interior corner where two selected facets' contours both
			// cover the point), only overwrite it when EvaluationEngine::shouldReplaceDeviation()
			// says the new facet is the nearer one (min-|d| rule) -- not unconditionally, which
			// would make the LAST selected facet win regardless of actual distance. The per-run
			// NaN-reset above (unchanged E1b rule) is what makes "first facet to touch this point
			// this run" observable as NaN here.
			for (const EvaluationPointResult& pointResult : result.pointResults)
			{
				const std::pair<ccPointCloud*, unsigned>& origin = candidateOrigins[pointResult.candidateId];
				ccPointCloud* cloud = origin.first;
				CCCoreLib::ScalarField* sf = touchedFields.count(cloud) ? touchedFields[cloud] : nullptr;
				if (!sf)
				{
					continue;
				}
				const double existingValue = static_cast<double>(sf->getValue(origin.second));
				if (EvaluationEngine::shouldReplaceDeviation(existingValue, pointResult.signedDistance))
				{
					sf->setValue(origin.second, static_cast<ScalarType>(pointResult.signedDistance));
				}
				touchedThisCall.insert(cloud);
				if (!outcome.sourceCloud)
				{
					outcome.sourceCloud = cloud;
				}
			}
		}

		// V70c / qM3C2Process.cpp precedent: finalize display state once per touched cloud, after
		// every facet in this call has been written (not per-facet -- computeMinAndMax() over a
		// partially-written field would be wrong).
		for (ccPointCloud* cloud : touchedThisCall)
		{
			CCCoreLib::ScalarField* sf = touchedFields[cloud];
			const int sfIdx = cloud->getScalarFieldIndexByName(kDeviationScalarFieldName);
			if (!sf || sfIdx < 0)
			{
				continue;
			}
			sf->computeMinAndMax();
			static_cast<ccScalarField*>(sf)->setSymmetricalScale(true);
			cloud->setCurrentDisplayedScalarField(sfIdx);
			cloud->showSF(true);

			// B36: qM3C2Process.cpp's precedent (after writing/showing its output SF, it calls
			// prepareDisplayForRefresh() on the output cloud, qM3C2Process.cpp:1119) does exactly
			// what was missing here. AGENTS.md's Redraw-Queue-Fakt (B34a) explains why this is
			// required, not optional: ccMainAppInterface::refreshAll() (called once by the P09 UI
			// caller, EvaluationController::onComputeRequested(), after this function returns) only
			// repaints windows whose 'toBeRefreshed' flag is set -- and that flag is set SOLELY by
			// ccDrawableObject::prepareDisplayForRefresh() (-> ccGLWindowInterface::toBeRefreshed()).
			// Without this call, refreshAll() silently does nothing for this cloud's window: the new
			// SF values are correct in memory (showSF()/setCurrentDisplayedScalarField() above), but
			// the VBO/3D layer never gets re-painted until some UNRELATED event (hide/show a facet,
			// rotate the camera, a later action) incidentally deprecates the 3D layer -- exactly the
			// "erst nach Neuaufbau sichtbar" symptom Johannes reported.
			cloud->prepareDisplayForRefresh();
		}

		return outcomes;
	}
}
