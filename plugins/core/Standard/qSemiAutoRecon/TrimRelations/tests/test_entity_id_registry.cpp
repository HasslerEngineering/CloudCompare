#include "TestRunner.h"

#include "../include/EntityIdRegistry.h"

TEST_CASE(Allocate_FirstCallFromZeroYieldsOne)
{
	const EntityIdRegistry::AllocationResult result = EntityIdRegistry::allocate(0);
	CHECK(result.assignedId == 1, "first allocation must be id 1");
	CHECK(result.nextFreeId == 2, "next-free must advance to 2");
}

TEST_CASE(Allocate_ContinuesFromPersistedCounter)
{
	const EntityIdRegistry::AllocationResult result = EntityIdRegistry::allocate(5);
	CHECK(result.assignedId == 5, "must hand out exactly the persisted next-free id");
	CHECK(result.nextFreeId == 6, "next-free must advance by exactly one");
}

TEST_CASE(Allocate_SequentialCallsProduceDistinctIncreasingIds)
{
	int next = 1;
	int previous = 0;
	for (int i = 0; i < 10; ++i)
	{
		const EntityIdRegistry::AllocationResult result = EntityIdRegistry::allocate(next);
		CHECK(result.assignedId > previous, "ids must strictly increase across sequential allocations");
		previous = result.assignedId;
		next = result.nextFreeId;
	}
	CHECK(previous == 10, "ten sequential allocations starting at 1 must end at id 10");
}

TEST_CASE(Allocate_ZeroInputClampedToOne)
{
	// Absent SASR.NextEntityId metadata reads back as 0 (QVariant::toInt() default) -- must not
	// hand out 0 itself (0 doubles as "no id" for callers), and must not produce a negative or
	// zero assignedId.
	const EntityIdRegistry::AllocationResult result = EntityIdRegistry::allocate(0);
	CHECK(result.assignedId == 1, "a zero/absent counter must clamp to the first valid id (1)");
}

TEST_CASE(Allocate_NegativeInputClampedToOne)
{
	// Defensive: corrupted/manually-edited metadata must not produce a negative or zero id.
	const EntityIdRegistry::AllocationResult result = EntityIdRegistry::allocate(-7);
	CHECK(result.assignedId == 1, "a negative counter must clamp to the first valid id (1)");
	CHECK(result.nextFreeId == 2, "next-free must still advance normally after clamping");
}

TEST_CASE(Allocate_IsPureAndRepeatable)
{
	// Same input -> same output, every time (the caller -- not this function -- is responsible
	// for persisting nextFreeId before the next call; two calls with the SAME unpersisted input
	// must be indistinguishable, e.g. a caller that reads-then-crashes-before-writing).
	const EntityIdRegistry::AllocationResult first = EntityIdRegistry::allocate(42);
	const EntityIdRegistry::AllocationResult second = EntityIdRegistry::allocate(42);
	CHECK(first.assignedId == second.assignedId, "repeated calls with the same input must agree on assignedId");
	CHECK(first.nextFreeId == second.nextFreeId, "repeated calls with the same input must agree on nextFreeId");
}
