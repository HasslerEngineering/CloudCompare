// R10-V0: throwaway decision-support experiment, NOT part of the standard build/install and NOT
// part of the CC-free qPlaneRelationsTests suite (see ../tests/CMakeLists.txt and the sibling
// CMakeLists.txt in this directory). Question for R10 (Trimmen): does ccFacet::Create() pass a
// convex, exactly planar input polygon through unchanged as its contour, or does it re-triangulate/
// re-order/drop points? Answer feeds the "Plan A Facet confirmed" vs. "Plan B needed" decision in
// projectPlan.md "R10-Vorentscheidungen".
//
// Three scenarios (see projectPlan.md R10-V0 spec):
//   1. Exact, irregular, convex pentagon in a tilted plane.
//   2. Same pentagon perturbed by ~1e-6 noise per coordinate (as after a real intersection calc).
//   3. A quad degenerated to a triangle (3 points) by a simulated half-plane cut.
//
// Run manually; this is a decision-support tool, not a regression test with pass/fail assertions.

#include <ccFacet.h>
#include <ccGenericGLDisplay.h>
#include <ccMesh.h>
#include <ccPointCloud.h>
#include <ccPolyline.h>

#include <cmath>
#include <cstdio>
#include <typeinfo>
#include <vector>

namespace
{
	// In-plane basis used to build every scenario: U, V orthonormal, N = U x V is the plane
	// normal. Plane passes through the origin (d = 0), so N.P = 0 for every point built from
	// u*U + v*V below -- exact planarity is true "by construction", not asserted after the fact.
	const CCVector3 kU(static_cast<PointCoordinateType>(0.70710678118), 0, static_cast<PointCoordinateType>(0.70710678118));
	const CCVector3 kV(0, 1, 0);
	const CCVector3 kExpectedNormal(static_cast<PointCoordinateType>(-0.70710678118), 0, static_cast<PointCoordinateType>(0.70710678118));

	CCVector3 toPlane(double u, double v)
	{
		return kU * static_cast<PointCoordinateType>(u) + kV * static_cast<PointCoordinateType>(v);
	}

	//! Shoelace area of a planar (u,v) polygon -- equals the real 3D area since U/V are
	//! orthonormal.
	double shoelaceArea(const std::vector<std::pair<double, double>>& uv)
	{
		double sum = 0.0;
		for (size_t i = 0; i < uv.size(); ++i)
		{
			const auto& a = uv[i];
			const auto& b = uv[(i + 1) % uv.size()];
			sum += a.first * b.second - b.first * a.second;
		}
		return std::abs(sum) / 2.0;
	}

	//! For each point in `output`, the distance to its nearest neighbour in `input` -- used to
	//! check whether Create() preserved the input point *set* (order-independent), not whether
	//! it preserved point *order*.
	void printNearestNeighbourDistances(const char* label, const std::vector<CCVector3>& input, ccPolyline* contour)
	{
		if (!contour)
		{
			std::printf("  %s: NO CONTOUR (Create() failed or getContour() is null)\n", label);
			return;
		}

		const unsigned n = contour->size();
		std::printf("  %s: %u contour point(s) (input had %zu)\n", label, n, input.size());
		for (unsigned i = 0; i < n; ++i)
		{
			const CCVector3* p = contour->getPoint(i);
			double best = -1.0;
			for (const CCVector3& in : input)
			{
				const double d = (*p - in).norm();
				if (best < 0.0 || d < best)
				{
					best = d;
				}
			}
			std::printf("    contour[%u] = (%.9f, %.9f, %.9f)  nearest-input-distance = %.3e\n",
			            i, p->x, p->y, p->z, best);
		}
	}

	void printNormalAndArea(ccFacet* facet, double expectedArea)
	{
		const CCVector3 n = facet->getNormal();
		const double dot = std::abs(static_cast<double>(n.dot(kExpectedNormal)));
		const double angleDeg = std::acos(std::min(1.0, dot)) * 180.0 / 3.14159265358979323846;
		std::printf("  normal = (%.9f, %.9f, %.9f), angle to expected normal = %.6f deg (0 = consistent, 180 = flipped)\n",
		            n.x, n.y, n.z, angleDeg);
		std::printf("  surface = %.9f (expected %.9f, diff = %.3e), RMS = %.3e\n",
		            facet->getSurface(), expectedArea, facet->getSurface() - expectedArea, facet->getRMS());
	}

