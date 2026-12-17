#ifndef MODEL_OVERRIDES_H
#define MODEL_OVERRIDES_H

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Render-only model overrides: a mod's data/model_overrides/models.json, in
// the Vulkan remaster's format, names a .glb to draw in place of a stock
// building or tree (planning/future-features/KTX2-GLTF.md). The stock model
// still decides everything else: footprint, collision, line of sight,
// selection, hits. This part reads the file; no GL, SDL or engine heap.
namespace model_overrides {

struct Record {
	std::string cls;		// "staticprop" or "tree", lower case
	std::string name;		// the appearance it replaces, lower case
	std::string source;		// the .glb, from the game folder
	std::string destroyed;	// the .glb drawn once it is destroyed; "" = the stock one
	bool upAxisY = false;	// "upAxis": "y"
};

// Adds the records of one models.json, found in the folder dir (from the
// game folder, ending without '/'), to records. A record is kept, as in the
// remaster, only when "type" is "model", "renderOnly" is true, "fallback" is
// "stock", "scale" is 1 or absent, "replaces" is "<class>:<name>" and
// "source" is a .glb inside dir; any other is left out with a line in notes
// saying why. Left aside without a note: levels of detail, conditions and
// PBR materials, which need the remaster's renderer.
void parse(std::string_view text, std::string_view dir, std::vector<Record>& records, std::vector<std::string>& notes);

// The record for an appearance, the last one added (a higher mod's file is
// added after a lower one's); nothing when there is none.
std::optional<Record> find(const std::vector<Record>& records, std::string_view cls, std::string_view name);

}

#endif
