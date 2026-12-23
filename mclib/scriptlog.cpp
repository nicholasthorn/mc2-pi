// mclib/scriptlog.cpp: see scriptlog.h

#include "scriptlog.h"

#include <algorithm>
#include <system_error>

namespace fs = std::filesystem;

namespace mc2::scriptlog {

namespace {

bool dosDevice(std::string_view stem)
{
	if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul")
		return true;
	return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '0' && stem[3] <= '9';
}

} // namespace

std::string fileFor(std::string_view name)
{
	if (name.empty() || name.size() > kMaxName || name.back() == '.')
		return {};
	std::string file(name);
	for (char& c : file)
	{
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
		const bool plain = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
		if (!plain)
			return {};
	}
	return dosDevice(std::string_view(file).substr(0, file.find('.'))) ? std::string() : file;
}

bool Names::admit(const std::string& file)
{
	if (used_.contains(file))
		return true;
	if (used_.size() >= kMaxFiles)
		return false;
	used_.insert(file);
	return true;
}

bool Log::open(const fs::path& folder, const std::string& file)
{
	close();
	std::error_code error;
	fs::create_directories(folder, error);
	if (fs::symlink_status(folder, error).type() != fs::file_type::directory)
		return false;
	const fs::path path = folder / file;
	const fs::file_type type = fs::symlink_status(path, error).type();
	if (type != fs::file_type::not_found &&
		(type != fs::file_type::regular || fs::hard_link_count(path, error) != 1 || error))
		return false;
	out_.clear();
	out_.open(path, std::ios::binary | std::ios::trunc);
	return out_.is_open();
}

void Log::write(std::string_view text)
{
	if (!out_.is_open())
		return;
	text = text.substr(0, std::min(text.size(), kMaxBytes - bytes_));
	out_.write(text.data(), static_cast<std::streamsize>(text.size()));
	bytes_ += text.size();
}

void Log::close()
{
	if (out_.is_open())
		out_.close();
	bytes_ = 0;
}

} // namespace mc2::scriptlog
