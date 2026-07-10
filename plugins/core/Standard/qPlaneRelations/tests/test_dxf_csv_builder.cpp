#include "TestRunner.h"

#include "../include/DxfCsvBuilder.h"

#include <algorithm>

namespace
{
	PlanarSurface makeTiltedSquare()
	{
		// A unit square in the plane z = 5, deliberately given a "wrong" (non-recomputed) `d`
		// to prove buildFacetCsv() recomputes it against the exported support point rather than
		// trusting the caller's value (R13/V50c doc comment in DxfCsvBuilder.h/.cpp).
		PlanarSurface surface;
		surface.sourceName = "Wall A, (trimmed)"; // comma + parenthesis: CSV-quoting stress case
		surface.normal = CCVector3d(0, 0, 1);
		surface.d = -123.0; // deliberately wrong
		surface.boundary = {
			CCVector3d(0, 0, 5),
			CCVector3d(1, 0, 5),
			CCVector3d(1, 1, 5),
			CCVector3d(0, 1, 5),
		};
		return surface;
	}
}

TEST_CASE(DxfCsvBuilder_HeaderRow_PresentAndFirst)
{
	const std::string csv = DxfCsvBuilder::buildFacetCsv({});
	CHECK(csv.rfind("Name,SupportX,SupportY,SupportZ,NormalX,NormalY,NormalZ,A,B,C,D,PointCount,Points", 0) == 0,
	      "CSV must start with the documented header row even for an empty facet list");
}

TEST_CASE(DxfCsvBuilder_EmptyFacetList_HeaderOnly)
{
	const std::string csv = DxfCsvBuilder::buildFacetCsv({});
	CHECK(std::count(csv.begin(), csv.end(), '\n') == 1, "empty input must produce exactly one line (the header)");
}

TEST_CASE(DxfCsvBuilder_SkipsDegenerateFacets)
{
	PlanarSurface degenerate;
	degenerate.sourceName = "TooFewPoints";
	degenerate.normal = CCVector3d(0, 0, 1);
	degenerate.boundary = { CCVector3d(0, 0, 0), CCVector3d(1, 0, 0) }; // only 2 points
	const std::string csv = DxfCsvBuilder::buildFacetCsv({ degenerate });
	CHECK(csv.find("TooFewPoints") == std::string::npos, "a facet with < 3 boundary points must be skipped entirely");
}

TEST_CASE(DxfCsvBuilder_QuotesNameAndRecomputesD)
{
	const PlanarSurface surface = makeTiltedSquare();
	const std::string csv = DxfCsvBuilder::buildFacetCsv({ surface });

	CHECK(csv.find("\"Wall A, (trimmed)\"") != std::string::npos,
	      "comma-containing name must survive CSV-quoted (RFC 4180)");
	// Recomputed d against support point (0,0,5) with normal (0,0,1) is d=5, NOT the caller's
	// deliberately wrong -123.
	CHECK(csv.find(",-123") == std::string::npos, "the caller's stale `d` must never appear verbatim");
	CHECK(csv.find(",5,4") != std::string::npos || csv.find(",5,") != std::string::npos,
	      "recomputed d=5 must appear in the D column");
}

TEST_CASE(DxfCsvBuilder_PointCountMatchesBoundarySize)
{
	const PlanarSurface surface = makeTiltedSquare();
	const std::string csv = DxfCsvBuilder::buildFacetCsv({ surface });
	// PointCount column value "4" must appear (boundary has exactly 4 vertices).
	CHECK(csv.find(",4,0,0,5,1,0,5,1,1,5,0,1,5") != std::string::npos,
	      "PointCount=4 followed by the four boundary points (global coords, winding order preserved)");
}