	//! R10-V0 was a spec gap: it never checked whether ccFacet::Create() actually produces a
	//! usable polygon MESH (as opposed to just a contour). V17 (R10d): print the mesh/contour
	//! pointers, triangle count, and each direct child's visible/enabled/display status so a
	//! missing mesh (e.g. no CGAL backend, see V18 in session-handoff.md) shows up immediately
	//! instead of silently -- kept as a permanent check, not removed after R10d.
	void printMeshAndChildStatus(ccFacet* facet)
	{
		const ccMesh* mesh = facet->getPolygon();
		std::printf("  polygon mesh = %s", mesh ? "present" : "NULLPTR");
		if (mesh)
		{
			std::printf(" (%u triangle(s))", mesh->size());
		}
		std::printf("\n");
		std::printf("  contour polyline = %s (%u point(s))\n",
		            facet->getContour() ? "present" : "NULLPTR",
		            facet->getContour() ? facet->getContour()->size() : 0);

		std::printf("  facet itself: visible=%d enabled=%d display=%p\n",
		            facet->isVisible(), facet->isEnabled(), static_cast<const void*>(facet->getDisplay()));
		for (unsigned i = 0; i < facet->getChildrenNumber(); ++i)
		{
			const ccHObject* child = facet->getChild(i);
			std::printf("    child[%u] '%s' (className=%s): visible=%d enabled=%d display=%p\n",
			            i, qPrintable(child->getName()), typeid(*child).name(),
			            child->isVisible(), child->isEnabled(), static_cast<const void*>(child->getDisplay()));
			for (unsigned j = 0; j < child->getChildrenNumber(); ++j)
			{
				const ccHObject* grandchild = child->getChild(j);
				std::printf("      grandchild[%u] '%s' (className=%s): visible=%d enabled=%d display=%p\n",
				            j, qPrintable(grandchild->getName()), typeid(*grandchild).name(),
				            grandchild->isVisible(), grandchild->isEnabled(), static_cast<const void*>(grandchild->getDisplay()));
			}
		}
	}

	//! Builds a ccPointCloud from `points`, runs ccFacet::Create() (convex hull, maxEdgeLength=0),
	//! and prints the fidelity checks for one scenario.
	void runScenario(const char* name, const std::vector<CCVector3>& points, double expectedArea)
	{
		std::printf("\n=== %s ===\n", name);

		ccPointCloud* cloud = new ccPointCloud("experiment_input");
		if (!cloud->reserve(static_cast<unsigned>(points.size())))
		{
			std::printf("  FAILED to reserve input cloud\n");
			delete cloud;
			return;
		}
		for (const CCVector3& p : points)
		{
			cloud->addPoint(p);
		}

		// transferOwnership=false: we keep owning/deleting `cloud` ourselves below.
		ccFacet* facet = ccFacet::Create(cloud, /*maxEdgeLength=*/0, /*transferOwnership=*/false, /*planeEquation=*/nullptr);
		if (!facet)
		{
			std::printf("  ccFacet::Create() returned nullptr\n");
			delete cloud;
			return;
		}

		printNearestNeighbourDistances("contour", points, facet->getContour());
		printNormalAndArea(facet, expectedArea);
		printMeshAndChildStatus(facet);

		delete facet;
		delete cloud;
	}
}

int main()
{
	// Scenario 1: exact, irregular, convex pentagon (u,v), documented coordinates.
	const std::vector<std::pair<double, double>> pentagonUV = {
		{0.0, 0.0}, {2.0, 0.0}, {2.6, 1.3}, {1.0, 2.2}, {-0.6, 1.0}
	};
	std::vector<CCVector3> pentagon3D;
	for (const auto& uv : pentagonUV)
	{
		pentagon3D.push_back(toPlane(uv.first, uv.second));
	}
	const double pentagonArea = shoelaceArea(pentagonUV); // 4.67
	runScenario("Scenario 1: exact convex pentagon, tilted plane", pentagon3D, pentagonArea);

	// Scenario 2: same pentagon, +/-1e-6 per-coordinate perturbation (alternating sign pattern,
	// deterministic rather than RNG-based so the experiment is exactly reproducible).
	std::vector<CCVector3> noisyPentagon3D = pentagon3D;
	const PointCoordinateType eps = static_cast<PointCoordinateType>(1e-6);
	const CCVector3 perturbations[5] = {
		CCVector3(eps, -eps, eps),
		CCVector3(-eps, eps, -eps),
		CCVector3(eps, eps, -eps),
		CCVector3(-eps, -eps, eps),
		CCVector3(eps, -eps, -eps),
	};
	for (size_t i = 0; i < noisyPentagon3D.size(); ++i)
	{
		noisyPentagon3D[i] += perturbations[i];
	}
	runScenario("Scenario 2: same pentagon, ~1e-6 noise per coordinate", noisyPentagon3D, pentagonArea);

	// Scenario 3: quad (0,0),(2,0),(2,2),(0,2) degenerated to a triangle by dropping (0,2) --
	// simulates a half-plane clip that leaves exactly 3 points.
	const std::vector<std::pair<double, double>> triangleUV = { {0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0} };
	std::vector<CCVector3> triangle3D;
	for (const auto& uv : triangleUV)
	{
		triangle3D.push_back(toPlane(uv.first, uv.second));
	}
	const double triangleArea = shoelaceArea(triangleUV); // 2.0
	runScenario("Scenario 3: quad degenerated to a 3-point triangle", triangle3D, triangleArea);

	return 0;
}
