#include "../include/SeedColorFeedbackManager.h"

#include <ccGenericGLDisplay.h>
#include <ccPointCloud.h>
#include <ccScalarField.h>

#include <CCConst.h>

namespace
{
	const char* const kSeedIdScalarFieldName = "Seed ID";
}

void SeedColorFeedbackManager::applySeed(ccPointCloud* cloud, int seedId, const std::vector<unsigned>& pointIndices)
{
	if (!cloud || pointIndices.empty())
	{
		return;
	}

	if (!m_active)
	{
		ccScalarField* currentSF = cloud->getCurrentDisplayedScalarField();
		m_hadOriginalDisplayedSF = (currentSF != nullptr);
		m_originalDisplayedSFName = m_hadOriginalDisplayedSF ? QString::fromStdString(currentSF->getName()) : QString();
		m_originalSFShown = cloud->sfShown();
		m_originalColorsShown = cloud->colorsShown();
		m_active = true;
	}

	int sfIdx = cloud->getScalarFieldIndexByName(kSeedIdScalarFieldName);
	CCCoreLib::ScalarField* sf = nullptr;
	if (sfIdx < 0)
	{
		sfIdx = cloud->addScalarField(kSeedIdScalarFieldName);
		if (sfIdx < 0)
		{
			return;
		}
		sf = cloud->getScalarField(sfIdx);
		sf->fill(CCCoreLib::NAN_VALUE);
	}
	else
	{
		sf = cloud->getScalarField(sfIdx);
		if (!m_ownFieldInitialized)
		{
			// Reuse an existing field of the same name (e.g. left over from an earlier
			// session) rather than duplicating it: it predates the current seed set, so
			// reset it once before this session starts writing to it.
			sf->fill(CCCoreLib::NAN_VALUE);
		}
	}

	if (!sf)
	{
		return;
	}

	m_ownFieldInitialized = true;

	for (unsigned index : pointIndices)
	{
		if (index < sf->currentSize())
		{
			sf->setValue(index, static_cast<ScalarType>(seedId));
		}
	}

	sf->computeMinAndMax();

	cloud->setCurrentDisplayedScalarField(sfIdx);
	cloud->showSF(true);

	if (cloud->getDisplay())
	{
		cloud->getDisplay()->redraw(false);
	}
}

void SeedColorFeedbackManager::clear(ccPointCloud* cloud)
{
	if (!m_active)
	{
		return;
	}

	if (cloud)
	{
		const int sfIdx = cloud->getScalarFieldIndexByName(kSeedIdScalarFieldName);
		if (sfIdx >= 0)
		{
			cloud->deleteScalarField(sfIdx);
		}

		const int restoreIdx = m_hadOriginalDisplayedSF ? cloud->getScalarFieldIndexByName(m_originalDisplayedSFName.toStdString()) : -1;
		cloud->setCurrentDisplayedScalarField(restoreIdx);
		cloud->showSF(m_originalSFShown);
		cloud->showColors(m_originalColorsShown);

		if (cloud->getDisplay())
		{
			cloud->getDisplay()->redraw(false);
		}
	}

	m_active = false;
	m_ownFieldInitialized = false;
	m_hadOriginalDisplayedSF = false;
	m_originalDisplayedSFName.clear();
}
