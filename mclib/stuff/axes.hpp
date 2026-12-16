#pragma once
// The engine's base coordinate system, from the deleted vector3d.hpp.

namespace Stuff {

	enum Axes {
		X_Axis,
		Y_Axis,
		Z_Axis,
		W_Axis
	};

	// Forward is +Z, up +Y, left +X. The signs and the opposite axes are in mclib/math/mc2_xform.h.
	#define UP_AXIS Y_Axis
	#define FORWARD_AXIS Z_Axis
	#define LEFT_AXIS X_Axis

}
