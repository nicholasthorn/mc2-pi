//-------------------------------------------------------------------------------
//
// Tiny Geometry Layer: a model or an animation from an ASE file's text
//
// From tgl.cpp and msl.cpp, where the Vulkan remaster's tgl_parse.cpp has it.
// A file that is cut short or lacks something the model needs is refused, as a
// missing one is. No GL and no window, so the unit tests link it.
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include "msl.h"
#include "ase_reader.h"
#include "asecolour.h"
#include "math/mc2_xform.h"
#include "mc2format.h"

#include <utils/mc2log.h>
#include <utils/str_bounded.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

extern bool silentMode;			//Used for automated builds to keep errors from popping up.

namespace
{

using ase::Reader;

// more than any model has (stock: 44), and it bounds what a file can ask for
constexpr long kMaxShapeTextures = 4096;

// A model's animation is some hundreds of frames (stock: 378), and the times
// of its samples are whole numbers.
constexpr long kMaxAnimationFrames = 100000;
constexpr double kMaxAnimationTime = 1.0e9;

// What a debug build stops to say about a file it loads all the same.
void warnDebug ([[maybe_unused]] const std::string& warning)
{
#ifdef _DEBUG
	if (!silentMode)
		PAUSE(("WARNING: %s",warning.c_str()));
#endif
}

// A number further out than this is no texture coordinate.
float textureCoordinate (float value, std::string_view which, std::string_view fileName)
{
	if ((value <= 100.0f) && (value >= -100.0f))
		return value;
	warnDebug(mc2::fmt::format("{} is {} which is out of range in Shape {}!",which,value,fileName));
	return 0.0f;
}

// The record of this key and index, from here on.
Reader record (const Reader& text, std::string_view key, int index)
{
	return text.after(mc2::fmt::format("{} {}", key, index));
}

// The number right after this key; -1 without one.
long numberAfter (const Reader& text, std::string_view key)
{
	Reader at = text.after(key);
	const size_t start = at.rest().find_first_not_of(" \t\r\n");
	if ((start == std::string_view::npos) || !ase::isNumberCharacter(at.rest()[start]))
		return -1;
	return at.whole().value_or(-1);
}

// The next numbers, all of them.
template <size_t N> std::optional<std::array<float,N>> reals (Reader& at)
{
	std::array<float,N> values;
	for (float& value : values)
	{
		const std::optional<float> real = at.real();
		if (!real)
			return std::nullopt;
		value = *real;
	}
	return values;
}

std::optional<std::array<int,3>> threeWhole (Reader at)
{
	std::array<int,3> values;
	for (int& value : values)
	{
		const std::optional<int> whole = at.whole();
		if (!whole)
			return std::nullopt;
		value = *whole;
	}
	return values;
}

// MAX's x, y and z are the engine's -x, z and y
std::optional<glm::vec3> point (Reader& at)
{
	const auto max = reals<3>(at);
	if (!max)
		return std::nullopt;
	return glm::vec3(-(*max)[0],(*max)[2],(*max)[1]);
}

// The text of each object of this kind, up to the next of it, so that nothing
// looked for in one is found in the next.
std::vector<std::string_view> objects (std::string_view text, std::string_view key)
{
	std::vector<std::string_view> found;
	size_t at = text.find(key);
	while (at != std::string_view::npos)
	{
		const size_t next = text.find(key,at + key.size());
		found.push_back(text.substr(at,next - at));
		at = next;
	}
	return found;
}

// The samples of a node's track, one line each, looked for by their time.
class Track
{
public:
	explicit Track (const Reader& header) : text_(header)
	{
		nextLine();
	}

	// The numbers of the sample at this time, if it is the next one.
	template <size_t N> std::optional<std::array<float,N>> sample (std::string_view key, float time)
	{
		Reader at = record(Reader(line_),key,static_cast<int>(time));
		if (!at)
			return std::nullopt;

		at.skip(1);
		const auto values = reals<N>(at);
		if (!values)
			cutShort_ = true;
		nextLine();
		return values;
	}

