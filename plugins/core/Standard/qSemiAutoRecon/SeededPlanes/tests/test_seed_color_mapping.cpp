#include "TestRunner.h"

#include "../include/SeedColorMapping.h"

// B34b: unit tests for the absolute-RMS (meters) -> traffic-light mapping. Replaces the B34a
// ratio-based tests (rms/ndt) -- classify() no longer takes an ndt parameter at all, see
// SeedColorMapping.h's doc comment for why the ratio basis itself was the B34b root cause.

TEST_CASE(SeedColorMapping_RmsAtOrBelowGreenThreshold_IsGreen)
{
	// rms == greenThreshold exactly (boundary is inclusive, "<=", unchanged convention from
	// pre-B34b code).
	CHECK(SeedColorMapping::classify(0.005, 0.005, 0.02) == SeedColorMapping::Band::Green,
		"rms == greenThreshold must be Green (inclusive boundary)");
	CHECK(SeedColorMapping::classify(0.001, 0.005, 0.02) == SeedColorMapping::Band::Green,
		"an rms well below greenThreshold must be Green");
	// P18 example: 3 mm -> Green (default 5/20 mm thresholds).
	CHECK(SeedColorMapping::classify(0.003, SeedColorMapping::kDefaultGreenThresholdMeters,
			SeedColorMapping::kDefaultRedThresholdMeters) == SeedColorMapping::Band::Green,
		"3 mm rms must be Green with the default 5/20 mm thresholds");
}

TEST_CASE(SeedColorMapping_RmsBetweenThresholds_IsYellow)
{
	CHECK(SeedColorMapping::classify(0.01, 0.005, 0.02) == SeedColorMapping::Band::Yellow,
		"an rms strictly between green and red thresholds must be Yellow");
	// P18 example: 10 mm -> Yellow (default 5/20 mm thresholds).
	CHECK(SeedColorMapping::classify(0.010, SeedColorMapping::kDefaultGreenThresholdMeters,
			SeedColorMapping::kDefaultRedThresholdMeters) == SeedColorMapping::Band::Yellow,
		"10 mm rms must be Yellow with the default 5/20 mm thresholds");
}

TEST_CASE(SeedColorMapping_RmsAtOrAboveRedThreshold_IsRed)
{
	// rms == redThreshold exactly (boundary is inclusive on the Red side, "< redThreshold" is the
	// Yellow condition, so == redThreshold falls through to Red, unchanged convention).
	CHECK(SeedColorMapping::classify(0.02, 0.005, 0.02) == SeedColorMapping::Band::Red,
		"rms == redThreshold must be Red (falls through the strict Yellow upper bound)");
	CHECK(SeedColorMapping::classify(0.03, 0.005, 0.02) == SeedColorMapping::Band::Red,
		"an rms well above redThreshold must be Red");
	// P18 example: 25 mm -> Red (default 5/20 mm thresholds).
	CHECK(SeedColorMapping::classify(0.025, SeedColorMapping::kDefaultGreenThresholdMeters,
			SeedColorMapping::kDefaultRedThresholdMeters) == SeedColorMapping::Band::Red,
		"25 mm rms must be Red with the default 5/20 mm thresholds");
}

TEST_CASE(SeedColorMapping_DefaultThresholds_MatchOriginalT26Values)
{
	// B34b root-cause check: the default thresholds are exactly the ORIGINAL T26 defaults
	// (0.005 / 0.02), now correctly interpreted as absolute meters instead of an rms/ndt ratio.
	CHECK(SeedColorMapping::kDefaultGreenThresholdMeters == 0.005, "default green threshold must be 5 mm (0.005 m)");
	CHECK(SeedColorMapping::kDefaultRedThresholdMeters == 0.02, "default red threshold must be 20 mm (0.02 m)");
}

TEST_CASE(SeedColorMapping_FlatWallDoesNotCollapseToYellow)
{
	// The actual user-facing regression (P18/B34b): a genuinely flat, low-noise surface must be
	// Green, not stuck in a constant middle (yellow) band regardless of ndt/growth history -- the
	// whole point of removing the rms/ndt ratio basis. No ndt parameter exists anymore to even
	// construct the old failure mode.
	CHECK(SeedColorMapping::classify(0.001, SeedColorMapping::kDefaultGreenThresholdMeters,
			SeedColorMapping::kDefaultRedThresholdMeters) == SeedColorMapping::Band::Green,
		"a near-perfect flat-wall fit (1 mm rms) must be Green");
}

TEST_CASE(SeedColorMapping_TwoSeedsDifferentRms_YieldDifferentBands)
{
	// P15 point 2 (still valid under the new basis): two seeds with clearly different RMS must
	// classify into visibly different bands, not collapse to the same one.
	const SeedColorMapping::Band smoothWall = SeedColorMapping::classify(0.003,
		SeedColorMapping::kDefaultGreenThresholdMeters, SeedColorMapping::kDefaultRedThresholdMeters);
	const SeedColorMapping::Band roughEdge = SeedColorMapping::classify(0.025,
		SeedColorMapping::kDefaultGreenThresholdMeters, SeedColorMapping::kDefaultRedThresholdMeters);
	CHECK(smoothWall != roughEdge, "a low-RMS and a high-RMS seed must land in different color bands");
}
