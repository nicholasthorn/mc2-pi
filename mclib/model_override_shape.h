#ifndef MODEL_OVERRIDE_SHAPE_H
#define MODEL_OVERRIDE_SHAPE_H

#include <cstdint>
#include <string>
#include <string_view>

class TG_TypeMultiShape;
class TG_MultiShape;

// A building's or tree's render-only model from a mod (model_overrides.h): a
// .glb drawn in place of the stock shape, which stays what the game measures,
// selects, marks passable and hits. Without a mod that names one, nothing
// here does anything.
class ModelOverrideShapes
{
	public:
		ModelOverrideShapes (void) = default;
		ModelOverrideShapes (const ModelOverrideShapes&) = delete;
		ModelOverrideShapes& operator= (const ModelOverrideShapes&) = delete;
		~ModelOverrideShapes (void)
		{
			destroy();
		}

		// Reads the models a mod gives the stock shape shapeName, as a
		// building ("staticProp:", or "tree:" for a building that uses a
		// tree's shape) or as a tree. A model that cannot be read is logged
		// and the stock one drawn.
		void load (std::string_view shapeName, bool isTree);

		// Logs, when a mod gives shapeName a model, that it is not used and
		// why: the stock one is drawn.
		void refuse (std::string_view shapeName, std::string_view why);

		// The colours lit windows and lamps take (TG_TypeShape::SetLightRGBs).
		void setLightRGBs (uint32_t hotPink, uint32_t hotGreen, uint32_t hotYellow);

		bool present (void) const
		{
			return intact.shape != nullptr;
		}

		// An instance of the model for the intact or the destroyed state,
		// its textures loaded, or nullptr when the mod gives none for that
		// state (the stock shape is drawn).
		TG_MultiShape* create (bool destroyed) const;

		void destroy (void);

	private:
		struct Model
		{
			TG_TypeMultiShape*	shape = nullptr;
			std::string			dir;		// where its textures are looked for first, ending in '/'
		};

		Model intact, wreck;
};

#endif
