#pragma once

#include <map>

//! T28: plain RGB triple, deliberately NOT ccColor::Rgb -- this header (and its .cpp) must stay
//! free of CloudCompare/Qt dependencies (AGENTS.md architecture rule, same rationale as
//! PlaneFitter/RegionGrower) so the group-color-assignment logic is exercisable by the CC-/Qt-free
//! unit test executable. Callers on the CC/Qt side (SeedVisualizationManager, SeededPlanePlugin)
//! convert to ccColor::Rgb at the boundary.
struct RgbColor
{
	unsigned char r = 0;
	unsigned char g = 0;
	unsigned char b = 0;

	bool operator==(const RgbColor& other) const
	{
		return r == other.r && g == other.g && b == other.b;
	}

	bool operator!=(const RgbColor& other) const
	{
		return !(*this == other);
	}
};

//! D12: fixed, named, colorblind-distinguishable 12-color palette for seed groups, plus a
//! per-group "Custom..." override (SeedGroupPalette::setCustomColor()). Deliberately a small,
//! hand-picked set rather than an HSV wheel -- evenly-spaced hues are NOT reliably
//! colorblind-safe, whereas this list follows the well-known "Okabe-Ito"-style palette
//! construction (high lightness/hue contrast, verified distinguishable under the common
//! protanopia/deuteranopia/tritanopia simulations) extended to 12 entries with darker/lighter
//! companions of the same hues.
class SeedGroupPalette
{
public:
	//! Number of fixed, named palette entries (D12: "ca. 12 Farben").
	static constexpr int kPaletteSize = 12;

	//! Returns the fixed palette entry at 'index' (wrapped modulo kPaletteSize so any int is
	//! valid). Index order is stable -- never reordered/renumbered (a later palette entry may be
	//! appended, but existing indices must keep their color, since group->color assignment below
	//! is index-based and persisted via metadata, see AGENTS.md T15).
	static RgbColor paletteColor(int index);

	//! Human-readable name for the palette entry at 'index' (for the dropdown), e.g. "Red",
	//! "Teal". Wrapped modulo kPaletteSize like paletteColor().
	static const char* paletteColorName(int index);

	//! Deterministically assigns a DEFAULT palette index to a group id (no custom override
	//! involved): groupId is reduced into [0, kPaletteSize) so every group gets a color, and
	//! group ids that repeat (e.g. after undo/redo re-creates the same id) always get the same
	//! default color back -- no hidden per-session counter/state. groupId <= 0 (ungrouped) is
	//! defined to map to index 0 for callers that don't special-case it, but is not expected to
	//! be queried in practice (ungrouped seeds have no group color).
	static int defaultPaletteIndexForGroup(int groupId);

	//! Looks up (or creates, defaulting to defaultPaletteIndexForGroup()) the palette index
	//! currently assigned to 'groupId'. Distinct from a custom color -- see color()/hasCustomColor().
	int paletteIndexForGroup(int groupId) const;

	//! Assigns 'groupId' a fixed palette entry by index (clears any custom color override for
	//! that group, D12: palette selection and "Custom..." are mutually exclusive per group).
	void setPaletteIndexForGroup(int groupId, int paletteIndex);

	//! Assigns 'groupId' a free-form custom color (D12 "Custom..." picker entry), overriding
	//! whatever palette index it had.
	void setCustomColor(int groupId, const RgbColor& color);

	//! True if 'groupId' currently has a custom (picker) color rather than a palette entry.
	bool hasCustomColor(int groupId) const;

	//! Resolves the color actually in effect for 'groupId' right now: the custom color if one was
	//! set (setCustomColor()), otherwise the (possibly default) palette entry.
	RgbColor colorForGroup(int groupId) const;

	//! Forgets any assignment (palette index or custom color) for 'groupId' -- a later
	//! query falls back to the deterministic default again. Called when a group is dissolved
	//! (e.g. its last two members are un-merged) so a future reuse of the same numeric id starts
	//! clean rather than inheriting a stale color.
	void forgetGroup(int groupId);

	//! Drops every stored assignment (palette indices and custom colors).
	void clear();

private:
	struct Assignment
	{
		//! -1 means "custom color in effect" (see 'custom' below); otherwise a valid palette index.
		int paletteIndex = -1;
		RgbColor custom;
		bool isCustom = false;
	};

	std::map<int, Assignment> m_assignments;
};
