#include "../include/EntityIdRegistry.h"

namespace EntityIdRegistry
{
	AllocationResult allocate(int currentNextFreeId)
	{
		AllocationResult result;
		result.assignedId = (currentNextFreeId >= 1) ? currentNextFreeId : 1;
		result.nextFreeId = result.assignedId + 1;
		return result;
	}
}
