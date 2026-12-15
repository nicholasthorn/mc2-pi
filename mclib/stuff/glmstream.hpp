//===========================================================================//
// File:	glmstream.hpp                                                    //
// Contents: the stream records of the engine math on glm types               //
//===========================================================================//
// From the Vulkan remaster's mclib/stuff/glmstream.hpp (f91877394), for G5 (planning/future-features/STUFF-TO-GLM.md).
// The records are the bytes the Stuff types wrote, so files written before G5 read back the same:
//   a matrix is the 48-byte affine block (the .fx effect libraries, the MLR light records); glm::mat4 is 64 bytes, so
//   only its first three columns go to the stream and column 3 comes back (0, 0, 0, 1). An OBB record is that block,
//   then the 12-byte extents, then the 4-byte radius (64 bytes). Quaternions (x, y, z, w), vectors and Euler angles are
//   their raw bytes (glm_config.h asserts the sizes). Declared in memorystream.hpp, before the stream templates,
// which includes this file at its end.
#pragma once

#include "memorystream.hpp"

namespace MemoryStreamIO {

	inline Stuff::MemoryStream& Read(Stuff::MemoryStream* stream, glm::vec3* output)
		{return stream->ReadBytes(output, sizeof(*output));}
	inline Stuff::MemoryStream& Write(Stuff::MemoryStream* stream, const glm::vec3* input)
		{return stream->WriteBytes(input, sizeof(*input));}

	inline Stuff::MemoryStream& Read(Stuff::MemoryStream* stream, glm::quat* output)
		{return stream->ReadBytes(output, sizeof(*output));}
	inline Stuff::MemoryStream& Write(Stuff::MemoryStream* stream, const glm::quat* input)
		{return stream->WriteBytes(input, sizeof(*input));}

	inline Stuff::MemoryStream& Read(Stuff::MemoryStream* stream, mc2::math::Euler* output)
		{return stream->ReadBytes(output, sizeof(*output));}
	inline Stuff::MemoryStream& Write(Stuff::MemoryStream* stream, const mc2::math::Euler* input)
		{return stream->WriteBytes(input, sizeof(*input));}

	inline Stuff::MemoryStream& Read(Stuff::MemoryStream* stream, glm::mat4* output)
	{
		*output = glm::mat4(1.0f);
		return stream->ReadBytes(glm::value_ptr(*output), 12 * sizeof(float));
	}
	inline Stuff::MemoryStream& Write(Stuff::MemoryStream* stream, const glm::mat4* input)
		{return stream->WriteBytes(glm::value_ptr(*input), 12 * sizeof(float));}

	inline Stuff::MemoryStream& Read(Stuff::MemoryStream* stream, mc2::math::Obb* output)
	{
		Read(stream, &output->localToParent);
		Read(stream, &output->axisExtents);
		return stream->ReadBytes(&output->sphereRadius, sizeof(float));
	}
	inline Stuff::MemoryStream& Write(Stuff::MemoryStream* stream, const mc2::math::Obb* input)
	{
		Write(stream, &input->localToParent);
		Write(stream, &input->axisExtents);
		return stream->WriteBytes(&input->sphereRadius, sizeof(float));
	}

}
