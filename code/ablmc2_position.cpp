// ABL bindings: relative positions to a point or an object.
// Declared in ablmc2_internal.h with the other bindings; registered in initABL (ablmc2.cpp).
#include "ablmc2_internal.h"

//*****************************************************************************

void execGetRelativePositionToPoint (void) {

	//-----------------------------------------------------
	//
	//	Get Relative Position To Point function:
	//
	//		Calcs a position relative to the given point
	//
	//		PARAMS:	real[3]				point
	//
	//				real				angle (-180 <= angle <= 180.0, + is left, - is right)
	//
	//				real				distance (in meters)
	//
	//				integer				flags
	//
	//				real[3]				new point
	//
	//		RETURN: NONE
	//
	//-----------------------------------------------------

	float* pos = ABLi_popRealPtr();
	float angle = ABLi_popReal();
	float distance = ABLi_popReal();
	long flags = ABLi_popInteger();
	float* relPos = ABLi_popRealPtr();

	Stuff::Vector3D curPos;
	curPos.x = pos[0];
	curPos.y = pos[1];
	curPos.z = 0;
	Stuff::Vector3D newPos;
	newPos = relativePositionToPoint(curPos, angle, distance, flags);
	relPos[0] = newPos.x;
	relPos[1] = newPos.y;
	relPos[2] = newPos.z;
}

//*****************************************************************************

void execGetRelativePositionToObject (void) {

	//----------------------------------------------------------------------
	//
	//	Get Relative Position To Object function:
	//
	//		Calcs a position relative to the given object
	//
	//		PARAMS:	integer				object id
	//
	//				real				angle (-180 <= angle <= 180.0, + is left, - is right)
	//
	//				real				distance (in meters)
	//
	//				integer				flags
	//
	//				real[3]				new point
	//
	//		RETURN: NONE
	//
	//----------------------------------------------------------------------

	long objectId = ABLi_popInteger();
	float angle = ABLi_popReal();
	float distance = ABLi_popReal();
	long flags = ABLi_popInteger();
	float* relPos = ABLi_popRealPtr();

	//---------------------------------------------------------------
	// Always write the result: callers (coreEscort) pass an unset
	// local array, and ABL local arrays are not zeroed. Non-movers
	// (e.g. a building to escort) get GameObject::relativePosition.
	relPos[0] = 0.0;
	relPos[1] = 0.0;
	relPos[2] = 0.0;

	GameObjectPtr object = getObject(objectId);
	if (object) {
		Stuff::Vector3D newPos;
		newPos = object->relativePosition(angle, distance, flags);
		relPos[0] = newPos.x;
		relPos[1] = newPos.y;
		relPos[2] = newPos.z;
	}
}
