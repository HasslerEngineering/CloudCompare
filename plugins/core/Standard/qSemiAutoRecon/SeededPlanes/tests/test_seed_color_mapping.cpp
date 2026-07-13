#include "TestRunner.h"

#include "../include/SeedColorMapping.h"

// B34a (H-C): unit tests for the extracted RMS/NDT -> traffic-light mapping, covering ratios
// below/between/above the (now-default) green/red factors, plus the auto-NDT operating range
// [0.5, 1.0] that motivated revising those defaults in the first place.

TEST_CASE(SeedColorMapping_RatioAtOrBelowGreenFactor_IsGreen)
{
	// ratio == greenFactor exactly (boundary is inclusive, "<=", same as the pre-B34a code).
	CHECK(SeedColorMapping::classify(0.006, 0.01, 0.6, 0.85) == SeedColorMapping::Band::Green,
		"ratio == greenFactor must be Green (inclusive boundary)");
	CHECK(SeedColorMapping::classify(0.001, 0.01, 0.6, 0.85) == SeedColorMapping::Band::Green,
		"a ratio well below greenFactor must be Green");
}

TEST_CASE(SeedColorMapping_RatioBetweenFactors_IsYellow)
{
	CHECK(SeedColorMapping::classify(0.007, 0.01, 0.6, 0.85) == SeedColorMapping::Band::Yellow,
		"a ratio strictly between green and red factors must be Yellow");
}

TEST_CASE(SeedColorMapping_RatioAtOrAboveRedFactor_IsRed)
{
	// ratio == redFactor exactly (boundary is inclusive on the Red side, "< redFactor" is the
	// Yellow condition, so == redFactor falls through to Red, same as the pre-B34a code).
	CHECK(SeedColorMapping::classify(0.0085, 0.01, 0.6, 0.85) == SeedColorMapping::Band::Red,
		"ratio == redFactor must be Red (falls through the strict Yellow upper bound)");
	CHECK(SeedColorMapping::classify(0.0095, 0.01, 0.6, 0.85) == SeedColorMapping::Band::Red,
		"a ratio well above redFactor must be Red");
}

TEST_CASE(SeedColorMapping_AutoNdtOperatingRange_DiscriminatesAcrossDefaultBands)
{
	// B34a root-cause check: with the auto-NDT formula (ndt = 2 * initial rms), a fit that grew
	// with (almost) no additional RMS increase sits near ratio 0.5 -- must be Green with the
	// revised defaults (it would have been Red with the old 0.005/0.02 defaults, which is exactly
	// the bug this task fixes).
	const double ndt = 1.0; // stand-in for "2 * initial rms" with initial rms == 0.5
	CHECK(SeedColorMapping::classify(0.5, ndt, SeedColorMapping::kDefaultGreenFactor, SeedColorMapping::kDefaultRedFactor)
			== SeedColorMapping::Band::Green,
		"an auto-NDT fit near the un-grown rms (ratio ~0.5) must be Green with the revised defaults");

	// A fit that grew enough to noticeably raise its RMS (ratio ~0.7) should read as a cautionary
	// Yellow, not an immediate Red.
	CHECK(SeedColorMapping::classify(0.7, ndt, SeedColorMapping::kDefaultGreenFactor, SeedColorMapping::kDefaultRedFactor)
			== SeedColorMapping::Band::Yellow,
		"an auto-NDT fit with moderately increased RMS (ratio ~0.7) must be Yellow");

	// A fit hugging the region-growing acceptance ceiling (ratio -> 1.0) must be Red.
	CHECK(SeedColorMapping::classify(0.95, ndt, SeedColorMapping::kDefaultGreenFactor, SeedColorMapping::kDefaultRedFactor)
			== SeedColorMapping::Band::Red,
		"an auto-NDT fit near the growth acceptance ceiling (ratio ~0.95) must be Red");
}

TEST_CASE(SeedColorMapping_TwoSeedsDifferentRms_YieldDifferentBands)
{
	// The actual user-facing requirement (P15 point 2): two seeds with clearly different RMS
	// (same ndt) must classify into visibly different bands, not collapse to the same one.
	const double ndt = 0.01;
	const SeedColorMapping::Band smoothWall = SeedColorMapping::classify(0.003, ndt,
		SeedColorMapping::kDefaultGreenFactor, SeedColorMapping::kDefaultRedFactor);
	const SeedColorMapping::Band roughEdge = SeedColorMapping::classify(0.009, ndt,
		SeedColorMapping::kDefaultGreenFactor, SeedColorMapping::kDefaultRedFactor);
	CHECK(smoothWall != roughEdge, "a low-RMS and a high-RMS seed (same ndt) must land in different color bands");
}
