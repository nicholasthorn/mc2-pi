#include "model_overrides.h"

#include "json_value.h"

#include <filesystem>

namespace model_overrides {

namespace {

std::string lower(std::string_view s)
{
	std::string out(s);
	for (char& c : out)
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
	return out;
}

std::string trim(std::string_view s)
{
	while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
		s.remove_prefix(1);
	while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
		s.remove_suffix(1);
	return std::string(s);
}

// A path inside the folder: relative, with no "..", no drive and no empty
// part, '\' read as '/'. "" when it is not one, or not a .glb.
std::string modelPath(std::string_view dir, std::string_view source)
{
	std::string path = trim(source);
	for (char& c : path)
		if (c == '\\')
			c = '/';
	if (path.empty() || path.front() == '/' || path.find(':') != std::string::npos || path.size() < 5
		|| lower(path.substr(path.size() - 4)) != ".glb")
		return std::string();
	for (size_t start = 0; start <= path.size();) {
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		const std::string_view part = std::string_view(path).substr(start, end - start);
		if (part.empty() || part == "." || part == "..")
			return std::string();
		start = end + 1;
	}
	return (std::filesystem::path(dir) / path).generic_string();
}

}

void parse(std::string_view text, std::string_view dir, std::vector<Record>& records, std::vector<std::string>& notes)
{
	std::string error;
	const std::optional<json::Value> root = json::parse(text, error);
	if (!root) {
		notes.push_back("not read: " + error);
		return;
	}
	if (!(*root)["overrides"].isArray()) {
		notes.push_back("not read: no \"overrides\" list");
		return;
	}
	for (const json::Value& e : (*root)["overrides"].items()) {
		const std::string replaces = e["replaces"].string();
		auto drop = [&](std::string_view why) { notes.push_back(("dropped '" + replaces + "': ").append(why)); };
		if (e["type"].string() != "model") {
			drop("\"type\" is not \"model\"");
			continue;
		}
		if (!e["renderOnly"].isBool() || !e["renderOnly"].boolean()) {
			drop("\"renderOnly\" is not true");
			continue;
		}
		if (e["fallback"].string() != "stock") {
			drop("\"fallback\" is not \"stock\"");
			continue;
		}
		if (e.has("scale") && !(e["scale"].isNumber() && e["scale"].number() == 1.0)) {
			drop("\"scale\" is not 1");
			continue;
		}
		const size_t colon = replaces.find(':');
		Record r;
		r.cls = lower(trim(replaces.substr(0, colon == std::string::npos ? 0 : colon)));
		r.name = colon == std::string::npos ? std::string() : lower(trim(replaces.substr(colon + 1)));
		if (r.name.empty() || (r.cls != "staticprop" && r.cls != "tree" && r.cls != "vehicle")) {
			drop("\"replaces\" is not staticProp:, tree: or vehicle: and a name");
			continue;
		}
		if (e.has("class") && lower(e["class"].string()) != r.cls) {
			drop("\"class\" is not the one in \"replaces\"");
			continue;
		}
		if (r.cls == "vehicle") {
			drop("vehicle models are not drawn by this renderer");
			continue;
		}
		r.source = modelPath(dir, e["source"].string());
		if (r.source.empty()) {
			drop("\"source\" is not a .glb inside the mod's model_overrides folder");
			continue;
		}
		const json::Value& destroyed = e["destroyed"];
		if (destroyed.isObject()) {
			r.destroyed = modelPath(dir, destroyed["source"].string());
			if (r.destroyed.empty())
				notes.push_back("'" + replaces + "': its destroyed \"source\" is not a .glb inside the folder; the stock wreck is drawn");
		}
		r.upAxisY = lower(e["upAxis"].string()) == "y";
		records.push_back(std::move(r));
	}
}

std::optional<Record> find(const std::vector<Record>& records, std::string_view cls, std::string_view name)
{
	const std::string c = lower(cls), n = lower(name);
	for (size_t i = records.size(); i-- > 0;)
		if (records[i].cls == c && records[i].name == n)
			return records[i];
	return std::nullopt;
}

}
