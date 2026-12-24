#ifndef TEXTURE_PACKER_H
#define TEXTURE_PACKER_H

// Compresses textures for the texture manager's copies in RAM, on a few threads
// while the mission goes on loading (planning/future-features/MISSION-PRELOAD.md,
// option C). A texture is handed over with add() and collected with take(), which
// waits if it must. The bytes are LZCompress's, however many threads there are.
// Everything here is called from one thread; the workers touch only the pixels.

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class TexturePacker
{
public:
	using Id = uint32_t;	// 0: none

	struct FreeDeleter { void operator()(uint8_t* data) const { free(data); } };
	struct Packed
	{
		std::unique_ptr<uint8_t, FreeDeleter> data;	// from malloc; null when out of memory
		size_t size = 0;
	};

	// threads: 0 compresses in add(). limit: how many bytes may wait before
	// add() lends a hand, so that a slow device does not fill its memory.
	explicit TexturePacker(unsigned threads, size_t limit = size_t(32) << 20);
	~TexturePacker();
	TexturePacker(const TexturePacker&) = delete;
	TexturePacker& operator=(const TexturePacker&) = delete;

	Id add(std::unique_ptr<uint8_t[]> raw, size_t size);
	Packed take(Id id);
	void drop(Id id);	// not wanted any more; nothing to wait for

private:
	enum class State : uint8_t { Queued, Running, Done };
	struct Job
	{
		std::unique_ptr<uint8_t[]> raw;
		size_t size = 0;
		Packed packed;
		State state = State::Queued;
		bool dropped = false;
	};

	void work();
	void run(std::unique_lock<std::mutex>& lock, Id id, std::vector<uint8_t>& scratch);

	const size_t limit_;
	std::mutex mutex_;
	std::condition_variable wake_;	// a job is queued, or stop
	std::condition_variable done_;	// a job has finished
	std::map<Id, Job> jobs_;
	std::deque<Id> queue_;
	size_t waiting_ = 0;		// raw bytes queued or being compressed
	Id last_ = 0;
	bool stop_ = false;
	std::vector<uint8_t> scratch_;	// the calling thread's
	std::vector<std::thread> threads_;
};

#endif
