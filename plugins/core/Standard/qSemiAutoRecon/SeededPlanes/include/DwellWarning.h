#pragma once

#include "FittedPlane.h"

namespace DwellWarning
{
	constexpr float kRmsWarningFactor = 0.15f;
	constexpr float kEigenRatioWarningThreshold = 0.05f;

	inline bool shouldWarn(const FittedPlane& plane, double seedRadius)
	{
		return plane.valid && seedRadius > 0.0
			&& (plane.rmsError > kRmsWarningFactor * static_cast<float>(seedRadius)
				|| plane.eigenValueRatio > kEigenRatioWarningThreshold);
	}
}