	// One of them had not all its numbers.
	bool cutShort (void) const { return cutShort_; }

	// Where the text was left.
	const Reader& text (void) const { return text_; }

private:
	// The place is moved by the line's length from where it was, not to the
	// line's end, as in 2001: the samples found depend on it.
	void nextLine (void)
	{
		line_ = text_.nextLine();
		text_.skip(line_.size() + 1);
	}

	Reader text_;
	std::string_view line_;
	bool cutShort_ = false;
};

} // namespace

//-------------------------------------------------------------------------------
std::optional<std::string> loadASEText (const char* fileName)
{
	if (!gos_FileExists(fileName))
		return std::nullopt;

	std::string text(gos_FileSize(fileName),'\0');

	HGOSFILE aseFile;
	gos_OpenFile(&aseFile,fileName,READONLY);
	const size_t dataRead = gos_ReadFile(aseFile,text.data(),static_cast<DWORD>(text.size()));
	gos_CloseFile(aseFile);

	if ((dataRead != text.size()) || (S_strnicmp(ASE_HEADER,text.c_str(),strlen(ASE_HEADER)) != 0))
	{
		MC2_LOG(Assets, Error, "[ASE] {} is not an ASE file, or could not be read: not loaded", fileName);
		return std::nullopt;
	}
	return text;
}

//-------------------------------------------------------------------------------
// Names, parent and position: what a helper has, and every shape.
//False if the text is missing data.
bool TG_TypeNode::MakeFromHelper (std::string_view text, std::string_view fileName)
{
	const Reader node(text);
	const Reader nodeName = node.after(ASE_NODE_NAME);
	if (!nodeName)
	{
		MC2_LOG(Assets, Error, "[ASE] {}: a node has no {}: the model is not loaded", fileName, ASE_NODE_NAME);
		return false;
	}

	if (nodeName.name().size() >= TG_NODE_ID)
		warnDebug(mc2::fmt::format("Node ID {} in Shape {} is greater then {} characters!!",nodeName.name(),fileName,TG_NODE_ID-1));

	// the whole of both goes into the .tgl
	memset(nodeId,0,sizeof(nodeId));
	memset(parentId,0,sizeof(parentId));
	ase::copyName(nodeId,nodeName.name());

	//-------------------------------------------------------------------
	// Must also check to make sure we HAVE a parent.
	// We will get the next GeomObject's parent if we don't check length!
	const size_t parentAt = nodeName.rest().find(ASE_NODE_PARENT);
	ase::copyName(parentId,(parentAt <= MAX_SCAN_LENGTH) ? nodeName.after(ASE_NODE_PARENT).name() : "None");

	//----------------------------------------------------
	// Store off NODE ABS position for heirarchy
	Reader position = node.after(ASE_NODE_POS);
	const std::optional<glm::vec3> center = point(position);
	if (!center)
	{
		MC2_LOG(Assets, Error, "[ASE] {}: {} has no whole {}: the model is not loaded", fileName, nodeId, ASE_NODE_POS);
		return false;
	}
	nodeCenter = *center;

	return true;
}

//-------------------------------------------------------------------------------
//False if the text is missing data.
bool TG_TypeShape::MakeFromHelper (std::string_view text, std::string_view fileName)
{
	numTypeVertices = 0;
	numTypeTriangles = 0;
	return TG_TypeNode::MakeFromHelper(text,fileName);
}

