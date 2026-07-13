#include "TestRunner.h"

#include "../include/DxfUnits.h"

#include <cmath>

// R19/B33: DxfExporter.cpp itself needs dxflib/Qt (not part of this CC-free executable, see
// DxfExporter.h's own doc comment), but the actual meter->millimeter scale factor it uses lives in
// the CC-/Qt-free DxfUnits.h precisely so it can be exercised here -- this is the "known length in
// meters -> mm in the output" test P11 asks for.

TEST_CASE(DxfUnits_KnownLength_ScaledByExactly1000)
{
	// The B33 reference case: a 4.828 m edge must become 4828 mm, not ~124 mm (the ~39x
	// SolidWorks-inches-misread symptom this fix addresses).
	const CCVector3d start(0.0, 0.0, 0.0);
	const CCVector3d end(4.828, 0.0, 0.0);

	const CCVector3d startMm = DxfUnits::toMillimeters(start);
	const CCVector3d endMm = DxfUnits::toMillimeters(end);

	CHECK(startMm.x == 0.0 && startMm.y == 0.0 && startMm.z == 0.0, "origin must map to origin");
	CHECK(std::abs(endMm.x - 4828.0) < 1e-9, "4.828 m must become 4828 mm");
	CHECK(endMm.y == 0.0 && endMm.z == 0.0, "unaffected axes must stay exactly zero");
}

TEST_CASE(DxfUnits_AllThreeAxesScaled)
{
	const CCVector3d p(1.5, -2.25, 0.001);
	const CCVector3d mm = DxfUnits::toMillimeters(p);

	CHECK(std::abs(mm.x - 1500.0) < 1e-9, "x must scale by 1000");
	CHECK(std::abs(mm.y - (-2250.0)) < 1e-9, "y must scale by 1000 (sign preserved)");
	CHECK(std::abs(mm.z - 1.0) < 1e-9, "z must scale by 1000");
}

TEST_CASE(DxfUnits_ScaleFactorIsExactlyOneThousand)
{
	CHECK(DxfUnits::kMetersToMillimeters == 1000.0, "the isolated conversion constant must be exactly 1000");
}

// R16 (Bohrungsmarker/hole markers): the mm->m mirror conversion (Hole diameter spinbox) and the
// 20 mm normal-line-length constant -- both isolated to this one file per the R16/R19 convention
// (P10: "die Umrechnung an GENAU EINER Stelle isolieren").

TEST_CASE(DxfUnits_MillimetersToMeters_RoundTripsWithToMillimeters)
{
	const double mm = 4828.0;
	const double m = DxfUnits::millimetersToMeters(mm);
	CHECK(std::abs(m - 4.828) < 1e-9, "4828 mm must become 4.828 m");

	// Round-trip through toMillimeters() must recover the original value (same single constant
	// used both directions -- no risk of two divergent literals).
	const CCVector3d roundTripped = DxfUnits::toMillimeters(CCVector3d(m, 0.0, 0.0));
	CHECK(std::abs(roundTripped.x - mm) < 1e-9, "round-tripping mm -> m -> mm must recover the original value");
}

TEST_CASE(DxfUnits_HoleDiameterDefault_100mm_ConvertsTo0Point1Meters)
{
	// P10 spec: default hole diameter is 100 mm.
	const double m = DxfUnits::millimetersToMeters(100.0);
	CHECK(std::abs(m - 0.1) < 1e-9, "100 mm default diameter must convert to exactly 0.1 m");
}

TEST_CASE(DxfUnits_HoleNormalLineLength_Is20mmInMeters)
{
	// P10 spec: the marker's normal-direction line is 20 mm long.
	const double lengthMeters = DxfUnits::holeNormalLineLengthMeters();
	CHECK(std::abs(lengthMeters - 0.02) < 1e-9, "the hole normal line length must be exactly 20 mm expressed in meters");
}
