#include "TestRunner.h"

#include "../include/SeedGroupPalette.h"

// T28: SeedGroupPalette is CC-/Qt-free (plain RgbColor, no ccColor::Rgb/QString) specifically so
// the group-color-assignment rules are exercisable here, mirroring the PlaneFitter/RegionGrower
// precedent (AGENTS.md architecture rule).

TEST_CASE(SeedGroupPalette_DefaultAssignment_IsDeterministicAndStateless)
{
	// Same groupId always yields the same default index, across independently constructed
	// palette instances (no hidden per-instance counter) -- important because undo/redo can
	// recreate a group with a previously-seen numeric id and must not silently change its color.
	CHECK(SeedGroupPalette::defaultPaletteIndexForGroup(1) == SeedGroupPalette::defaultPaletteIndexForGroup(1),
		"default index for the same group id must be stable");

	SeedGroupPalette paletteA;
	SeedGroupPalette paletteB;
	CHECK(paletteA.paletteIndexForGroup(5) == paletteB.paletteIndexForGroup(5),
		"two fresh palettes must agree on the default index for the same group id");
}

TEST_CASE(SeedGroupPalette_DefaultAssignment_WrapsAroundPaletteSize)
{
	// Groups 1..12 must occupy all 12 distinct palette slots (no two share a default color),
	// and group 13 must wrap back to the same slot as group 1.
	SeedGroupPalette palette;
	for (int g = 1; g <= SeedGroupPalette::kPaletteSize; ++g)
	{
		for (int h = g + 1; h <= SeedGroupPalette::kPaletteSize; ++h)
		{
			CHECK(palette.paletteIndexForGroup(g) != palette.paletteIndexForGroup(h),
				"groups within one full palette cycle must get distinct default indices");
		}
	}

	CHECK(palette.paletteIndexForGroup(1) == palette.paletteIndexForGroup(SeedGroupPalette::kPaletteSize + 1),
		"the (kPaletteSize + 1)-th group must wrap back to the same default index as the first");
}

TEST_CASE(SeedGroupPalette_PaletteColorsAreAllDistinct)
{
	// D12 requires 12 mutually distinguishable colors -- a basic necessary condition is that no
	// two of the fixed entries are bit-identical (distinguishability itself isn't mechanically
	// checkable here, but an accidental duplicate would be a clear-cut bug this test catches).
	for (int i = 0; i < SeedGroupPalette::kPaletteSize; ++i)
	{
		for (int j = i + 1; j < SeedGroupPalette::kPaletteSize; ++j)
		{
			CHECK(SeedGroupPalette::paletteColor(i) != SeedGroupPalette::paletteColor(j),
				"every fixed palette entry must be a distinct color");
		}
	}
}

TEST_CASE(SeedGroupPalette_SetPaletteIndexForGroup_OverridesDefault)
{
	SeedGroupPalette palette;
	const int groupId = 3;
	const int defaultIndex = palette.paletteIndexForGroup(groupId);
	const int otherIndex = (defaultIndex + 1) % SeedGroupPalette::kPaletteSize;

	palette.setPaletteIndexForGroup(groupId, otherIndex);

	CHECK(palette.paletteIndexForGroup(groupId) == otherIndex,
		"an explicit palette index assignment must override the default");
	CHECK(palette.colorForGroup(groupId) == SeedGroupPalette::paletteColor(otherIndex),
		"colorForGroup() must reflect the explicitly assigned palette entry");
	CHECK(!palette.hasCustomColor(groupId), "a palette-index assignment is not a custom color");
}

TEST_CASE(SeedGroupPalette_CustomColor_OverridesPaletteAndIsFlagged)
{
	SeedGroupPalette palette;
	const int groupId = 7;
	const RgbColor custom{ 12, 34, 56 };

	palette.setCustomColor(groupId, custom);

	CHECK(palette.hasCustomColor(groupId), "setCustomColor() must mark the group as custom-colored");
	CHECK(palette.colorForGroup(groupId) == custom, "colorForGroup() must return the exact custom color");
}

TEST_CASE(SeedGroupPalette_SetPaletteIndexForGroup_ClearsPriorCustomColor)
{
	// D12: palette selection and "Custom..." are mutually exclusive per group -- switching a
	// group back to a palette entry after it had a custom color must actually take effect, not
	// leave the custom color silently in charge.
	SeedGroupPalette palette;
	const int groupId = 2;
	palette.setCustomColor(groupId, RgbColor{ 200, 100, 50 });
	CHECK(palette.hasCustomColor(groupId), "sanity check: custom color must be in effect before the override");

	palette.setPaletteIndexForGroup(groupId, 4);

	CHECK(!palette.hasCustomColor(groupId), "assigning a palette index must clear the custom-color flag");
	CHECK(palette.colorForGroup(groupId) == SeedGroupPalette::paletteColor(4),
		"colorForGroup() must return the newly assigned palette entry, not the stale custom color");
}

TEST_CASE(SeedGroupPalette_ForgetGroup_RestoresDeterministicDefault)
{
	SeedGroupPalette palette;
	const int groupId = 9;
	const int defaultIndex = palette.paletteIndexForGroup(groupId);
	palette.setCustomColor(groupId, RgbColor{ 1, 2, 3 });

	palette.forgetGroup(groupId);

	CHECK(!palette.hasCustomColor(groupId), "forgetGroup() must drop a previously set custom color");
	CHECK(palette.paletteIndexForGroup(groupId) == defaultIndex,
		"forgetGroup() must fall back to the same deterministic default as before any assignment");
}

TEST_CASE(SeedGroupPalette_Clear_DropsAllAssignments)
{
	SeedGroupPalette palette;
	palette.setPaletteIndexForGroup(1, 5);
	palette.setCustomColor(2, RgbColor{ 9, 9, 9 });

	palette.clear();

	CHECK(palette.paletteIndexForGroup(1) == SeedGroupPalette::defaultPaletteIndexForGroup(1),
		"clear() must reset group 1 back to its deterministic default");
	CHECK(!palette.hasCustomColor(2), "clear() must drop group 2's custom color");
}