//-------------------------------------------------------------------------------
//False if the text is missing data.
//This function simply parses the text of one GEOMOBJECT handed to it.
//It allocates memory for internal Lists.  These are straight mallocs at present.
bool TG_TypeShape::ParseASEFile (std::string_view text, std::string_view fileName)
{
	const Reader node(text);

	// the lists made so far go with the shape (destroy)
	const auto refuse = [&](std::string_view missing)
	{
		MC2_LOG(Assets, Error, "[ASE] {}: {} has no usable {}: the model is not loaded", fileName, nodeId, missing);
		return false;
	};

	if (!TG_TypeNode::MakeFromHelper(text,fileName))
		return false;

	//----------------------------------------
	// Find the Number of Vertices
	const long numVertices = numberAfter(node,ASE_NUM_VERTEX);
	if (numVertices == 0)			//NO Data for this node.  WARN and then do NOT allocate anything!
	{
		warnDebug(mc2::fmt::format("No Vertices for Shape Node {} in Shape {}!",nodeId,fileName));
		destroy();
		init();

		return true;
	}

	//---------------------------------------
	// Find the Number of faces
	const long numFaces = numberAfter(node,ASE_NUM_FACE);

	// A vertex or a face takes up text of its own, so a count past the text's
	// length is wrong, whatever it is.
	const long textLength = static_cast<long>(text.size());
	if ((numVertices < 0) || (numVertices > textLength))
		return refuse(ASE_NUM_VERTEX);
	if ((numFaces < 0) || (numFaces > textLength))
		return refuse(ASE_NUM_FACE);

	//-------------------
	// Vertex Data Next.
	// Zero, not 0xff (NaN floats): the loop below sets every field anyway
	listOfTypeVertices = static_cast<TG_TypeVertexPtr>(calloc(numVertices,sizeof(TG_TypeVertex)));
	if (!listOfTypeVertices)
		return refuse(ASE_NUM_VERTEX);
	numTypeVertices = numVertices;

	std::vector<int> vertexNormalCount(numVertices,0);

	for (int i=0;i<numVertices;i++)
	{
		//------------------------------------------------
		// First the Vertex Position
		Reader vertexData = node.after(mc2::fmt::format("{}{:5d}",ASE_MESH_VERTEX_ID,i));
		const std::optional<glm::vec3> position = point(vertexData);
		if (!position)
			return refuse(ASE_MESH_VERTEX_ID);
		listOfTypeVertices[i].position = *position;

		//------------------------------------------------
		// Next, Vertex Normal
		// These are "funny" because MAX writes out a
		// separate normal for each instance of the vertex
		// wrt a face.  So we must catch EVERY instance
		// and average together and then normalize.
		// As such, we must now extract during the Face part below
		// Just init the normal here!
		listOfTypeVertices[i].normal = glm::vec3(0.0f);

		//-----------------------------------------------------
		// Next, Read in Vertex Colors
		listOfTypeVertices[i].aRGBLight 			= 0xff000000;
	}

	//---------------------------------------
	// Face Data Next.
	// Zero, not 0xff: uvdata is only read when the file has texture faces
	// (MESH_NUMTVFACES), and 0xff left NaN UVs in the shape otherwise
	if (numFaces > 0)
	{
		listOfTypeTriangles = static_cast<TG_TypeTrianglePtr>(calloc(numFaces,sizeof(TG_TypeTriangle)));
		if (!listOfTypeTriangles)
			return refuse(ASE_NUM_FACE);
	}
	numTypeTriangles = numFaces;

	// A face or a normal of a vertex the shape has not got is given vertex 0,
	// as CreateGPUBuffers does for a .tgl's.
	long strayVertices = 0;
	const auto vertexIndex = [&](int index)
	{
		if ((index >= 0) && (index < numVertices))
			return index;
		strayVertices++;
		return 0;
	};

	// each of these is looked for by every face
	const Reader textureFaces = node.after(ASE_NUM_TVFACES);
	const Reader textureVertices = node.after(ASE_NUM_TVERTEX);
	const Reader colourFaces = node.after(ASE_NUM_CVFACES);
	const Reader colourVertices = node.after(ASE_NUM_CVERTEX);
	const long numMaterials = numTextures / 2;		//Divided by two: each has a shadow texture as well.

	for (int i=0;i<numFaces;i++)
	{
		TG_TypeTriangle& triangle = listOfTypeTriangles[i];

		//-----------------------------------------------
		// First the Vertices for the face
		Reader faceData = node.after(mc2::fmt::format("{}{:5d}:",ASE_MESH_FACE_ID,i));
		const std::string_view corners[3] = { "A:", "B:", "C:" };
		for (int c=0;c<3;c++)
		{
			faceData = faceData.after(corners[c]);
			const std::optional<int> vertex = faceData.whole();
			if (!vertex)
				return refuse(ASE_MESH_FACE_ID);
			triangle.Vertices[c] = vertexIndex(*vertex);
		}

		triangle.localTextureHandle = 0;
		if (numMaterials > 1)		//With one we don't need the MATLID, its always 0.
		{
			//Must parse MATLID to find material ID.
			const std::optional<int> matLid = faceData.after(ASE_FACE_MATERIAL_ID).whole();
			if (!matLid)
				return refuse(ASE_FACE_MATERIAL_ID);

			triangle.localTextureHandle = std::clamp<long>(*matLid,0,numMaterials - 1);
		}

		triangle.renderStateFlags = 0;		//No Flags yet.

		//---------------------------------------------------------------------
		// UVData for the face.
		// This should be nummies!
		if (textureFaces && textureVertices)
		{
			const auto corner = threeWhole(record(textureFaces,ASE_MESH_TFACE_ID,i));
			if (!corner)
				return refuse(ASE_MESH_TFACE_ID);

			std::array<std::array<float,2>,3> uv;
			for (int c=0;c<3;c++)
			{
				Reader at = record(textureVertices,ASE_MESH_TVERT_ID,(*corner)[c]);
				const auto values = reals<2>(at);
				if (!values)
					return refuse(ASE_MESH_TVERT_ID);
				uv[c] = *values;
			}

			triangle.uvdata.u0 = textureCoordinate(uv[0][0],"U0",fileName);
			triangle.uvdata.v0 = textureCoordinate(1.0f - uv[0][1],"V0",fileName);
			triangle.uvdata.u1 = textureCoordinate(uv[1][0],"U1",fileName);
			triangle.uvdata.v1 = textureCoordinate(1.0f - uv[1][1],"V1",fileName);
			triangle.uvdata.u2 = textureCoordinate(uv[2][0],"U2",fileName);
			triangle.uvdata.v2 = textureCoordinate(1.0f - uv[2][1],"V2",fileName);
		}

		//---------------------------------------------------------------------
		// Color Data for the face.
		std::array<DWORD,3> light = { 0xff000000, 0xff000000, 0xff000000 };
		if (colourFaces && colourVertices)
		{
			const auto colour = threeWhole(record(colourFaces,ASE_MESH_CFACE_ID,i));
			if (!colour)
				return refuse(ASE_MESH_CFACE_ID);

			for (int c=0;c<3;c++)
			{
				Reader at = record(colourVertices,ASE_MESH_VERTCOL_ID,(*colour)[c]);
				const auto rgb = reals<3>(at);
				if (!rgb)
					return refuse(ASE_MESH_VERTCOL_ID);

				// out-of-range ASE colours: the same result on every CPU (asecolour.h)
				light[c] += (aseColourToChannel((*rgb)[0]) << 16) + (aseColourToChannel((*rgb)[1]) << 8) + aseColourToChannel((*rgb)[2]);
			}
		}
		for (int c=0;c<3;c++)
			listOfTypeVertices[triangle.Vertices[c]].aRGBLight = light[c];

		//------------------------------------------------------------
		// Dig out the face Normal.
		Reader normalData = record(node,ASE_FACE_NORMAL_ID,i);
		const std::optional<glm::vec3> faceNormal = point(normalData);
		if (!faceNormal)
			return refuse(ASE_FACE_NORMAL_ID);
		triangle.faceNormal = *faceNormal;

		//------------------------------------------------------------
		// and its vertices' (a shape does without those that are missing)
		for (int c=0;c<3;c++)
		{
			normalData = normalData.after(ASE_VERTEX_NORMAL_ID);
			const std::optional<int> named = normalData.whole();
			const std::optional<glm::vec3> normal = point(normalData);
			if (!named || !normal)
				break;

			const int vertex = vertexIndex(*named);
			vertexNormalCount[vertex]++;
			listOfTypeVertices[vertex].normal += *normal;
		}
	}

	if (strayVertices)
		MC2_LOG(Assets, Warn, "[ASE] {}: {} names vertices it has not got {} times: its first one is used", fileName, nodeId, strayVertices);

	//-----------------------------------------------
	// Must average together the vertexNormals
	for (int i=0;i<numVertices;i++)
	{
		if (vertexNormalCount[i] == 0)
			continue;

		glm::vec3& normal = listOfTypeVertices[i].normal;
		normal.x /= float(vertexNormalCount[i]);
		normal.y /= float(vertexNormalCount[i]);
		normal.z /= float(vertexNormalCount[i]);

		if (glm::length(normal) > Stuff::SMALL)
			normal = glm::normalize(normal);
	}

	return true;
}

