#include "texture_packer.h"

#include "lz.h"

#include <cstring>

#include <zlib.h>

TexturePacker::TexturePacker(unsigned threads, size_t limit) : limit_(limit)
{
	threads_.reserve(threads);
	for (unsigned i = 0; i < threads; i++)
		threads_.emplace_back(&TexturePacker::work, this);
}

TexturePacker::~TexturePacker()
{
	{
		const std::lock_guard<std::mutex> lock(mutex_);
		stop_ = true;
	}
	wake_.notify_all();
	for (std::thread& thread : threads_)
		thread.join();
}

void TexturePacker::work()
{
	std::unique_lock<std::mutex> lock(mutex_);
	while (true) {
		wake_.wait(lock, [this] { return stop_ || !queue_.empty(); });
		if (stop_)
			return;
		const Id id = queue_.front();
		queue_.pop_front();
		run(lock, id);
	}
}

// Compresses one job, already off the queue, with the lock let go meanwhile
void TexturePacker::run(std::unique_lock<std::mutex>& lock, Id id)
{
	Job& job = jobs_.at(id);	// a map's elements stay where they are
	job.state = State::Running;
	lock.unlock();

	// not kept for the next: a large image would leave one its size on every thread
	const auto scratch = std::make_unique_for_overwrite<uint8_t[]>(compressBound(uLong(job.size)));
	Packed packed;
	packed.size = LZCompress(scratch.get(), job.raw.get(), job.size, LZ_COMPRESS_FAST);
	packed.data.reset(static_cast<uint8_t*>(malloc(packed.size)));
	if (packed.data)
		memcpy(packed.data.get(), scratch.get(), packed.size);
	job.raw.reset();

	lock.lock();
	waiting_ -= job.size;
	if (job.state == State::Dropped) {
		jobs_.erase(id);
		return;
	}
	job.packed = std::move(packed);
	job.state = State::Done;
	done_.notify_all();
}

TexturePacker::Id TexturePacker::add(std::unique_ptr<uint8_t[]> raw, size_t size)
{
	std::unique_lock<std::mutex> lock(mutex_);
	if (++last_ == 0)
		++last_;
	const Id id = last_;
	Job& job = jobs_[id];
	job.raw = std::move(raw);
	job.size = size;
	waiting_ += size;
	queue_.push_back(id);
	wake_.notify_one();

	while (!queue_.empty() && (threads_.empty() || (waiting_ > limit_))) {
		const Id oldest = queue_.front();
		queue_.pop_front();
		run(lock, oldest);
	}
	return id;
}

TexturePacker::Packed TexturePacker::take(Id id)
{
	std::unique_lock<std::mutex> lock(mutex_);
	if (!jobs_.contains(id))
		return {};
	Job& job = jobs_.at(id);
	if (job.state == State::Queued) {
		std::erase(queue_, id);
		run(lock, id);
	}
	done_.wait(lock, [&job] { return job.state == State::Done; });
	Packed packed = std::move(job.packed);
	jobs_.erase(id);
	return packed;
}

void TexturePacker::drop(Id id)
{
	const std::lock_guard<std::mutex> lock(mutex_);
	if (!jobs_.contains(id))
		return;
	Job& job = jobs_.at(id);
	if (job.state == State::Running) {
		job.state = State::Dropped;	// run() erases it
		return;
	}
	if (job.state == State::Queued) {
		std::erase(queue_, id);
		waiting_ -= job.size;
	}
	jobs_.erase(id);
}
