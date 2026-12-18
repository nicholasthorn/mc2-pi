#ifndef MODEL_OVERRIDE_SHAPE_H
#define MODEL_OVERRIDE_SHAPE_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class TG_TypeMultiShape;
class TG_MultiShape;

// One model from a mod: its shape and its textures' files.
class ModelOverride
{
	public:
		bool present (void) const
		{
			return shape != nullptr;
		}

		// An instance, its textures loaded: the model a shape of the stock
		// type it replaces draws in its place (TG_MultiShape::DrawnModel).
		TG_MultiShape* create (void) const;

	private:
		friend class ModelOverrideShapes;

		struct Texture
		{
			std::string			path;		// "" when it has none, or none was found
			bool				alpha = false;
		};

		TG_TypeMultiShape*		shape = nullptr;
		std::vector<Texture>	textures;	// one for each of the shape's
};

// A building's or tree's render-only models from a mod (model_overrides.h):
// .glb files drawn in place of the stock shapes, which stay what the game
// measures, selects, marks passable and hits. The stock shape types point at
// them (TG_TypeMultiShape::drawnAs), and each instance of those draws the
// model in its own place. Without a mod that names one, nothing here does
// anything.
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

		// Points the stock types at the models: each level of detail of the
		// intact shape (count of them, any NULL) at the model, and the stock
		// wreck at the mod's (none: the stock wreck is drawn). Where there is
		// no stock wreck, the intact shapes take the mod's wreck once the
		// object is wrecked (TG_MultiShape::SetWrecked), and without one the
		// model stays. Does nothing without a model.
		void attach (TG_TypeMultiShape* const* intactTypes, int count, TG_TypeMultiShape* stockWreck) const;

		void destroy (void);

	private:
		ModelOverride intact, wreck;
};

#endif
