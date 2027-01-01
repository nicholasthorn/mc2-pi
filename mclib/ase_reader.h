// mclib/ase_reader.h
//
// Reading values out of an ASE file's text (3D Studio MAX's ASCII export, a
// model or an animation): find a key, then the numbers or the name after it.
// The 2001 readers ran past the end of a file that was cut short, and copied
// a name or a number of any length into a fixed buffer. These stop at the end
// of the text, and say when there was nothing to read (from the remaster:
// 9c9bb8bc12, de520f0a93, 733de2ba0c, 50a597fa4f).
// Pure logic, for the unit tests.

#ifndef ASE_READER_H
#define ASE_READER_H

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

// The text of the whole file. Nothing, with a line in the log, when it cannot
// be read or is not an ASE file; nothing alone when there is none.
// (tgl_parse.cpp)
std::optional<std::string> loadASEText (const char* fileName);

namespace ase
{

inline bool isNumberCharacter (char c)
{
	return ((c >= '0') && (c <= '9')) || (c == '+') || (c == '-') || (c == '.');
}

inline bool isLetter (char c)
{
	return ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z'));
}

// A place in the text, moved on by what is read there; or no place, when a
// key was not found, where there is nothing to read.
class Reader
{
public:
	Reader (void) = default;
	explicit Reader (std::string_view text) : rest_(text), found_(true) {}

	explicit operator bool (void) const { return found_; }
	std::string_view rest (void) const { return rest_; }

	// The place just past the next key.
	Reader after (std::string_view key) const
	{
		const std::size_t at = rest_.find(key);
		return (at == std::string_view::npos) ? Reader() : Reader(rest_.substr(at + key.size()));
	}

	// That many characters on, or the end.
	void skip (std::size_t length)
	{
		rest_.remove_prefix(std::min(length, rest_.size()));
	}

	// The next number, wherever it starts. Nothing, too, for one that no
	// float can hold.
	std::optional<float> real (void)
	{
		const std::string text = number();
		const double value = std::atof(text.c_str());
		if (text.empty() || !((value >= -FLT_MAX) && (value <= FLT_MAX)))
			return std::nullopt;
		return static_cast<float>(value);
	}

	// The next number as a whole one; past the ends of an int, the nearest int.
	std::optional<int> whole (void)
	{
		const std::string text = number();
		if (text.empty())
			return std::nullopt;
		return static_cast<int>(std::clamp<long>(std::strtol(text.c_str(), nullptr, 10), INT_MIN, INT_MAX));
	}

	// The next run of letters and underscores, which starts with a letter;
	// empty when there is none.
	std::string_view word (void) const
	{
		const auto start = std::find_if(rest_.begin(), rest_.end(), isLetter);
		const auto end = std::find_if(start, rest_.end(), [](char c) { return !isLetter(c) && (c != '_'); });
		return rest_.substr(start - rest_.begin(), end - start);
	}

	// What the next pair of double quotes holds; empty when there is no quote.
	std::string_view name (void) const
	{
		const Reader start = after("\"");
		return start.rest_.substr(0, start.rest_.find('"'));
	}

	// The line after this one; empty when this is the last.
	std::string_view nextLine (void) const
	{
		const Reader start = after("\n");
		return start.rest_.substr(0, start.rest_.find('\n'));
	}

private:
	std::string number (void)
	{
		const auto start = std::find_if(rest_.begin(), rest_.end(), isNumberCharacter);
		const auto end = std::find_if_not(start, rest_.end(), isNumberCharacter);
		std::string text(start, end);
		if (!text.empty())
			rest_.remove_prefix(end - rest_.begin());
		return text;
	}

	std::string_view rest_;
	bool found_ = false;
};

// A name into a char array, cut to fit.
template <std::size_t N> void copyName (char (&result)[N], std::string_view name)
{
	result[name.copy(result, N - 1)] = '\0';
}

} // namespace ase

#endif // ASE_READER_H
