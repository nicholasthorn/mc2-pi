// code/movesavebounds.h
//
// Range checks for the counters a saved game restores into fixed arrays
// (MechWarrior::copyFromData) or uses to size a list. Pure logic, so the unit
// tests can reach it.

#ifndef MOVESAVEBOUNDS_H
#define MOVESAVEBOUNDS_H

// count entries of an array of capacity, with cur the entry being worked on.
// cur may equal count (finished), and may be left over from an earlier, longer
// path while count has been reset (calcMovePath clears only the count), but it
// must never index past the array.
inline bool savedStepsValid(long count, long cur, long capacity)
{
	if (count < 0 || count > capacity || cur < 0)
		return false;
	return cur < capacity || cur == count;
}

// a count with no "current" entry
inline bool savedCountValid(long count, long capacity)
{
	return count >= 0 && count <= capacity;
}

// A count of saved list entries (variants, pilots, inventory, campaign groups
// and missions, mission parts) drives a loop or sizes an allocation. The
// shipped data has about a hundred at most.
inline constexpr long MAX_SAVED_LIST_COUNT = 4096;

inline bool savedListCountValid(long count)
{
	return savedCountValid(count, MAX_SAVED_LIST_COUNT);
}

// an index into an array of capacity, or -1 for none
inline bool savedIndexValid(long index, long capacity)
{
	return index >= -1 && index < capacity;
}

// The global route of saved move orders: its step counters and the global
// step of both move paths. A game route may be longer than a save holds, and
// counters reset with the route (calcMovePath clears only the count) may
// still point past it, so saving checks this as loading does.
inline bool savedGlobalPathValid(long numSteps, long curStep, long pathStep0,
	long pathStep1, long capacity)
{
	return savedStepsValid(numSteps, curStep, capacity) &&
		savedIndexValid(pathStep0, capacity) && savedIndexValid(pathStep1, capacity);
}

#endif