//-------------------------------------------------------------------------------
//Need this so that Multi-Shapes can let each shape know texture info.
void TG_TypeShape::CreateListOfTextures (TG_TexturePtr list, DWORD numTxms)
{
	numTextures = numTxms;
	if (numTextures)
	{
		// zeroed: the records go into the .tgl with their padding
		listOfTextures = static_cast<TG_TinyTexturePtr>(calloc(numTextures,sizeof(TG_TinyTexture)));
		if (!listOfTextures)
		{
			numTextures = 0;
			return;
		}

		for (DWORD i=0;i<numTextures;i++)
		{
			//-------------------------------------------------------------------------------
			// Get and store texture Name.  Will need multiple for Multi-Sub if implemented
			// NEVER GET ACTUAL TEXTURES HERE.  ALWAYS HAPPENS IN MULTI!!!!!!!!!!
			// Just set 'em!
			listOfTextures[i].mcTextureNodeIndex = list[i].mcTextureNodeIndex;
			listOfTextures[i].gosTextureHandle = list[i].gosTextureHandle;
			listOfTextures[i].textureAlpha = list[i].textureAlpha;
		}
	}
	else
		listOfTextures = NULL;
}

//-------------------------------------------------------------------------------
void TG_TypeShape::movePosRelativeCenterNode (void)
{
	for (DWORD i=0;i<numTypeVertices;i++)
	{
		listOfTypeVertices[i].position -= nodeCenter;
	}
}

