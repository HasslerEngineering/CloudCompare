#pragma once

//! B34a: pure RMS/NDT -> traffic-light-color mapping, extracted out of SeededPlanePlugin.cpp's
//! former anonymous-namespace rmsFeedbackColor() (Qt/ccColor::Rgb-bound, untestable in the
//! CC-/Qt-free SeededPlanePluginTests executable) so the mapping itself -- the actual subject of
//! the B34a "constant end colors" hypothesis (H-C) -- can be exercised directly with unit tests,
//! following the same free-function-in-its-own-header pattern as DwellWarning.h.
//!
//! B34b root-cause correction (2026-07-13): B34a kept the ORIGINAL T26 basis -- rms/ndt, a ratio --
//! and only retuned its thresholds (0.6 / 0.85) to the auto-NDT operating range. That basis itself
//! was the bug: in the (default!) auto-NDT path, ndt = 2 * initialRms BY CONSTRUCTION
//! (SeededPlanePlugin.cpp's `params.maxNormalDistance = std::max(2.0 * plane.rmsError, 1.0e-6)`),
//! so rms/ndt measures "how much did RMS grow relative to its OWN pre-growth value", never the
//! surface's absolute fit quality. On a genuinely flat, low-noise wall this ratio still sits
//! structurally in the ~[0.5, 0.85] middle band regardless of how good the fit actually is -- a
//! constant yellow no matter what, which is exactly the symptom Johannes reported after B34a/E2
//! ("eher so ein Gelbton"). B34a fixed a real bug (H-A, no intermediate repaint) and a real
//! diagnosis aid, but it re-tuned the wrong axis -- the ratio-based basis needed replacing, not its
//! thresholds. Indication this was always the intended reading: the ORIGINAL T26 defaults (green
//! <= 0.005, red >= 0.02, commit ecd3ba93's PREDECESSOR) are exactly 5 mm / 20 mm -- almost
//! certainly meant as absolute meter thresholds from the start, with the rms/ndt division being
//! the actual mistake introduced alongside them.
//!
//! Verbindliche Entscheidung der Planungsebene (P18/B34b): classify() now takes the RMS directly,
//! in the project's native unit (meters), against two ABSOLUTE thresholds (also meters) -- no ndt
//! involved at all. This matches both the user's mental model ("color = how far off is the fit,
//! in real-world units") and the Evaluation tab's existing "Warn if RMS >" pattern, which is
//! likewise absolute.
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

	//! B34b defaults, in the project's native unit (meters): 5 mm / 20 mm, matching the ORIGINAL
	//! T26 defaults (0.005 / 0.02) that B34a mistakenly re-derived as ratio thresholds instead of
	//! recognizing as already-absolute meter values. mm<->m conversion for display purposes is the
	//! dialog's job (SeededPlaneDialog.cpp), reusing the single isolated DxfUnits.h factor rather
	//! than duplicating a 1000.0 literal here.
	constexpr double kDefaultGreenThresholdMeters = 0.005;
	constexpr double kDefaultRedThresholdMeters = 0.02;

	//! Classifies an absolute RMS (project unit, meters) into a traffic-light band against two
	//! absolute thresholds (also meters). No ndt/normal-distance involved -- B34b removed that
	//! self-referential basis entirely (see header doc comment above). Callers are responsible for
	//! the overlap invariant greenThreshold <= redThreshold (dialog-enforced, same as before this
	//! header intentionally stays free of dialog/Qt validation code).
	inline Band classify(double rmsMeters, double greenThresholdMeters, double redThresholdMeters)
	{
		if (rmsMeters <= greenThresholdMeters)
		{
			return Band::Green;
		}
		if (rmsMeters < redThresholdMeters)
		{
			return Band::Yellow;
		}
		return Band::Red;
	}
}
