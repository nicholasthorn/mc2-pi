// mclib/ablorders.h: the orders a script's state has finished, which
// ABLi_saveEnvironment leaves out (its records are fixed).
#pragma once

#include <cstdint>

// 32 of them, so that the state goes on from the next. A word not listed is 0.
struct ABLOrdersDone
{
	long script = 0;	// its place among the running scripts, which a load keeps
	long word = 0;
	uint32_t flags = 0;
	bool operator==(const ABLOrdersDone&) const = default;
};