//-------------------------------------------------------------------------------
// The textures, the nodes and their hierarchy, out of the text of an ASE file.
// False, with a line in the log, when it is not a whole model: what was read
// of it goes with destroy.
bool TG_TypeMultiShape::ParseASEText (std::string_view text, std::string_view fileName)
{
	const auto refuse = [fileName](std::string_view why)
	{
		MC2_LOG(Assets, Error, "[ASE] {} {}: the model is not loaded", fileName, why);
		return false;
	};

	//---------------------------------------
	// Texture Data Next.
	//If the Material Class is Standard, ONLY one texture possible.
	//If the Material Class is Sub-Object, Multiple textures possible.
	const std::optional<int> numMaterials = Reader(text).after(ASE_MATERIAL_COUNT).whole();
	if (!numMaterials)
		return refuse("has no material count");

	long numNamed = 0;
	Reader textureData(text);
	for (long nmt=0;nmt<*numMaterials;nmt++)
	{
		textureData = textureData.after(ASE_MATERIAL_CLASS);
		if (!textureData)
			return refuse("has fewer materials than it says");

		const std::string_view materialClass = textureData.word();
		if (materialClass.find("Standard") != std::string_view::npos)
		{
			numNamed++;
		}
		else if (materialClass.find("Multi") != std::string_view::npos)
		{
			//----------------------------------------------------
			//NOT SUPPORTED YET!  Multiple Textures per building!
			// Support NOW!  Must have trees!
			textureData = textureData.after(ASE_SUBMATERIAL_COUNT);
			const int numSubMaterials = textureData.whole().value_or(-1);
			if (numSubMaterials < 0)
				return refuse("has a material with no count of its parts");

			numNamed += numSubMaterials;
		}

		if (numNamed > kMaxShapeTextures)
			return refuse("has too many materials");
	}
	// every face is drawn with a texture
	if (numNamed == 0)
		return refuse("has no materials");

	numTextures = static_cast<int>(numNamed * 2);
	listOfTextures = static_cast<TG_TexturePtr>(calloc(numTextures,sizeof(TG_Texture)));
	if (!listOfTextures)
	{
		numTextures = 0;
		return refuse("has too many materials");
	}

	Reader txmData(text);
	for (long i=0;i<numNamed;i++)
	{
		//-------------------------------------------------------------------------------
		// Get and store texture Name.  Will need multiple for Multi-Sub if implemented
		TG_Texture& texture = listOfTextures[i];
		txmData = txmData.after(ASE_MATERIAL_BITMAP_ID);
		if (!txmData)
			warnDebug(mc2::fmt::format("Material ID {} in Shape {} has no Texture Bitmap!!",(i+1),fileName));
		const std::string_view name = txmData.name();
		ase::copyName(texture.textureName,name.empty() ? "NULLTXM" : name);

		//-------------------------------------------------------------------------------
		// add the word Shadow the texture name so we can load shadows if we need to!
		// (the name without its extension; a short name has none to lose)
		TG_Texture& shadow = listOfTextures[i + numNamed];
		const std::string_view kept(texture.textureName);
		const size_t stem = std::min((kept.size() > 4) ? kept.size() - 4 : 0, sizeof(shadow.textureName) - sizeof("X.tga"));
		ase::copyName(shadow.textureName,mc2::fmt::format("{}X.tga",kept.substr(0,stem)));

		texture.mcTextureNodeIndex = shadow.mcTextureNodeIndex = 0xffffffff;
		texture.gosTextureHandle = shadow.gosTextureHandle = 0xffffffff;
		texture.textureAlpha = false;
		shadow.textureAlpha = true;
	}

	//------------------------------------------------------------
	// Room for every GEOMObject & HelperObject.  numTG_TypeShapes counts
	// those loaded: some helpers are not.
	const std::vector<std::string_view> helpers = objects(text,ASE_HELP_OBJECT);
	const std::vector<std::string_view> geometry = objects(text,ASE_OBJECT);
	if (helpers.empty() && geometry.empty())
		return refuse("has no objects");

	listOfTypeShapes = static_cast<TG_TypeNodePtr*>(calloc(helpers.size() + geometry.size(),sizeof(TG_TypeNodePtr)));
	if (!listOfTypeShapes)
		return refuse("has too many objects");
	numTG_TypeShapes = 0;

	//------------------------------------------------------------
	// Load HelperObjects.
	for (const std::string_view helper : helpers)
	{
		//--------------------------------------------------------
		// Check if NodeName is handle_ or WORLD.  These are bad!
		// DO NOT LOAD handle_ helpers and WORLD halpers.
		const Reader nodeName = Reader(helper).after(ASE_NODE_NAME);
		if (!nodeName)
			return refuse("has a helper with no name");

		const std::string_view word = nodeName.word();
		if ((word.find("handle") != std::string_view::npos) || (word.find("World") != std::string_view::npos))
			continue;

		TG_TypeNodePtr node = new TG_TypeNode;
		node->init();
		listOfTypeShapes[numTG_TypeShapes++] = node;
		if (!node->MakeFromHelper(helper,fileName))
			return false;
	}

	//------------------------------------------------------------
	// Load GeomObjects.
	for (const std::string_view object : geometry)
	{
		TG_TypeShapePtr shape = new TG_TypeShape;
		listOfTypeShapes[numTG_TypeShapes++] = shape;
		shape->CreateListOfTextures(listOfTextures,numTextures);
		if (!shape->ParseASEFile(object,fileName))
			return false;
	}

	if (numTG_TypeShapes == 0)
		return refuse("has no objects");

	//------------------------------------------------------------------
	// Setup Heirarchy ALWAYS or NO Shape BOUNDS!!!
	for (long i=0;i<numTG_TypeShapes;i++)
	{
		//----------------------------------------------------------------------------------
		// For each shape, look for another node whose NodeId matches this shape's parentId
		TG_TypeNodePtr parentNode = NULL;
		for (long j=0;j<numTG_TypeShapes;j++)
		{
			if (strcmp(listOfTypeShapes[i]->getParentId(),listOfTypeShapes[j]->getNodeId()) == 0)
			{
				parentNode = listOfTypeShapes[j];
				break;
			}
		}

		listOfTypeShapes[i]->movePosRelativeCenterNode();

		if (parentNode)
			listOfTypeShapes[i]->MoveNodeCenterRelative(parentNode->GetNodeCenter());

		//--------------------------------------------------------
		//ONLY use nodes which are not spotlight or _PAB or LOS_
		if ((S_strnicmp(listOfTypeShapes[i]->getNodeId(),"_PAB",4) == 0) ||
			(S_strnicmp(listOfTypeShapes[i]->getNodeId(),"LOS_",4) == 0) ||
			(S_strnicmp(listOfTypeShapes[i]->getNodeId(),"SpotLight",9) == 0))
			continue;

		//------------------------------------------------------------------
		// Scan list of vertices and create minBox, maxBox and extentRadius
		const glm::vec3 relNodeCenter = listOfTypeShapes[i]->GetRelativeNodeCenter();
		for (int j=0;j<listOfTypeShapes[i]->GetNumTypeVertices();j++)
		{
			const TG_TypeShape* typeShape = static_cast<TG_TypeShapePtr>(listOfTypeShapes[i]);
			const glm::vec3 position = typeShape->listOfTypeVertices[j].position + relNodeCenter;
			minBox = glm::min(minBox,position);
			maxBox = glm::max(maxBox,position);
		}
	}

	extentRadius = std::max(extentRadius,std::max(glm::length(minBox),glm::length(maxBox)));
	return true;
}

