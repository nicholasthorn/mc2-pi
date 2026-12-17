#ifndef MODEL_OVERRIDE_SHAPE_H
#define MODEL_OVERRIDE_SHAPE_H

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "math/glm_config.h"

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

		// The instance shape after the object's status changed to wrecked
		// (destroyed or disabled) or back to normal: the mod's wreck, none
		// when only the stock object has one (its wreck is drawn), the
		// model again once normal. Unchanged without a model.
		void restate (TG_MultiShape*& shape, bool wrecked, bool stockHasWreck) const;

		// Each frame, after the stock shape's transform: the model takes its
		// draw state and place, and casts the shadow.
		static void follow (TG_MultiShape* model, const TG_MultiShape& stock, bool recalcShadows,
			const glm::vec3& pos, const glm::quat& rot);

		void destroy (void);

	private:
		struct Texture
		{
			std::string			path;		// "" when it has none, or none was found
			bool				alpha = false;
		};

		struct Model
		{
			TG_TypeMultiShape*	shape = nullptr;
			std::vector<Texture> textures;	// one for each of the shape's
		};

		Model intact, wreck;
};

#endif
