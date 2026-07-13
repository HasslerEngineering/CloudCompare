#pragma once

//! B34a: pure RMS/NDT -> traffic-light-color mapping, extracted out of SeededPlanePlugin.cpp's
//! former anonymous-namespace rmsFeedbackColor() (Qt/ccColor::Rgb-bound, untestable in the
//! CC-/Qt-free SeededPlanePluginTests executable) so the mapping itself -- the actual subject of
//! the B34a "constant end colors" hypothesis (H-C) -- can be exercised directly with unit tests,
//! following the same free-function-in-its-own-header pattern as DwellWarning.h.
namespace SeedColorMapping
{
	//! Three-band result of the mapping: kept as its own enum (rather than baking an RGB triple
	//! in here) so this header stays completely free of any color-representation type -- the
	//! Qt/CC-side caller (SeededPlanePlugin.cpp) maps each band to its own ccColor::Rgb constant.
	enum class Band
	{
		Green,
		Yellow,
		Red
	};

	//! B34a root-cause fix: the ORIGINAL T26 defaults (green <= 0.005, red >= 0.02) were revised
	//! (commit ecd3ba93, "vorheriger Wortlaut war widerspruechlich ueberlappend") purely as a
	//! spinbox range/precision cleanup, without re-checking them against the auto Max. Normal
	//! Distance formula introduced the same day (SeededPlanePlugin.cpp's
	//! `params.maxNormalDistance = std::max(2.0 * plane.rmsError, 1.0e-6)` when the user leaves
	//! "Max. Normal Distance" at its "Auto" default of 0). For that (default!) path, ndt is BY
	//! CONSTRUCTION about 2x the pre-growth rms, so rms/ndt starts at ~0.5 and can only rise
	//! toward 1.0 as growth proceeds (the region-growing acceptance test itself hard-stops once a
	//! candidate point's distance would reach ndt) -- ratios of 0.005 or 0.02 are simply
	//! unreachable in that regime, so the marker was landing in the Red band on essentially every
	//! auto-NDT fit, regardless of how planar the surface actually was. These revised defaults
	//! (0.6 / 0.85) instead bracket the auto-NDT ratio's real operating range [0.5, 1.0] into
	//! three visually distinguishable bands, while remaining exactly as meaningful as before for
	//! a manually configured (non-auto) NDT: rms/ndt is still "how much of the user's own accepted
	//! tolerance the fit actually used", green/yellow/red just now trigger at the thresholds that
	//! make that ratio discriminate in practice instead of saturating at Red immediately.
	constexpr double kDefaultGreenFactor = 0.6;
	constexpr double kDefaultRedFactor = 0.85;

	//! Classifies rms/ndt into a traffic-light band. ndt <= 0 is degenerate (no threshold to be a
	//! ratio of) -- callers must guard against that themselves (unchanged contract from the
	//! pre-B34a rmsFeedbackColor(), which only ever ran under `usedParameters.effectiveNormalDistance
	//! > 0.0`); this function assumes ndt > 0 and greenFactor <= redFactor (both dialog-enforced:
	//! the spinboxes share the same [0.0001, 10.0] range, and the caller is responsible for the
	//! overlap invariant since the header intentionally stays free of dialog/Qt validation code).
	inline Band classify(double rms, double ndt, double greenFactor, double redFactor)
	{
		const double ratio = rms / ndt;
		if (ratio <= greenFactor)
		{
			return Band::Green;
		}
		if (ratio < redFactor)
		{
			return Band::Yellow;
		}
		return Band::Red;
	}
}
