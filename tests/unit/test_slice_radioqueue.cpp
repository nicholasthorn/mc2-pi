// tests/unit/test_slice_radioqueue.cpp
//
// GameSoundSystem's queue of radio messages (code/gamesound.cpp), compiled
// from a source slice. Ported from the Vulkan remaster (ca565d186): with the
// queue full, a more urgent message lost the last two, one of them without
// being freed or its pilot told.

#include "doctest.h"

#include <cstdint>
#include <vector>

namespace
{

constexpr int MAX_QUEUED_MESSAGES = 4;
constexpr int MSG_TOTAL_MSGS = 1000;
constexpr long NO_ERR = 0;

struct Pilot
{
	int told = 0;
	void clearMessagePlaying() { told++; }
};

struct RadioData
{
	int msgId = 0;
	int turnQueued = 0;
	unsigned priority = 0;
	Pilot* pilot = nullptr;
};

std::vector<RadioData*> freed;
void freeRadioData(RadioData* message)
{
	freed.push_back(message);
}

struct GameSoundSystem
{
	RadioData* queue[MAX_QUEUED_MESSAGES] = {};
	unsigned long messagesInQueue = 0;

	void removeCurrentMessage() {}
	void removeQueuedMessage(long msgNumber);
	long queueRadioMessage(RadioData* msgData);
};

#include "radio_remove_queued.inc"
#include "radio_queue.inc"

struct Fixture
{
	Pilot pilots[6];
	RadioData messages[6];
	GameSoundSystem sound;

	Fixture()
	{
		freed.clear();
		for (int i = 0; i < 6; i++)
		{
			messages[i].msgId = i;
			messages[i].priority = 3;
			messages[i].pilot = &pilots[i];
		}
	}
	std::vector<int> order() const
	{
		std::vector<int> ids;
		for (const RadioData* message : sound.queue)
		{
			if (message)
				ids.push_back(message->msgId);
		}
		return ids;
	}
};

} // namespace

TEST_CASE("radio queue: an urgent message goes ahead of the others")
{
	Fixture f;
	f.sound.queueRadioMessage(&f.messages[0]);
	f.sound.queueRadioMessage(&f.messages[1]);
	f.messages[2].priority = 1;
	CHECK(f.sound.queueRadioMessage(&f.messages[2]) == NO_ERR);
	CHECK(f.order() == std::vector<int>{2, 0, 1});
	CHECK(f.sound.messagesInQueue == 3);
	CHECK(freed.empty());
}

TEST_CASE("radio queue: full, an urgent message drops only the last one, and frees it")
{
	Fixture f;
	for (int i = 0; i < MAX_QUEUED_MESSAGES; i++)
		f.sound.queueRadioMessage(&f.messages[i]);
	f.messages[4].priority = 1;
	CHECK(f.sound.queueRadioMessage(&f.messages[4]) == NO_ERR);
	CHECK(f.order() == std::vector<int>{4, 0, 1, 2});
	CHECK(f.sound.messagesInQueue == 4);
	CHECK(freed == std::vector<RadioData*>{&f.messages[3]});
	CHECK(f.pilots[3].told == 1);
	CHECK(f.pilots[2].told == 0);
}

TEST_CASE("radio queue: full, a message that is no more urgent is refused")
{
	Fixture f;
	for (int i = 0; i < MAX_QUEUED_MESSAGES; i++)
		f.sound.queueRadioMessage(&f.messages[i]);
	CHECK(f.sound.queueRadioMessage(&f.messages[4]) != NO_ERR);
	CHECK(f.order() == std::vector<int>{0, 1, 2, 3});
	CHECK(freed.empty());
}