//-------------------------------------------------------------------------------
// The movement of every node of the shape, out of the text of an ASE file.
// False, with a line in the log, when it is not a whole animation: what was
// read of it goes with destroy.
bool TG_AnimateShape::ParseASEText (std::string_view text, std::string_view fileName, TG_TypeMultiShapePtr shape)
{
	const auto refuse = [fileName](std::string_view why)
	{
		MC2_LOG(Assets, Error, "[ASE] {} {}: the animation is not loaded", fileName, why);
		return false;
	};

	//------------------------------------------
	// Get the frames and their timing from the header
	const Reader file(text);
	const std::optional<int> firstFrame = file.after(ASE_ANIM_FIRST_FRAME).whole();
	const std::optional<int> lastFrame = file.after(ASE_ANIM_LAST_FRAME).whole();
	const std::optional<float> frameRate = file.after(ASE_ANIM_FRAME_SPEED).real();
	const std::optional<float> tickRate = file.after(ASE_ANIM_TICKS_FRAME).real();
	if (!firstFrame || !lastFrame || !frameRate || !tickRate)
		return refuse("has no frame range or rate");

	const double numFrames = double(*lastFrame) - *firstFrame + 1.0;
	if ((numFrames < 1.0) || (numFrames > kMaxAnimationFrames) ||
		(std::abs(double(*firstFrame) * *tickRate) > kMaxAnimationTime) ||
		(std::abs(double(*lastFrame) * *tickRate) > kMaxAnimationTime))
		return refuse("has a frame range no animation has");

	//----------------------------------------------------------------------------
	// For each TG_Shape in MultiShape passed in, find any and all animation Data
	if (shape->GetNumShapes() <= 0)
		return refuse("has no model to move");

	listOfAnimation = static_cast<TG_AnimationPtr>(calloc(shape->GetNumShapes(),sizeof(TG_Animation)));
	if (!listOfAnimation)
		return refuse("does not fit in memory");
	count = shape->GetNumShapes();
	actualCount = 0;

	//----------------------------------------------------------------------------
	// Scan the Nodes.
	for (int i=0;i<count;i++)
	{
		TG_Animation& animation = listOfAnimation[i];

		//Start with No Animation Data for this Node.
		ase::copyName(animation.nodeId,"NONE");
		animation.numFrames = static_cast<DWORD>(numFrames);
		animation.frameRate = *frameRate;
		animation.tickRate = *tickRate;
		animation.shapeId = 0xffffffff;

		//------------------------------------------------------
		// Find the TM_ANIMATION Section where the VERY NEXT LINE
		// is the correct NodeName
		const std::string nodeName = mc2::fmt::format("*NODE_NAME \"{}\"",shape->GetNodeId(i));
		Reader animScan = file.after(ASE_ANIMATION);
		while (animScan)
		{
			animScan.skip(1);
			if (animScan.nextLine().find(nodeName) != std::string_view::npos)
				break;
			animScan = animScan.after(ASE_ANIMATION);
		}
		if (!animScan)
			continue;
		animScan.skip(nodeName.size() + 1);

		// The very NEXT LINE must be the header of a track
		const auto nextIs = [](const Reader& at, std::string_view header)
		{
			return at.nextLine().find(header) != std::string_view::npos;
		};

		//----------------------------------------------------
		// Check for positional data first!
		// Without it there is ONLY rotational Data for this node.
		Reader rotation = animScan;
		if (nextIs(animScan,ASE_ANIM_POS_HEADER))
		{
			actualCount++;
			ase::copyName(animation.nodeId,shape->GetNodeId(i));
			animation.pos = static_cast<glm::vec3*>(malloc(sizeof(glm::vec3) * animation.numFrames));
			if (!animation.pos)
				return refuse("does not fit in memory");

			// without a sample the node stays where it was last
			Track track(animScan.after(ASE_ANIM_POS_HEADER));
			glm::vec3 offset = shape->GetNodeCenter(i);
			float timeStamp = *firstFrame * *tickRate;
			for (DWORD j=0;j<animation.numFrames;j++)
			{
				if (const auto sample = track.sample<3>(ASE_ANIM_POS_SAMPLE,timeStamp))
				{
					offset.x = -(*sample)[0];
					offset.z = (*sample)[1];
					offset.y = (*sample)[2];
				}

				animation.pos[j] = offset;
				timeStamp += *tickRate;
			}
			if (track.cutShort())
				return refuse("has a position sample that is cut short");
			rotation = track.text();
		}

		//-------------------------------------------------------------
		// Check for rotational data, in the same way.
		if (nextIs(rotation,ASE_ANIM_ROT_HEADER))
		{
			actualCount++;
			ase::copyName(animation.nodeId,shape->GetNodeId(i));
			animation.quat = static_cast<glm::quat*>(malloc(sizeof(glm::quat) * animation.numFrames));
			if (!animation.quat)
				return refuse("does not fit in memory");

			Track track(animScan.after(ASE_ANIM_ROT_HEADER));
			float timeStamp = *firstFrame * *tickRate;
			for (DWORD j=0;j<animation.numFrames;j++)
			{
				// without a sample the rotation is 0
				glm::quat thisFrame;
				thisFrame.w = 1.0f;
				thisFrame.x = thisFrame.y = thisFrame.z = 0.0f;
				if (const auto sample = track.sample<4>(ASE_ANIM_ROT_SAMPLE,timeStamp))
				{
					//--------------------------------------------
					// MAX Writes out Quaternions as Angle, Axis.
					// Must Convert to real quaternion here.
					const auto [b,c,d,phi] = *sample;
					thisFrame.w = std::cos(phi / 2.0f);
					thisFrame.x = b * std::sin(phi / 2.0f);
					thisFrame.y = d * std::sin(-phi / 2.0f);
					thisFrame.z = c * std::sin(-phi / 2.0f);
				}

				mc2::math::normalizeQuat(thisFrame);
				if (j)
				{
					thisFrame = mc2::math::composeQuat(animation.quat[j-1],thisFrame);
					mc2::math::normalizeQuat(thisFrame);
				}
				animation.quat[j] = thisFrame;
				timeStamp += *tickRate;
			}
			if (track.cutShort())
				return refuse("has a rotation sample that is cut short");
		}
	}

	return true;
}
