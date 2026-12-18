//---------------------------------------------------------------------------
//
// TerrTxm2.h -- File contains class definitions for the Terrain Textures
//
//	MechCommander 2
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef TERRTXM2_H
#define TERRTXM2_H
//---------------------------------------------------------------------------
// Include Files
#ifndef QUAD_H
#include"quad.h"
#endif

#ifndef TXMMGR_H
#include"txmmgr.h"
#endif

#ifndef INIFILE_H
#include"inifile.h"
#endif

//---------------------------------------------------------------------------
// Macro Definitions
#ifndef NO_ERR
#define NO_ERR		0
#endif

#define MAX_WATER_DETAIL_TEXTURES	256

#define TOTAL_COLORMAP_TYPES		5
//---------------------------------------------------------------------------
// Class Definitions
typedef struct _ColorMapTextures
{
	DWORD 		mcTextureNodeIndex;
} ColorMapTextures;

typedef struct _ColorMapRAM
{
	MemoryPtr 	ourRAM;
} ColorMapRAM;

//------------------------------------------------------
// A map's ground materials (a mod's, beside its colour map; see
// TerrainColorMap::init): weights across the map and four tiling
// textures, drawn in place of the detail texture.
struct TerrainSplat
{
	static constexpr float DEFAULT_TILING = 160.0f;

	DWORD	weights = 0xffffffff;		//texture node: RGBA, one material a channel
	DWORD	layers = 0xffffffff;		//texture node: the four materials, 2 x 2
	float	tiling = DEFAULT_TILING;	//material repeats across the map
	float	strength = 1.0f;			//0 draws nothing, 1 the materials in full
	bool on (void) const { return weights != 0xffffffff && layers != 0xffffffff; }
};

class TerrainColorMap
{
	//Data Members
	//-------------
	protected:
		MemoryPtr				ColorMap;
		
		DWORD					numTextures;
		
		float					numTexturesAcross;
		float					fractionPerTexture;
		
		ColorMapTextures		*textures;
		ColorMapRAM				*txmRAM;
		
		MemoryPtr				detailTextureRAM;
		DWORD					detailTextureNodeIndex;
		float					detailTextureTilingFactor;
		TerrainSplat			splat;
		
		MemoryPtr				waterTextureRAM;
		DWORD					waterTextureNodeIndex;
		float					waterTextureTilingFactor;
		
		DWORD					numWaterDetailFrames;
		DWORD					waterDetailNodeIndex[MAX_WATER_DETAIL_TEXTURES];
		float					waterDetailFrameRate;
		float					waterDetailTilingFactor;

		static DWORD			terrainTypeIDs[ TOTAL_COLORMAP_TYPES ];
		
	public:
	
		bool					colorMapStarted;
		
		float					hGauss;
		float					roughDistance;

	//Member Functions
	//-----------------
	protected:

	public:
	
		void init (void);

		TerrainColorMap (void)
		{
			init();
		}

		void destroy (void);

		~TerrainColorMap (void)
		{
			destroy();
		}

		long init (char *fileName);

		void getColorMapData (MemoryPtr ourRAM, long index, long width);
				
		DWORD getTextureHandle (VertexPtr vMin, VertexPtr vMax, TerrainUVData *uvData);

		const TerrainSplat &getSplat (void) const
		{
			return splat;
		}

		DWORD getDetailHandle (void)
		{
			mcTextureManager->get_gosTextureHandle(detailTextureNodeIndex);
			return (detailTextureNodeIndex);
		}
		long saveDetailTexture(const char *fileName);

		DWORD getWaterTextureHandle (void)
		{
			mcTextureManager->get_gosTextureHandle(waterTextureNodeIndex);
			return waterTextureNodeIndex;
		}
		long saveWaterTexture(const char *fileName);

		DWORD getWaterDetailHandle (long frameNum)
		{
			if ((frameNum >= 0) && (frameNum < (long)numWaterDetailFrames))
			{
				mcTextureManager->get_gosTextureHandle(waterDetailNodeIndex[frameNum]);
				return waterDetailNodeIndex[frameNum];
			}
			else
				return 0xffffffff;
		}
		long saveWaterDetail(const char *fileName);

		DWORD getWaterDetailNumFrames (void)
		{
			return numWaterDetailFrames;
		}
		
		float getWaterDetailFrameRate (void)
		{
			return waterDetailFrameRate;
		}

		float getDetailTilingFactor (void)
		{
			return detailTextureTilingFactor;
		}

		float getWaterTextureTilingFactor(void)
		{
			return waterTextureTilingFactor;
		}

		float getWaterDetailTilingFactor(void)
		{
			return waterDetailTilingFactor;
		}
		
		void setWaterDetailFrameRate (float frameRate)
		{
			waterDetailFrameRate = frameRate;
		}

		void setDetailTilingFactor (float tf)
		{
			detailTextureTilingFactor = tf;
		}

		void setWaterTextureTilingFactor (float tf)
		{
			waterTextureTilingFactor = tf;
		}

		void setWaterDetailTilingFactor (float tf)
		{
			waterDetailTilingFactor = tf;
		}

		long saveTilingFactors(FitIniFile *fitFile);
		
 		//Mike, these functions will reload these textures from disk.
		// This allows us to change them in the editor and reload here.
		// Pass in the filename of the mission!!!!
		void resetBaseTexture (const char *fileName);
		void resetDetailTexture (const char *fileName);
		void resetWaterTexture (const char *fileName);
		void resetWaterDetailTextures (const char *fileName);
		
		//Pass in filename of height map to write new data to.
		void refractalizeBaseMesh (const char *fileName, long Threshold, long Noise);
		
		void burnInShadows (bool doBumpPass = true, const char * fileName = NULL);
		
		void recalcLight(const char *fileName);

		static long getNumTypes (void)
		{
			return TOTAL_COLORMAP_TYPES;
		}

		static long getTextureNameID (long idNum)
		{
			if ((idNum >= 0) && (idNum < TOTAL_COLORMAP_TYPES))
				return terrainTypeIDs[idNum];

			return -1;
		}

		//Used by editor for TacMap
		void getScaledColorMap (MemoryPtr bfr, long width);
};

typedef TerrainColorMap *TerrainColorMapPtr;
//---------------------------------------------------------------------------
#endif

