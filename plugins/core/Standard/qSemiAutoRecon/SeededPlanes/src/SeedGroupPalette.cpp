#include "../include/SeedGroupPalette.h"

namespace
{
	struct NamedColor
	{
		RgbColor color;
		const char* name;
	};

	// D12: 12 fixed, named entries. Chosen for mutual distinguishability under protanopia/
	// deuteranopia/tritanopia simulation (Okabe-Ito-style base hues), extended with darker/lighter
	// companions to reach 12 while keeping every pair visually separable (not just the base 8).
	// Order is stable (see header doc comment) -- append-only if ever extended.
	constexpr NamedColor kPalette[SeedGroupPalette::kPaletteSize] =
	{
		{ { 230, 159,   0 }, "Orange" },
		{ {  86, 180, 233 }, "Sky Blue" },
		{ {   0, 158, 115 }, "Bluish Green" },
		{ { 240, 228,  66 }, "Yellow" },
		{ {   0, 114, 178 }, "Blue" },
		{ { 213,  94,   0 }, "Vermillion" },
		{ { 204, 121, 167 }, "Reddish Purple" },
		{ {   0,   0,   0 }, "Black" },
		{ { 153, 153, 153 }, "Gray" },
		{ { 100,  0,   0 }, "Dark Red" },
		{ {   0,  73,  73 }, "Dark Teal" },
		{ { 178, 178, 178 }, "Light Gray" }
	};
}

RgbColor SeedGroupPalette::paletteColor(int index)
{
	int wrapped = index % kPaletteSize;
	if (wrapped < 0)
	{
		wrapped += kPaletteSize;
	}
	return kPalette[wrapped].color;
}

const char* SeedGroupPalette::paletteColorName(int index)
{
	int wrapped = index % kPaletteSize;
	if (wrapped < 0)
	{
		wrapped += kPaletteSize;
	}
	return kPalette[wrapped].name;
}

int SeedGroupPalette::defaultPaletteIndexForGroup(int groupId)
{
	if (groupId <= 0)
	{
		return 0;
	}

	// Deterministic, stateless: same groupId always maps to the same default index, including
	// after undo/redo recreates a group with the same numeric id (SeedManager never reuses a
	// *seed* id, but a groupId can be re-derived to the same value in a fresh capture sequence).
	return (groupId - 1) % kPaletteSize;
}

int SeedGroupPalette::paletteIndexForGroup(int groupId) const
{
	auto it = m_assignments.find(groupId);
	if (it != m_assignments.end() && !it->second.isCustom)
	{
		return it->second.paletteIndex;
	}

	return defaultPaletteIndexForGroup(groupId);
}

void SeedGroupPalette::setPaletteIndexForGroup(int groupId, int paletteIndex)
{
	Assignment& assignment = m_assignments[groupId];
	assignment.isCustom = false;
	assignment.paletteIndex = paletteIndex % kPaletteSize;
	if (assignment.paletteIndex < 0)
	{
		assignment.paletteIndex += kPaletteSize;
	}
}

void SeedGroupPalette::setCustomColor(int groupId, const RgbColor& color)
{
	Assignment& assignment = m_assignments[groupId];
	assignment.isCustom = true;
	assignment.custom = color;
}

bool SeedGroupPalette::hasCustomColor(int groupId) const
{
	auto it = m_assignments.find(groupId);
	return it != m_assignments.end() && it->second.isCustom;
}

RgbColor SeedGroupPalette::colorForGroup(int groupId) const
{
	auto it = m_assignments.find(groupId);
	if (it != m_assignments.end() && it->second.isCustom)
	{
		return it->second.custom;
	}

	return paletteColor(paletteIndexForGroup(groupId));
}

void SeedGroupPalette::forgetGroup(int groupId)
{
	m_assignments.erase(groupId);
}

void SeedGroupPalette::clear()
{
	m_assignments.clear();
}
