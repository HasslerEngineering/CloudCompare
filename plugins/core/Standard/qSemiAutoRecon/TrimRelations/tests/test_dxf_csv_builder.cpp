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

// R16 (Bohrungsmarker): buildHoleCsv() -- the HOLES-layer DXF export's CSV companion.

TEST_CASE(DxfCsvBuilder_HoleCsv_HeaderRow_PresentAndFirst)
{
	const std::string csv = DxfCsvBuilder::buildHoleCsv({});
	CHECK(csv.rfind("Name,FacetName,FacetUniqueID,CenterX,CenterY,CenterZ,Diameter,NormalX,NormalY,NormalZ", 0) == 0,
	      "hole CSV must start with the documented header row even for an empty hole list");
}

TEST_CASE(DxfCsvBuilder_HoleCsv_EmptyList_HeaderOnly)
{
	const std::string csv = DxfCsvBuilder::buildHoleCsv({});
	CHECK(std::count(csv.begin(), csv.end(), '\n') == 1, "empty input must produce exactly one line (the header)");
}

TEST_CASE(DxfCsvBuilder_HoleCsv_RowContainsAllFields)
{
	DxfCsvBuilder::ExportHole hole;
	hole.name = "Hole 01";
	hole.facetName = "Wall A, (trimmed)"; // comma-containing name -- CSV-quoting stress case
	hole.facetUniqueId = 42;
	hole.center = CCVector3d(1.5, 2.5, 3.5);
	hole.diameter = 0.1; // 100 mm default, expressed in meters
	hole.normal = CCVector3d(0, 0, 1);

	const std::string csv = DxfCsvBuilder::buildHoleCsv({ hole });
	CHECK(csv.find("\"Hole 01\"") != std::string::npos, "hole name must appear, CSV-quoted");
	CHECK(csv.find("\"Wall A, (trimmed)\"") != std::string::npos, "comma-containing facet name must survive CSV-quoted");
	CHECK(csv.find(",42,") != std::string::npos, "facet unique ID must appear verbatim");
	CHECK(csv.find("1.5") != std::string::npos && csv.find("2.5") != std::string::npos && csv.find("3.5") != std::string::npos,
	      "center coordinates must appear");
	CHECK(csv.find("0.1") != std::string::npos, "diameter must appear");
}

TEST_CASE(DxfCsvBuilder_HoleCsv_MultipleHoles_OneRowEach)
{
	DxfCsvBuilder::ExportHole a;
	a.name = "Hole 01";
	a.facetName = "Wall A";
	a.facetUniqueId = 1;
	a.center = CCVector3d(0, 0, 0);
	a.diameter = 0.1;
	a.normal = CCVector3d(1, 0, 0);

	DxfCsvBuilder::ExportHole b;
	b.name = "Hole 02";
	b.facetName = "Wall B";
	b.facetUniqueId = 2;
	b.center = CCVector3d(1, 1, 1);
	b.diameter = 0.2;
	b.normal = CCVector3d(0, 1, 0);

	const std::string csv = DxfCsvBuilder::buildHoleCsv({ a, b });
	CHECK(std::count(csv.begin(), csv.end(), '\n') == 3, "header + 2 hole rows = 3 lines");
	CHECK(csv.find("Hole 01") != std::string::npos && csv.find("Hole 02") != std::string::npos,
	      "both hole names must appear");
}
