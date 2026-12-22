// code/savewalk.h -- reads a packet file's packets in order, checking each
// against what a reader expects before the reader gets it (savecheck.cpp).
#pragma once

#include "packet.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace mc2::save {

// Every step returns whether the walk is still good. The first packet that is
// not as expected ends it: why() says which, and later steps do nothing.
class SaveWalk
{
public:
	SaveWalk(PacketFile& file, long firstPacket) : file(file), packet(firstPacket) {}

	bool good() const { return reason.empty(); }
	const std::string& why() const { return reason; }
	long at() const { return packet; }		// the next packet
	long capacity() const { return file.getNumPackets(); }
	const std::vector<unsigned char>& data() const { return bytes; }	// the last one read

	// A packet with something in it, which unpacks to the size it says.
	bool any(std::string_view what)
	{
		return next(what) && (!bytes.empty() || fail(what, "is missing"));
	}

	// One that may be empty.
	bool slot(std::string_view what) { return next(what); }

	bool sized(std::string_view what, std::size_t size)
	{
		return any(what) && (bytes.size() == size || fail(what, wrongSize(size)));
	}

	template <class T>
	std::optional<T> record(std::string_view what)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		if (!sized(what, sizeof(T)))
			return std::nullopt;
		T out;
		std::memcpy(static_cast<void*>(&out), bytes.data(), sizeof(out));
		return out;
	}

	// A number: 4 bytes, or the 8 of a `long` in an older Linux save.
	std::optional<int32_t> number(std::string_view what)
	{
		if (!any(what))
			return std::nullopt;
		if (bytes.size() != 4 && bytes.size() != 8)
		{
			fail(what, wrongSize(4));
			return std::nullopt;
		}
		int32_t out = 0;
		std::memcpy(&out, bytes.data(), sizeof(out));
		return out;
	}

	// A packet that `ok` says a reader of its own has read.
	bool step(std::string_view what, bool ok)
	{
		if (!good())
			return false;
		if (!ok)
			return fail(what, "cannot be read");
		++packet;
		return true;
	}

	bool require(std::string_view what, bool ok, std::string_view problem)
	{
		return good() && (ok || fail(what, problem));
	}

private:
	PacketFile& file;
	long packet;
	std::vector<unsigned char> bytes;
	std::string reason;

	bool fail(std::string_view what, std::string_view problem)
	{
		reason = "its ";
		reason.append(what).append(" ").append(problem).append(" (packet ").append(std::to_string(packet)).append(")");
		return false;
	}

	std::string wrongSize(std::size_t want) const
	{
		return "has " + std::to_string(bytes.size()) + " bytes, not " + std::to_string(want);
	}

	bool next(std::string_view what)
	{
		if (!good())
			return false;
		bytes.clear();
		// past the table seekPacket is a STOP, which ends the game
		if (packet < 0 || packet >= file.getNumPackets())
			return fail(what, "is missing");
		// (an empty slot with nothing after it does not seek)
		const bool found = file.seekPacket(static_cast<int>(packet)) == NO_ERR;
		if (!found && file.getStorageType() != STORAGE_TYPE_NUL)
			return fail(what, "cannot be read");
		if (found && file.getPacketSize() > 0)
		{
			bytes.resize(static_cast<std::size_t>(file.getPacketSize()));
			if (file.readPacket(static_cast<int>(packet), bytes.data()) != file.getPacketSize())
				return fail(what, "is damaged");
		}
		++packet;
		return true;
	}
};

} // namespace mc2::save
