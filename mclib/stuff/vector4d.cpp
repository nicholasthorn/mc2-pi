//===========================================================================//
// File:	vector4d.cc                                                      //
// Contents: Implementation details for vector classes                       //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"stuffheaders.hpp"

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ Vector4D ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

const Vector4D
	Vector4D::Identity(0.0f,0.0f,0.0f,0.0f);

//
//###########################################################################
//###########################################################################
//
bool
	Stuff::Small_Enough(const Vector4D &V,Scalar e)
{
	Check_Object(&V);
	return V.x*V.x + V.y*V.y + V.z*V.z + V.w*V.w <= e;
}

//
//###########################################################################
//###########################################################################
//
bool
	Stuff::Close_Enough(const Vector4D &V1, const Vector4D &V2, Scalar e)
{
	Check_Object(&V1);
	Check_Object(&V2);

	Vector4D v(V1.x-V2.x, V1.y-V2.y, V1.z-V2.z, V1.w-V2.w);
	return Stuff::Small_Enough(v, e);
}

//
//###########################################################################
//###########################################################################
//
#if !defined(Spew)
	void
		Spew(
			const char* group,
			const Vector4D &vector
		)
	{
		Check_Object(&vector);
		SPEW((group, "<%4f,%4f,%4f,%4f>", vector.x, vector.y, vector.z, vector.w));
	}
#endif
