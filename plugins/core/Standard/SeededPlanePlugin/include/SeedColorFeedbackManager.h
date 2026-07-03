#pragma once

#include <QString>

#include <vector>

class ccPointCloud;

//! Maintains a "Seed ID" scalar field on the active cloud so captured seed
//! regions are visible as per-seed colors, without permanently altering the
//! cloud's own display state.
class SeedColorFeedbackManager
{
public:
	SeedColorFeedbackManager() = default;

	//! Assigns 'seedId' to the given point indices in the "Seed ID" scalar field of 'cloud'.
	/** Creates the field (all points NaN) on first use, or reuses/resets an existing one of
	    the same name. Points shared with an earlier seed are overwritten (last capture wins).
	**/
	void applySeed(ccPointCloud* cloud, int seedId, const std::vector<unsigned>& pointIndices);

	//! Removes the "Seed ID" scalar field from 'cloud' and restores the display state that
	//! was active before the first call to applySeed() since construction/the last clear().
	/** No-op if applySeed() was never called (or clear() was already called). **/
	void clear(ccPointCloud* cloud);

private:
	bool m_active = false;
	bool m_ownFieldInitialized = false;
	bool m_hadOriginalDisplayedSF = false;
	QString m_originalDisplayedSFName;
	bool m_originalSFShown = false;
	bool m_originalColorsShown = false;
};
