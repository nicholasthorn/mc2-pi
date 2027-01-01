//---------------------------------------------------------------------------
//
// TerrTxm.cpp -- File contains class code for the Terrain Textures
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//---------------------------------------------------------------------------
// Include Files
#ifndef TERRTXM_H
#include"terrtxm.h"
#endif

#ifndef MATHFUNC_H
#include"mathfunc.h"
#endif

#ifndef CIDENT_H
#include"cident.h"
#endif

#ifndef PATHS_H
#include"paths.h"
#endif

#ifndef INIFILE_H
#include"inifile.h"
#endif

#ifndef TGAINFO_H
#include"tgainfo.h"
#endif

#ifndef TXMCACHENAME_H
#include"txmcachename.h"
#include"terrain_cache.h"
#endif

#include"filecount.h"

#ifndef TERRAIN_H
#include"terrain.h"
#endif

#include"platform_windows.h"
#include<filesystem>
#include<string>
#include<string_view>

//---------------------------------------------------------------------------
// Static Globals
#define TILE_THRESHOLD 0

long tileCacheReqs = 0;
long tileCacheHits = 0;
long tileCacheMiss = 0;

int TERRAIN_TXM_SIZE = 64;

#define MAX_MASK_NUM		14

#define USE_TRANSITIONS
#define MAX_MC2_TRANSITIONS	8192

bool TerrainTextures::terrainTexturesInstrumented = false;
long TerrainTextures::nextAvailable = 0;
long TerrainTextures::numTxms = 0;

extern bool InEditor;

//---------------------------------------------------------------------------
// A cached transition (.txm) holds one TERRAIN_TXM_SIZE square of DWORDs.
// Its name does not include the size and is shared by every mission, so the
// stock 64 caches and ones built at MechCommander Omnitech's 256 end up side
// by side. A quick load cannot rebuild a transition (the source tiles are not
// in RAM then), so a cache of the wrong size must turn quick load off.
static bool txmCacheMatchesSize (const char *txmName)
{
	File txmFile;
	if (txmFile.open(txmName) != NO_ERR)
		return false;
	const size_t expected = (size_t)TERRAIN_TXM_SIZE * TERRAIN_TXM_SIZE * sizeof(DWORD);
	const long fileSize = txmFile.fileSize();
	bool matches = false;
	if (fileSize > 0)
	{
		MemoryPtr fileRAM = (MemoryPtr)malloc(fileSize);
		MemoryPtr txm = (MemoryPtr)malloc(expected);
		if (fileRAM && txm && (txmFile.read(fileRAM,fileSize) == fileSize))
			matches = (LZDecomp(txm,fileRAM,fileSize,expected) == expected);
		free(fileRAM);
		free(txm);
	}
	txmFile.close();
	return matches;
}

// largest TerrainTextureRes (prefs.cfg: 16 to 256)
#define MAX_CACHED_TXM_SIZE		256

// Side of a square DWORD image of `bytes` bytes, or 0 if it is not one.
static long squareTxmSize (size_t bytes)
{
	if (!bytes || (bytes % sizeof(DWORD)))
		return 0;
	const size_t pixels = bytes / sizeof(DWORD);
	for (long side = 1; side <= MAX_CACHED_TXM_SIZE; side *= 2)
		if ((size_t)side * side == pixels)
			return side;
	return 0;
}

// Nearest-neighbour resample of a square DWORD image.
static void resampleTxm (const DWORD *src, long srcSize, DWORD *dst, long dstSize)
{
	for (long y = 0; y < dstSize; y++)
		for (long x = 0; x < dstSize; x++)
			dst[y * dstSize + x] = src[(y * srcSize / dstSize) * srcSize + (x * srcSize / dstSize)];
}

//---------------------------------------------------------------------------
// Whether a mission's list is there with every transition it names, so that
// the mission can load from them (a quick load).
bool TerrainTextures::readTransitionList (const char *listPath)
{
	listHasPlainNames = false;
	File listFile;
	if (listFile.open(listPath) != NO_ERR)
		return false;
	while (!listFile.eof())
	{
		char listName[1024];
		listFile.readString((MemoryPtr)listName);
		if (listName[0] && !txmCacheNameIsOld(listName))
			listHasPlainNames = true;
		if (!fileExists(listName) || !txmCacheMatchesSize(listName))
			return false;
	}
	return true;
}

//---------------------------------------------------------------------------
// Class TerrainTextures
//
// At Present, this class doesn't load textures til it needs 'em.  Once loaded
// they are loaded forever.  This may not be a problem, but if it becomes one,
// the textures can be preloaded during the init.
long TerrainTextures::init (const char *fileName, const char *baseName)
{
	if (InEditor)
	{
		quickLoad = false;
		cacheFolder = texturePath;
	}
	else
	{
		//Check for the magic list and then for all of the textures on the magic list.
		// With mods, the list made from these mods' tiles first, then the one in
		// the texture folder, where no mod above it changes the tiles.
		FullPathFileName listPath, ownListPath;
		listPath.init(texturePath,baseName,".lst");
		const TerrainCache cache = terrainCacheFor(texturePath,static_cast<const char*>(listPath),TERRAIN_TXM_SIZE);
		ownListPath.init(cache.folder.c_str(),baseName,".lst");
		cacheFolder = cache.folder;
		quickLoad = readTransitionList(ownListPath);
		if (!quickLoad && cache.shippedListGood && (cacheFolder != texturePath) && readTransitionList(listPath))
		{
			quickLoad = true;
			cacheFolder = texturePath;
		}
	}

	tileCacheReqs = 0;
	tileCacheHits = 0;
	tileCacheMiss = 0;

	globalMipLevel = 0;

	FullPathFileName txmFileName;

	// Until update() purges the load-time tables (it ran once per load
	// while the tile heaps lived here).
	tilesLoaded = true;

	txmFileName.init(texturePath,fileName,".FIT");

	FitIniFile textureFile;

	long result = textureFile.open(txmFileName);
	gosASSERT(result == NO_ERR);

	result = textureFile.seekBlock("Main");
	gosASSERT(result == NO_ERR);

	result = textureFile.readIdLong("MaxTerrainTextures",numTxms);
	gosASSERT(result == NO_ERR);

	result = textureFile.readIdLong("MaxTerrainTypes",numTypes);
	gosASSERT(result == NO_ERR);

	result = textureFile.readIdLong("MaxTerrainOverlays",numOverlays);
	gosASSERT(result == NO_ERR);

	result = textureFile.readIdLong("MaxTerrainDetails",numDetails);
	gosASSERT(result == NO_ERR);

	// They size the tables below. Type 0 is what a missing type copies, so there
	// is always one; community campaigns reserve 6000 textures.
	numTxms = mc2::fileCount(numTxms, 0, 65536, txmFileName, "MaxTerrainTextures");
	numTypes = mc2::fileCount(numTypes, 1, 4096, txmFileName, "MaxTerrainTypes");
	numOverlays = mc2::fileCount(numOverlays, 0, 4096, txmFileName, "MaxTerrainOverlays");
	numDetails = mc2::fileCount(numDetails, 0, 4096, txmFileName, "MaxTerrainDetails");

	//result = textureFile.readIdLong("MaxTerrainTransitions",numTransitions);
	//gosASSERT(result == NO_ERR);
	numTransitions = MAX_MC2_TRANSITIONS;

	unsigned long terrainTileCacheSize = 0;
	result = textureFile.readIdULong("TextureMemSize",terrainTileCacheSize);
	gosASSERT(result == NO_ERR);

	localBaseName = (char *)malloc(strlen(baseName)+1);
	strcpy(localBaseName,baseName);

	//--------------------------------------------------------
	// Create the lists of pointers to the textures.
	textures = (TerrainTXMPtr)malloc(numTxms * sizeof(TerrainTXM));
	gosASSERT(textures != NULL);

	memset(textures,-1,numTxms * sizeof(TerrainTXM));

	types = (MC_TerrainTypePtr)malloc(numTypes * sizeof(MC_TerrainType));
	gosASSERT(types != NULL);

	memset(types,0,numTypes * sizeof(MC_TerrainType));

	overlays = (MC_OverlayTypePtr)malloc(numOverlays * sizeof(MC_OverlayType));
	gosASSERT(overlays != NULL);

	memset(overlays, 0, numOverlays * sizeof(MC_OverlayType));

	details = (MC_DetailTypePtr)malloc(numDetails * sizeof(MC_DetailType));
	gosASSERT(details != NULL);

	memset(details, 0, numDetails * sizeof(MC_DetailType));

	transitions = (TransitionTypePtr)malloc(numTransitions * sizeof(TransitionType));
	gosASSERT(transitions != NULL);

	memset(transitions, -1, numTransitions * sizeof(TransitionType));

	//-----------------------------------
	// Read in the Base Terrain Textures.
	for (int i=0;i<numTypes;i++)
	{
		char blockName[512];
		sprintf(blockName,"TerrainType%d",i);

		// a block with no name is no type, as if it were not there
		char tmpy[2048];
		result = textureFile.seekBlock(blockName);
		if (result == NO_ERR)
			result = textureFile.readIdString("TerrainName",tmpy,2047);
		if (result == NO_ERR)
		{
			result = textureFile.readIdLong("TerrainId",types[i].terrainId);
			gosASSERT(result == NO_ERR);
	
			types[i].terrainName = (char *)malloc(strlen(tmpy)+1);
			gosASSERT(types[i].terrainName != NULL);
			strcpy(types[i].terrainName,tmpy);
	
			tmpy[0] = '\0';		// a failed read leaves it as it was
			result = textureFile.readIdString("MaskName",tmpy,2047);
			gosASSERT(result == NO_ERR);
			types[i].maskName = (char *)malloc(strlen(tmpy)+1);
			gosASSERT(types[i].maskName != NULL);
			strcpy(types[i].maskName,tmpy);
	
			result = textureFile.readIdLong("TerrainPriority",types[i].terrainPriority);
			gosASSERT(result == NO_ERR);
	
			result = textureFile.readIdULong("TerrainTacRGB",types[i].terrainMapRGB);
			gosASSERT(result == NO_ERR);

			result = textureFile.readIdLong( "NameID", types[i].nameId );
			gosASSERT( result == NO_ERR );
	
			types[i].textureData = NULL;
			types[i].maskData = NULL;
		}
		else			//MUST load up blank ones or overlays will get trashed whenever we add a terrain type!!
		{
			types[i].terrainId = types[0].terrainId;
			types[i].terrainName = NULL;
			types[i].maskName = NULL;
			types[i].terrainPriority = types[0].terrainPriority;
			types[i].terrainMapRGB = types[0].terrainMapRGB;
			types[i].textureData = NULL;
			types[i].maskData = NULL;
		}
	}

	//-------------------------------------------------------------
	// Now preload the masks and base texture data
	// Assume as per art lead on 4/1/99 only one txm and 14 masks.
	for (int i=0;i<numTypes;i++)
	{
		if ((i && (types[i].terrainId != types[0].terrainId)) || !i)
		{
			types[i].textureData = (MemoryPtr *)malloc(sizeof(MemoryPtr) * MC_MAX_MIP_LEVELS);
			gosASSERT(types[i].textureData != NULL);
			
			// cppcheck-suppress pointerSize ; an array of MemoryPtr: element size is the pointer size
			memset(types[i].textureData,0,sizeof(MemoryPtr) * MC_MAX_MIP_LEVELS);

			types[i].maskData = (MemoryPtr *)malloc(sizeof(MemoryPtr) * MC_MASK_NUM * MC_MAX_MIP_LEVELS);
			gosASSERT(types[i].maskData != NULL);
			
			// cppcheck-suppress pointerSize ; an array of MemoryPtr: element size is the pointer size
			memset(types[i].maskData,0,sizeof(MemoryPtr) * MC_MASK_NUM * MC_MAX_MIP_LEVELS);	// all of it, as allocated

			long terrainTextureIndex = initTexture(i);
			types[i].baseTXMIndex = terrainTextureIndex;
		}
		else if (i && (types[i].terrainId == types[0].terrainId))
		{
			MemoryPtr ourRAM = (MemoryPtr)malloc(16 * 16 * sizeof(DWORD));
			gosASSERT(ourRAM != NULL);
			
			memset(ourRAM,0,16 * 16 * sizeof(DWORD));
			
			textures[nextAvailable].mcTextureNodeIndex = mcTextureManager->textureFromMemory((DWORD *)ourRAM,gos_Texture_Solid,gosHint_DisableMipmap | gosHint_DontShrink,16);
			free(ourRAM);		// textureFromMemory keeps its own compressed copy
			nextAvailable++;

			if (nextAvailable > numTxms)
				STOP(("Too Many Terrain Textures!  Its at %d right now!",numTxms));

			types[i].baseTXMIndex = nextAvailable-1;
		}
	}

	//------------------------------------------
	// Read in the Overlay Textures and Shapes.
	for (int i=0;i<numOverlays;i++)
	{
		char blockName[512];
		sprintf(blockName,"OverlayType%d",i);

		result = textureFile.seekBlock(blockName);
		gosASSERT(result == NO_ERR);

		result = textureFile.readIdLong("OverlayId",overlays[i].overlayId);
		gosASSERT(result == NO_ERR);

		char tmpy[2048] = {0};
		result = textureFile.readIdString("OverlayName",tmpy,2047);
		gosASSERT(result == NO_ERR);
		overlays[i].overlayName = (char *)malloc(strlen(tmpy)+1);
		gosASSERT(overlays[i].overlayName != NULL);
		strcpy(overlays[i].overlayName,tmpy);

		result = textureFile.readIdLong("NumOverlays",overlays[i].numTextures);
		gosASSERT(result == NO_ERR);
		overlays[i].numTextures = mc2::fileCount(overlays[i].numTextures, 0, 4096, txmFileName, "NumOverlays");

		result = textureFile.readIdLong("OldOverlayNum",overlays[i].oldOverlayId);
		gosASSERT(result == NO_ERR);

		result = textureFile.readIdBoolean("IsMLR",overlays[i].isMLRAppearance);
		gosASSERT(result == NO_ERR);

   		result = textureFile.readIdULong("TerrainTacRGB",overlays[i].terrainMapRGB);
   		gosASSERT(result == NO_ERR);
		
 		overlays[i].overlayData = NULL;		//Contains MLR shape or TerrainTXM Data
	}

	//--------------------------------------------------------------
	// Now preload the overlay texture data 
	for (int i=0;i<numOverlays;i++)
	{
		overlays[i].overlayData = (MemoryPtr *)malloc(sizeof(MemoryPtr) * overlays[i].numTextures * MC_MAX_MIP_LEVELS);
		gosASSERT(overlays[i].overlayData != NULL);
		
		// cppcheck-suppress pointerSize ; an array of MemoryPtr: element size is the pointer size
		memset(overlays[i].overlayData,0,sizeof(MemoryPtr) * overlays[i].numTextures * MC_MAX_MIP_LEVELS);

		for (long j=0;j<overlays[i].numTextures;j++)
		{
			long overlayTextureIndex = initOverlay(i,j,overlays[i].overlayName);
			if (!j)
				overlays[i].baseTXMIndex = overlayTextureIndex;
				
			if (!i && !j)
				firstOverlay = overlayTextureIndex;
		}
	}

	//------------------------------------------
	// Read in the Detail Textures
	for (int i=0;i<numDetails;i++)
	{
		char blockName[512];
		sprintf(blockName,"DetailType%d",i);

		result = textureFile.seekBlock(blockName);
		gosASSERT(result == NO_ERR);

		result = textureFile.readIdLong("DetailId",details[i].detailId);
		gosASSERT(result == NO_ERR);

		char tmpy[2048] = {0};
		result = textureFile.readIdString("DetailName",tmpy,2047);
		gosASSERT(result == NO_ERR);
		details[i].detailName = (char *)malloc(strlen(tmpy)+1);
		gosASSERT(details[i].detailName != NULL);
		strcpy(details[i].detailName,tmpy);

		result = textureFile.readIdLong("NumDetails",details[i].numDetails);
		gosASSERT(result == NO_ERR);
		details[i].numDetails = mc2::fileCount(details[i].numDetails, 0, 4096, txmFileName, "NumDetails");

		result = textureFile.readIdFloat("FrameRate",details[i].frameRate);
		gosASSERT(result == NO_ERR);
		
		result = textureFile.readIdFloat("TilingFactor",details[i].tilingFactor);
		gosASSERT(result == NO_ERR);
		
 		details[i].detailData = NULL;
	}

	//--------------------------------------------------------------
	// Now preload the detail texture data 
	for (int i=0;i<numDetails;i++)
	{
		details[i].detailData = (MemoryPtr *)malloc(sizeof(MemoryPtr) * details[i].numDetails * MC_MAX_MIP_LEVELS);
		gosASSERT(details[i].detailData != NULL);
		
		// cppcheck-suppress pointerSize ; an array of MemoryPtr: element size is the pointer size
		memset(details[i].detailData,0,sizeof(MemoryPtr) * details[i].numDetails * MC_MAX_MIP_LEVELS);

		for (long j=0;j < details[i].numDetails; j++)
		{
			long detailTextureIndex = initDetail(i,j);
			if (j==0)
				details[i].baseTXMIndex = detailTextureIndex;
		}
	}


	return(NO_ERR);
}

void TerrainTextures::initializeStatistics()
{
	
	if (!terrainTexturesInstrumented)
	{
			StatisticFormat( "" );
			StatisticFormat( "MechCommander 2 Terrain Texture" );
			StatisticFormat( "===============================" );
			StatisticFormat( "" );

			AddStatistic("Total Textures","Textures",gos_DWORD, (void*)&(numTxms), Stat_Total);

			AddStatistic("Textures Used ","Textures",gos_DWORD, (void*)&(nextAvailable), Stat_Total);

			StatisticFormat( "" );
			StatisticFormat( "" );

			terrainTexturesInstrumented = true;
	}
}
//---------------------------------------------------------------------------
long TerrainTextures::textureFromMemoryAlpha (MemoryPtr ourRAM, long mipLevel)
{
	textures[nextAvailable].mcTextureNodeIndex = mcTextureManager->textureFromMemory((DWORD *)ourRAM,gos_Texture_Keyed,gosHint_DisableMipmap | gosHint_DontShrink,mipLevel);

	nextAvailable++;

	if (nextAvailable > numTxms)
		STOP(("Too Many Terrain Textures!  Its at %d right now!",numTxms));

	return(nextAvailable-1);	
}

//---------------------------------------------------------------------------
long TerrainTextures::textureFromMemory (MemoryPtr ourRAM, long mipLevel)
{
	textures[nextAvailable].mcTextureNodeIndex = mcTextureManager->textureFromMemory((DWORD *)ourRAM,gos_Texture_Solid,gosHint_DisableMipmap | gosHint_DontShrink,mipLevel);

	nextAvailable++;

	if (nextAvailable > numTxms)
		STOP(("Too Many Terrain Textures!  Its at %d right now!",numTxms));

	return(nextAvailable-1);	
}
	
//---------------------------------------------------------------------------
long TerrainTextures::loadTextureMemory (const char *textureName, long mipSize)
{
	MC_TextureManager::ClassScope textureClass(gosHint_ClassTerrain);	// for the filtering options
	textures[nextAvailable].mcTextureNodeIndex = mcTextureManager->loadTexture(textureName,gos_Texture_Solid,gosHint_DisableMipmap | gosHint_DontShrink);

	nextAvailable++;

	if (nextAvailable > numTxms)
		STOP(("Too Many Terrain Textures!  Its at %d right now!",numTxms));

	return(nextAvailable-1);
}	

//---------------------------------------------------------------------------
long TerrainTextures::loadDetailMemory (const char *textureName, long mipSize)
{
	MC_TextureManager::ClassScope textureClass(gosHint_ClassTerrain);	// for the filtering options
	textures[nextAvailable].mcTextureNodeIndex = mcTextureManager->loadTexture(textureName,gos_Texture_Alpha,gosHint_DontShrink);

	nextAvailable++;

	if (nextAvailable > numTxms)
		STOP(("Too Many Terrain Textures!  Its at %d right now!",numTxms));

	return(nextAvailable-1);
}	

//---------------------------------------------------------------------------
long TerrainTextures::loadOverlayMemory (const char *textureName)
{
	MC_TextureManager::ClassScope textureClass(gosHint_ClassTerrain);	// for the filtering options
	textures[nextAvailable].mcTextureNodeIndex = mcTextureManager->loadTexture(textureName,gos_Texture_Alpha,gosHint_DisableMipmap | gosHint_DontShrink);

	nextAvailable++;

	if (nextAvailable > numTxms)
		STOP(("Too Many Terrain Textures!  Its at %d right now!",numTxms));

	return(nextAvailable-1);
}	

//---------------------------------------------------------------------------
long TerrainTextures::initDetail (long typeNum, long detailNum)
{
	//-----------------------------------------------------------------------
	// This function loads the TGA pointed to by name and number into sysRAM
	// It then copies the raw TGA texture to GOS Texture Memory.
	// We now control the MIP levels.  Load all MIP levels here!
	long txmResult = -1;
	for (int j=0;j<MC_MAX_MIP_LEVELS;j++)
	{
		//---------------------------------------------
		// Change Texture Path to reflect texture size
		char mipPath[512];
		long mipSize = 0;
		switch (j)
		{
			case 0:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,TERRAIN_TXM_SIZE);
				mipSize = TERRAIN_TXM_SIZE;
				break;	

			case 1:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>1));
				mipSize = (TERRAIN_TXM_SIZE>>1);
				break;

			case 2:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>2));
				mipSize = (TERRAIN_TXM_SIZE>>2);
				break;

			case 3:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>3));
				mipSize = (TERRAIN_TXM_SIZE>>3);
				break;
		}

		char tmpy[512];
		snprintf(tmpy,sizeof(tmpy),"%s%04ld",details[typeNum].detailName,detailNum);

		FullPathFileName fileName;
		fileName.init(mipPath,tmpy,".tga");

		long result = loadDetailMemory(fileName,mipSize);
		if (j==0)
			txmResult = result;
	}

	return(txmResult);
}	

//---------------------------------------------------------------------------
long TerrainTextures::initTexture (long typeNum)
{
	//-----------------------------------------------------------------------
	// This function loads the TGA pointed to by name and number into sysRAM
	// It then copies the raw TGA texture to GOS Texture Memory.
	// We now control the MIP levels.  Load all MIP levels here!
	long txmResult = -1;
	for (long j=0;j<MC_MAX_MIP_LEVELS;j++)
	{
		//---------------------------------------------
		// Change Texture Path to reflect texture size
		char mipPath[512];
		long mipSize = 0;
		switch (j)
		{
			case 0:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR, texturePath,TERRAIN_TXM_SIZE);
				mipSize = TERRAIN_TXM_SIZE;
				break;	

			case 1:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR, texturePath,(TERRAIN_TXM_SIZE>>1));
				mipSize = (TERRAIN_TXM_SIZE>>1);
				break;

			case 2:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR, texturePath,(TERRAIN_TXM_SIZE>>2));
				mipSize = (TERRAIN_TXM_SIZE>>2);
				break;

			case 3:
				sprintf(mipPath,"%s%d" PATH_SEPARATOR, texturePath,(TERRAIN_TXM_SIZE>>3));
				mipSize = (TERRAIN_TXM_SIZE>>3);
				break;
		}

		FullPathFileName fileName;
		fileName.init(mipPath,types[typeNum].terrainName,".tga");

		long result = loadTextureMemory(fileName,mipSize);
		if (j==0)
			txmResult = result;
	}

	return(txmResult);
}	

//---------------------------------------------------------------------------
// Reads one of the images a transition is painted from: folder is what follows
// the size in its folder's name. fitWidth sizes the buffer by the file's own width.
enum class TileKind { Colour, Mask };

static MemoryPtr readTile (std::string_view folder, std::string_view name, long mipSize, TileKind kind, bool fitWidth = false)
{
	char mipPath[512];
	snprintf(mipPath,sizeof(mipPath),"%s%ld%.*s" PATH_SEPARATOR,texturePath,mipSize,(int)folder.size(),folder.data());
	FullPathFileName fileName;
	fileName.init(mipPath,std::string(name).c_str(),".tga");

	File tgaFile;
	tgaFile.open(fileName);

	if (fitWidth)
	{
		struct TGAFileHeader header = {};
		tgaFile.read((MemoryPtr)&header,sizeof(TGAFileHeader));

		// the buffer below is sized by this, before anything reads the file
		if (tgaWidthIsPlausible(header.width,tgaFile.fileSize()))
			mipSize = header.width;
		tgaFile.seek(0);
	}

	MemoryPtr ourRAM = (MemoryPtr)malloc(mipSize * mipSize * ((kind == TileKind::Mask) ? sizeof(BYTE) : sizeof(DWORD)));
	gosASSERT(ourRAM != NULL);
	if (kind == TileKind::Mask)
		loadTGAMask(&tgaFile,ourRAM,mipSize,mipSize);
	else
		loadTGATexture(&tgaFile,ourRAM,mipSize,mipSize);
	return ourRAM;
}

//---------------------------------------------------------------------------
// The tiles, masks and overlays, each read when a transition first needs it, as
// many maps need few or none. NULL in a quick load, whose transitions are cached.
MemoryPtr TerrainTextures::typeTile (long typeNum, long mipLevel)
{
	if (!types[typeNum].textureData)
		return NULL;
	MemoryPtr& tile = types[typeNum].textureData[mipLevel];
	if (!tile && !quickLoad)
		tile = readTile("",types[typeNum].terrainName,TERRAIN_TXM_SIZE >> mipLevel,TileKind::Colour,true);
	return tile;
}

//---------------------------------------------------------------------------
MemoryPtr TerrainTextures::typeMask (long typeNum, long maskNum, long mipLevel)
{
	if (!types[typeNum].maskData)
		return NULL;
	MemoryPtr& mask = types[typeNum].maskData[maskNum + (mipLevel * MC_MASK_NUM)];
	if (!mask && !quickLoad)
	{
		char name[512];
		snprintf(name,sizeof(name),"%s%04ld",types[typeNum].maskName,maskNum);
		mask = readTile("mask",name,TERRAIN_TXM_SIZE >> mipLevel,TileKind::Mask);
	}
	return mask;
}

//---------------------------------------------------------------------------
MemoryPtr TerrainTextures::overlayTile (long overlayNum, long txmNum)
{
	MemoryPtr& tile = overlays[overlayNum].overlayData[txmNum];
	if (!tile && !quickLoad)
	{
		// one slot a texture: the smallest mip level's, as when all were read here
		char name[512];
		snprintf(name,sizeof(name),"%s%04ld",overlays[overlayNum].overlayName,txmNum);
		tile = readTile("Overlays",name,TERRAIN_TXM_SIZE >> (MC_MAX_MIP_LEVELS - 1),TileKind::Colour);
	}
	return tile;
}

//---------------------------------------------------------------------------
long TerrainTextures::initOverlay (long overlayNum, long txmNum, char *txmName)
{
	long txmResult = -1;
	for (long j=0;j<MC_MAX_MIP_LEVELS;j++)
	{
		//---------------------------------------------
		// Change Texture Path to reflect texture size
		char mipPath[512];
		long mipSize = 0;
		switch (j)
		{
			case 0:
				sprintf(mipPath,"%s%dOverlays" PATH_SEPARATOR,texturePath,TERRAIN_TXM_SIZE);
				mipSize = TERRAIN_TXM_SIZE;
				break;	

			case 1:
				sprintf(mipPath,"%s%dOverlays" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>1));
				mipSize = (TERRAIN_TXM_SIZE>>1);
				break;

			case 2:
				sprintf(mipPath,"%s%dOverlays" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>2));
				mipSize = (TERRAIN_TXM_SIZE>>2);
				break;

			case 3:
				sprintf(mipPath,"%s%dOverlays" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>3));
				mipSize = (TERRAIN_TXM_SIZE>>3);
				break;
		}

		char tmpy[512];
		snprintf(tmpy,sizeof(tmpy),"%s%04ld",txmName,txmNum);

		FullPathFileName fileName;
		fileName.init(mipPath,tmpy,".tga");

		long result = loadOverlayMemory(fileName);

		if (j==0)
			txmResult = result;
	}

	return(txmResult);
}	

//---------------------------------------------------------------------------
long TerrainTextures::setOverlay (DWORD overlayInfo)
{
	//-------------------------------------------------------------
	// This still uses the old Overlay Indicies from MC1 and MCX!
	long txmHandle = 0xffff0000;
	for (long i=0;i<numOverlays;i++)
	{
		if ((overlayInfo >= overlays[i].oldOverlayId) && 
			(overlayInfo <= (overlays[i].oldOverlayId+18)))
		{
			int index = (overlayInfo - overlays[i].oldOverlayId);
			if ( overlays[i].numTextures> 9 ) // roads have new indices
			{
				switch( index )
				{
				case 0:
				case 1:
				case 2:
					index = 0;
					break;

				case 3:
				case 4:
				case 5:
					index = 1;
					break;

				case 6:
				case 7:
				case 8:
				case 9:
				case 10:
				case 11:
				case 12:
				case 13:
				case 14:
					index = index - 4;
					break;

				case 15:
					 index = 9;
					 break;
				case 17:
					index = 7;
					break;
				case 18:
				case 16:
					index = index - 8;
					break;

				}
			}
			
			txmHandle = overlays[i].baseTXMIndex + ( index * MC_MAX_MIP_LEVELS);
			txmHandle <<= 16;
		}
	}

	return(txmHandle);
}

//---------------------------------------------------------------------------
// this doesn't use the old indices. Those shouldn't be necessary.
long TerrainTextures::getOverlayHandle( Overlays id, int Offset )
{
	long txmHandle = 0xffff0000;
	gosASSERT( id > -2 && id < numOverlays );
	
	if ( id > -1 && id < numOverlays )
	{
		txmHandle = overlays[id].baseTXMIndex + (Offset * MC_MAX_MIP_LEVELS );
		txmHandle <<= 16;
	}
	
	return(txmHandle);

}

void TerrainTextures::getOverlayInfoFromHandle( long handle, Overlays& id, DWORD& Offset )
{
	id = INVALID_OVERLAY;
	Offset = -1;

	for ( int i = 0; i < numOverlays; ++i )
	{
		if ( (handle >> 16) >= overlays[i].baseTXMIndex 
			 && (handle >> 16) < overlays[i].baseTXMIndex + overlays[i].numTextures * MC_MAX_MIP_LEVELS )
		{
			id = (Overlays)i;
			long tmp = (handle >> 16) - overlays[i].baseTXMIndex;
			Offset = tmp/MC_MAX_MIP_LEVELS;			
		}
	}
}

//---------------------------------------------------------------------------
void TerrainTextures::combineTxm (MemoryPtr dest, DWORD binNumber, long type, long mipLevel)
{
	MemoryPtr combineRAM = typeTile(type,mipLevel);
	MemoryPtr maskRAM = typeMask(type,binNumber-1,mipLevel);
	// a map can name a terrain type whose texture or mask never loaded (mod data):
	// leave the base tile as it is
	if (!combineRAM || !maskRAM)
		return;

	long mipSize = 0;
	switch (mipLevel)
	{
		case 0:
			mipSize = (TERRAIN_TXM_SIZE>>0);
			break;	

		case 1:
			mipSize = (TERRAIN_TXM_SIZE>>1);
			break;

		case 2:
			mipSize = (TERRAIN_TXM_SIZE>>2);
			break;

		case 3:
			mipSize = (TERRAIN_TXM_SIZE>>3);
			break;
	}

	for (long i=0;i<(mipSize * mipSize);i++)
	{
		if (maskRAM[i])
		{
			float combPercent = float(maskRAM[i]) / 255.0f;
			float destPercent = 1.0f - combPercent;

			if (combPercent == 1.0f)
			{
				*dest = *combineRAM;
				dest++;
				combineRAM++;

				*dest = *combineRAM;
				dest++;
				combineRAM++;

				*dest = *combineRAM;
				dest++;
				combineRAM++;

				if (*dest < maskRAM[i])
					*dest = maskRAM[i];
				dest++;
				combineRAM++;
			}
			else
			{
				float combValue = combPercent * float(*combineRAM);
				float destValue = destPercent * float(*dest);
				combValue += destValue;
				unsigned char value = (unsigned char)combValue;
				*dest = value;
				dest++;
				combineRAM++;

				combValue = combPercent * float(*combineRAM);
				destValue = destPercent * float(*dest);
				combValue += destValue;
				value = (unsigned char)combValue;
				*dest = value;
				dest++;
				combineRAM++;


				combValue = combPercent * float(*combineRAM);
				destValue = destPercent * float(*dest);
				combValue += destValue;
				value = (unsigned char)combValue;
				*dest = value;
				dest++;
				combineRAM++;

				//This is the alpha channel.  DO NOT COMBINE!!!
				// Just copy in the CombineTXM AlphA!!
				//combValue = combPercent * float(*combineRAM);
				//destValue = destPercent * float(*dest);
				//combValue += destValue;
				//value = (unsigned char)combValue;
				if (*dest < maskRAM[i])
					*dest = maskRAM[i];
				dest++;
				combineRAM++;
			}
		}
		else
		{
			dest += 4;
			combineRAM += 4;
		}
	}
}	

//---------------------------------------------------------------------------
void forceAlphaOpaque(MemoryPtr dest, long mipLevel)
{
	long mipSize = 0;
	switch (mipLevel)
	{
		case 0:
			mipSize = (TERRAIN_TXM_SIZE>>0);
			break;	

		case 1:
			mipSize = (TERRAIN_TXM_SIZE>>1);
			break;

		case 2:
			mipSize = (TERRAIN_TXM_SIZE>>2);
			break;

		case 3:
			mipSize = (TERRAIN_TXM_SIZE>>3);
			break;
	}

	for (long i=0;i<(mipSize * mipSize);i++)
	{
		dest++;
		dest++;
		dest++;
		*dest = 0xff;
		dest++;
	}
}

//---------------------------------------------------------------------------
void TerrainTextures::combineOverlayTxm (MemoryPtr dest, long type, long mipLevel)
{
	//Convert overlay Type to actual overlay Index.
	long oType = 0;
	long oIndx = 0;
	for (long i=0;i<numOverlays;i++)
	{
		if ((type >= overlays[i].baseTXMIndex) &&
			(type < (overlays[i].baseTXMIndex + overlays[i].numTextures)))
		{
			oIndx = type - overlays[i].baseTXMIndex;
			oType = i;
			break;
		}
	}

	MemoryPtr combineRAM = overlayTile(oType,oIndx);
	if (combineRAM == NULL)
	{
		// Overlay texture slot unloaded or missing (e.g. quickLoad path skipped
		// TGA fill, or 'type' matched no overlay range leaving default oType/oIndx=0).
		// TCE ships overlay types that hit this; skip silently to avoid null-deref.
		return;
	}
	gosASSERT(combineRAM != NULL);

	long mipSize = 0;
	switch (mipLevel)
	{
		case 0:
			mipSize = (TERRAIN_TXM_SIZE>>0);
			break;	

		case 1:
			mipSize = (TERRAIN_TXM_SIZE>>1);
			break;

		case 2:
			mipSize = (TERRAIN_TXM_SIZE>>2);
			break;

		case 3:
			mipSize = (TERRAIN_TXM_SIZE>>3);
			break;
	}

	for (int i=0;i<(mipSize * mipSize);i++)
	{
		float combPercent = float(*(combineRAM+3)) / 255.0f;
		float destPercent = 1.0f - combPercent;

		if (combPercent != 0.0)
		{
			if (combPercent == 1.0f)
			{
				*dest = *combineRAM;
				dest++;
				combineRAM++;
	
				*dest = *combineRAM;
				dest++;
				combineRAM++;
	
				*dest = *combineRAM;
				dest++;
				combineRAM++;
	
				if (*dest < *combineRAM)
					*dest = *combineRAM;
				dest++;
				combineRAM++;
			}
			else
			{
				float combValue = combPercent * float(*combineRAM);
				float destValue = destPercent * float(*dest);
				combValue += destValue;
				unsigned char value = (unsigned char)combValue;
				*dest = value;
				dest++;
				combineRAM++;
	
				combValue = combPercent * float(*combineRAM);
				destValue = destPercent * float(*dest);
				combValue += destValue;
				value = (unsigned char)combValue;
				*dest = value;
				dest++;
				combineRAM++;
	
	
				combValue = combPercent * float(*combineRAM);
				destValue = destPercent * float(*dest);
				combValue += destValue;
				value = (unsigned char)combValue;
				*dest = value;
				dest++;
				combineRAM++;
	
				//combValue = combPercent * float(*combineRAM);
				//destValue = destPercent * float(*dest);
				//combValue += destValue;
				//value = (unsigned char)combValue;
				if (*dest < *combineRAM)
					*dest = *combineRAM;
				dest++;
				combineRAM++;
			}
		}
		else
		{
			dest += 4;
			combineRAM += 4;
		}
	}
}	

//---------------------------------------------------------------------------
void TerrainTextures::purgeTransitions (void)
{
	for (long i=0;i<nextTransition;i++)
	{
		mcTextureManager->removeTextureNode(textures[transitions[i].baseTXMIndex].mcTextureNodeIndex);
	}
	
	nextTransition = 0;
	nextAvailable = firstTransition;
}

//---------------------------------------------------------------------------
inline bool isCementType (DWORD type)
{
	bool isCement = ((type == BASE_CEMENT_TYPE) ||
					((type >= START_CEMENT_TYPE) && (type <= END_CEMENT_TYPE)));
	return isCement;
}

//---------------------------------------------------------------------------
long TerrainTextures::createTransition (DWORD typeInfo, DWORD overlayInfo)
{
	long result = -1;
	long txmResult = 0;

	// What a transition's image is depends on this, so the cache file name does
	// too (txmcachename.h)
	const bool hasColorMap = (Terrain::terrainTextures2 != NULL);

	if (nextTransition < MAX_MC2_TRANSITIONS)
	{
		//------------------------------------------------------
		// Search Existing Transitions for this typeInfo.
		// Does not need to be fast yet.  May not ever since we
		// only do this on load can be done on Heidi's end.
		for (long i=0;i<nextTransition;i++)
		{
			if ((typeInfo == transitions[i].transitionIndex) && 
				(overlayInfo == transitions[i].overlayIndex))
			{
				return(transitions[i].baseTXMIndex);
			}
		}

		//---------------------------------------------
		// TESTING......
		// We may have already saved out a texture which
		// is the combined version.  Check for it.  Load it, if its there and move on.
		//-----------------------------------------------------------
		// TEST.....
		// What if we saved off all of the textures instead of combining
		// every time we load?  Should lower load time.  Lets see how big
		// for all of the textures...
		// About 600K for mc2_01.  With redundancies, assume about 600K per...
		// About 20 Mb larger build.
		if (quickLoad)
		{
			char nameData[256];
			FullPathFileName testPath;
			File txmFile;
			long fr = -1;
			if (txmCacheName(nameData,sizeof(nameData),typeInfo,overlayInfo,txmCacheUsesPlainName(hasColorMap,listHasPlainNames)))
			{
				testPath.init(cacheFolder.c_str(),nameData,"");
				fr = txmFile.open(testPath);
			}
			if (fr == NO_ERR)
			{
				long mipSize = TERRAIN_TXM_SIZE;
				DWORD fileSize = txmFile.fileSize();
				MemoryPtr fileRAM = (MemoryPtr)malloc(fileSize);
				long result = txmFile.read(fileRAM,fileSize);
				if (result != fileSize)
					STOP(("Read Error with Texture %s",(const char*)testPath));

				// Room for a cache built at up to MAX_CACHED_TXM_SIZE: the
				// names are shared by every mission, so one built at another
				// TerrainTextureRes (stock .txm are 64, Omnitech runs at 256)
				// is resampled. init() turns quick load off when a cache on
				// the mission's .lst has the wrong size, so the full load
				// rebuilds those; this catches the unlisted ones, which a quick
				// load cannot rebuild. This used to STOP and use a part-filled
				// buffer, and a larger cache would have overflowed it.
				// (This block only runs in a quick load.)
				const size_t txmBytes = mipSize * mipSize * sizeof(DWORD);
				const size_t maxBytes = (size_t)MAX_CACHED_TXM_SIZE * MAX_CACHED_TXM_SIZE * sizeof(DWORD);
				const size_t lzBytes = (txmBytes > maxBytes) ? txmBytes : maxBytes;
				MemoryPtr lzBuffer = (MemoryPtr)malloc(lzBytes);
				size_t bufferSize = LZDecomp(lzBuffer,fileRAM,fileSize,lzBytes);

				txmFile.close();
				free(fileRAM);

				long cachedSize = squareTxmSize(bufferSize);
				if (cachedSize && (cachedSize != mipSize))
				{
					MemoryPtr scaled = (MemoryPtr)malloc(txmBytes);
					resampleTxm((const DWORD*)lzBuffer,cachedSize,(DWORD*)scaled,mipSize);
					free(lzBuffer);
					lzBuffer = scaled;
					bufferSize = txmBytes;
				}

				// Corrupt or not resizable: a quick load has no source tiles to
				// rebuild it from, so draw the transition blank
				if (bufferSize != txmBytes)
				{
					fprintf(stderr, "terrain: unusable cached transition %s, drawn blank\n", (const char*)testPath);
					free(lzBuffer);
					lzBuffer = (MemoryPtr)calloc(1, txmBytes);
				}

				result = textureFromMemoryAlpha(lzBuffer,mipSize);
				txmResult = result;

				free(lzBuffer);

				transitions[nextTransition].transitionIndex = typeInfo;
				transitions[nextTransition].baseTXMIndex = txmResult;
				transitions[nextTransition].overlayIndex = overlayInfo;
				nextTransition++;

				return (txmResult);
			}
		}

		// Made in a quick load, a transition lacks the source tiles: drawn, but
		// not kept, or its list would stand for the mission's from then on.
		const bool keep = !quickLoad;
		if (keep && !listTransitionFile)
		{
			//Check for the magic list and then for all of the textures on the magic list.
			std::error_code ec;
			std::filesystem::create_directories(cacheFolder,ec);

			FullPathFileName listPath;
			listPath.init(cacheFolder.c_str(),localBaseName,".lst");

			listTransitionFile = new File;
			listTransitionFile->create(listPath);
		}

		//---------------------------------
		// No transition yet.  Make it go!
		for (long kmp=0;kmp<MC_MAX_MIP_LEVELS;kmp++)
		{
			//---------------------------------------------
			// Change Texture Path to reflect texture size
			char mipPath[512];
			long mipSize = 0;
			switch (kmp)
			{
				case 0:
					sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>0));
					mipSize = (TERRAIN_TXM_SIZE>>0);
					break;	

				case 1:
					sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>1));
					mipSize = (TERRAIN_TXM_SIZE>>1);
					break;

				case 2:
					sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>2));
					mipSize = (TERRAIN_TXM_SIZE>>2);
					break;


				case 3:
					sprintf(mipPath,"%s%d" PATH_SEPARATOR,texturePath,(TERRAIN_TXM_SIZE>>3));
					mipSize = (TERRAIN_TXM_SIZE>>3);
					break;
			}

			//-------------------------------------------------------
			// This one does not exist.  Make it.
			MemoryPtr ourRAM = (MemoryPtr)malloc(mipSize * mipSize * sizeof(DWORD));

			BYTE v0Type = typeInfo & 0x000000ff;
			BYTE v1Type = typeInfo >> 8;
			BYTE v2Type = typeInfo >> 16;
			BYTE v3Type = typeInfo >> 24;

			BYTE priTypes[4];
			priTypes[0] = typeInfo & 0x000000ff;
			priTypes[1] = typeInfo >> 8;
			priTypes[2] = typeInfo >> 16;
			priTypes[3] = typeInfo >> 24;

			//------------------------------------------
			// Sort types by priority.
			for (int i=0;i<4;i++)
			{
				for (long j=i;j<4;j++)
				{
					if (types[priTypes[j]].terrainPriority < types[priTypes[i]].terrainPriority)
					{
						BYTE t = priTypes[i];
						priTypes[i] = priTypes[j];
						priTypes[j] = t;
					}
				}
			}

			//-----------------------------------------------
			// Draw by Priority and Mask.
			// Priority 0 is ALWAYS just copy that texture.
			// Use a random one if possible.
			if (!Terrain::terrainTextures2 || isCementType(priTypes[0]))
			{
				MemoryPtr texture = typeTile(priTypes[0],kmp);
				//Base is now a BLANK ALPHA MASK for new Terrain                     
				//This means we shove a blank transparent texture                    
				//into the starting buffer.  Easily done with memset(dest,0,sizeof); 
				if (texture)	// NULL when the type's texture never loaded (mod data)
					memcpy(ourRAM,texture,mipSize * mipSize * sizeof(DWORD));
				else
					memset(ourRAM,0,mipSize * mipSize * sizeof(DWORD));
				forceAlphaOpaque(ourRAM,kmp);
			}
			else
				memset(ourRAM,0x01,mipSize * mipSize * sizeof(DWORD));

			//-------------------------------------------------------------
			// Create Binary number based on types which MATCH priType[1].
			DWORD binNumber = 0;
			if (priTypes[0] != priTypes[1])
			{
				binNumber = ((v0Type == priTypes[1])*8) + 
							((v1Type == priTypes[1])*4) + 
							((v2Type == priTypes[1])*2) + 
							((v3Type == priTypes[1]));

				//--------------------------------------------------------------
				// We now have the mask number, send texture to Combiner school
				// ONLY send it to school in the new universe if its type is cement.
				// Otherwise, NO!
				if (!Terrain::terrainTextures2 || isCementType(priTypes[1]))
					combineTxm(ourRAM,binNumber,priTypes[1],kmp);
			}

			if (priTypes[1] != priTypes[2])
			{
				binNumber = ((v0Type == priTypes[2])*8) + 
							((v1Type == priTypes[2])*4) + 
							((v2Type == priTypes[2])*2) + 
							((v3Type == priTypes[2]));

				//--------------------------------------------------------------
				// We now have the mask number, send texture to Combiner school
				// ONLY send it to school in the new universe if its type is cement.
				// Otherwise, NO!
				if (!Terrain::terrainTextures2 || isCementType(priTypes[2]))
					combineTxm(ourRAM,binNumber,priTypes[2],kmp);
			}

			if (priTypes[2] != priTypes[3])
			{
				binNumber = ((v0Type == priTypes[3])*8) + 
							((v1Type == priTypes[3])*4) + 
							((v2Type == priTypes[3])*2) + 
							((v3Type == priTypes[3]));

				//--------------------------------------------------------------
				// We now have the mask number, send texture to Combiner school
				// ONLY send it to school in the new universe if its type is cement.
				// Otherwise, NO!
				if (!Terrain::terrainTextures2 || isCementType(priTypes[3]))
					combineTxm(ourRAM,binNumber,priTypes[3],kmp);
			}

			if (overlayInfo != 0xffff)
			{
				//ONLY Combine certain overlays to prevent dumb things from old universe from showing up
				if (!Terrain::terrainTextures2)
					combineOverlayTxm(ourRAM,overlayInfo,kmp);
				else
				{
					if ((overlayInfo < 285) || (overlayInfo > 292))		//Don't draw the stupid rough stuff
						combineOverlayTxm(ourRAM,overlayInfo,kmp);
				}
			}
			
			//-------------------------------------------------
			// OurRAM at this point is the new magical Texture
			if (!Terrain::terrainTextures2)
				result = textureFromMemory(ourRAM,mipSize);
			else
				result = textureFromMemoryAlpha(ourRAM,mipSize);

			//-----------------------------------------------------------
			// TEST.....
			// What if we saved off all of the textures instead of combining
			// every time we load?  Should lower load time.  Lets see how big
			// for all of the textures...
			//
			char nameData[256];
			const bool nameFits = keep && txmCacheName(nameData,sizeof(nameData),typeInfo,overlayInfo,hasColorMap);

			// A name that did not fit is not saved (the texture is still used)
			if (nameFits)
			{
				FullPathFileName testPath;
				testPath.init(cacheFolder.c_str(),nameData,"");

				listTransitionFile->writeString(testPath);
				listTransitionFile->writeByte(0);

				MemoryPtr lzBuffer = (MemoryPtr)malloc(mipSize * mipSize * sizeof(DWORD) * 2);
				long bufferSize = LZCompress(lzBuffer,ourRAM,(mipSize * mipSize * sizeof(DWORD)));

				File txmFile;
				txmFile.create(testPath);
				txmFile.write(lzBuffer,bufferSize);
				txmFile.close();
				free(lzBuffer);
			}

			if (kmp == 0)
				txmResult = result;

			free(ourRAM);
		}

		transitions[nextTransition].transitionIndex = typeInfo;
		transitions[nextTransition].baseTXMIndex = txmResult;
		transitions[nextTransition].overlayIndex = overlayInfo;
		nextTransition++;
	}

	return(txmResult);
}	

//---------------------------------------------------------------------------
long TerrainTextures::setTexture (DWORD typeInfo, DWORD overlayInfo)
{
	BYTE v0Type = typeInfo & 0x000000ff;
	BYTE v1Type = typeInfo >> 8;
	BYTE v2Type = typeInfo >> 16;
	BYTE v3Type = typeInfo >> 24;

	// They are bytes of the map file: one past the table is type 0.
	if ((v0Type >= numTypes) || (v1Type >= numTypes) || (v2Type >= numTypes) || (v3Type >= numTypes))
	{
		for (BYTE* vType : { &v0Type, &v1Type, &v2Type, &v3Type })
			if (*vType >= numTypes)
				*vType = 0;
		typeInfo = v0Type | (v1Type << 8) | (v2Type << 16) | ((DWORD)v3Type << 24);
	}

	if ((v0Type == v1Type) && (v2Type == v3Type) && (v1Type == v3Type) && (overlayInfo == 0xffff))
	{
		long txmHandle = types[v0Type].baseTXMIndex;
		
		if (
			((v0Type == BASE_CEMENT_TYPE) ||
			((v0Type >= START_CEMENT_TYPE) && (v0Type <= END_CEMENT_TYPE))) ||
			((v1Type == BASE_CEMENT_TYPE) ||
			((v1Type >= START_CEMENT_TYPE) && (v1Type <= END_CEMENT_TYPE))) ||
			((v2Type == BASE_CEMENT_TYPE) ||
			((v2Type >= START_CEMENT_TYPE) && (v2Type <= END_CEMENT_TYPE))) ||
			((v3Type == BASE_CEMENT_TYPE) ||
			((v3Type >= START_CEMENT_TYPE) && (v3Type <= END_CEMENT_TYPE)))
			)
			textures[txmHandle].flags = MC2_TERRAIN_CEMENT_FLAG;		//No ALPHA.  Its a Solid cement texture.
		else
			textures[txmHandle].flags = 0;
			
		return(txmHandle);
	}
	else
	{
#ifdef USE_TRANSITIONS
		//------------------------------
		// Must create Transition here.
		// BUT NOW we only create them for CEMENT!!
		// New Terrain you know!!
		long txmHandle = 0xffffffff;
		if ( (overlayInfo != 0xffff) ||
			((v0Type == BASE_CEMENT_TYPE) ||
			((v0Type >= START_CEMENT_TYPE) && (v0Type <= END_CEMENT_TYPE))) ||
			((v1Type == BASE_CEMENT_TYPE) ||
			((v1Type >= START_CEMENT_TYPE) && (v1Type <= END_CEMENT_TYPE))) ||
			((v2Type == BASE_CEMENT_TYPE) ||
			((v2Type >= START_CEMENT_TYPE) && (v2Type <= END_CEMENT_TYPE))) ||
			((v3Type == BASE_CEMENT_TYPE) ||
			((v3Type >= START_CEMENT_TYPE) && (v3Type <= END_CEMENT_TYPE)))
			)
		{
			txmHandle = createTransition(typeInfo,overlayInfo);
			if (firstTransition == -1)
				firstTransition = txmHandle;
				
			textures[txmHandle].flags = MC2_TERRAIN_CEMENT_FLAG;
		}
		else
		{
			txmHandle = types[v0Type].baseTXMIndex;
			textures[txmHandle].flags = 0;
		}
			
		//Complex here.  If we are a cement texture and ANY other vxType was NOT cement, ALPHA is TRUE.
		// If we are a road and ANY other vxType was NOT cement, ALPHA is TRUE,
		// Otherwise, its false.  Thus, simply mark it true for any non-solid cement!!
		// We simply won't use anything that's not cement or road or runway, etc.
		if ((textures[txmHandle].flags & MC2_TERRAIN_CEMENT_FLAG) == MC2_TERRAIN_CEMENT_FLAG)
		{
			if (
				(((v0Type != BASE_CEMENT_TYPE) &&
				(v0Type < START_CEMENT_TYPE)) || (v0Type > END_CEMENT_TYPE))
				)
				textures[txmHandle].flags |= MC2_TERRAIN_ALPHA_FLAG;
				
			if (
				(((v1Type != BASE_CEMENT_TYPE) &&
				(v1Type < START_CEMENT_TYPE)) || (v1Type > END_CEMENT_TYPE))
				)
				textures[txmHandle].flags |= MC2_TERRAIN_ALPHA_FLAG;
	 
			if (
				(((v2Type != BASE_CEMENT_TYPE) &&
				(v2Type < START_CEMENT_TYPE)) || (v2Type > END_CEMENT_TYPE))
				)
				textures[txmHandle].flags |= MC2_TERRAIN_ALPHA_FLAG;
	 
			if (
				(((v3Type != BASE_CEMENT_TYPE) &&
				(v3Type < START_CEMENT_TYPE)) || (v3Type > END_CEMENT_TYPE))
				)
				textures[txmHandle].flags |= MC2_TERRAIN_ALPHA_FLAG;
		}
    		
#else
		long txmHandle = types[v0Type].baseTXMIndex;
#endif
		return(txmHandle);
	}
}							  

//---------------------------------------------------------------------------
long TerrainTextures::setDetail (DWORD typeInfo, DWORD frameNum)
{
	if (typeInfo < numDetails)
	{
		long txmHandle = details[typeInfo].baseTXMIndex + (frameNum * MC_MAX_MIP_LEVELS );
		return(txmHandle);
	}
	
	return 0xffffffff;
}

//---------------------------------------------------------------------------
void TerrainTextures::update (void)
{
	if (tilesLoaded)
	{
		//We can now safely purge all transitions cause the MC2 texture manager has them all!!
		// The texture manager keeps its own compressed copies, so the load-time
		// tables and their pixel data are freed here.
		for (long i=0;i<numTypes;i++)
		{
			free(types[i].terrainName);
			free(types[i].maskName);
			if (types[i].textureData)
			{
				for (long j=0;j<MC_MAX_MIP_LEVELS;j++)
					free(types[i].textureData[j]);
				free(types[i].textureData);
			}
			if (types[i].maskData)
			{
				for (long j=0;j<MC_MASK_NUM * MC_MAX_MIP_LEVELS;j++)
					free(types[i].maskData[j]);
				free(types[i].maskData);
			}
		}
		free(types);
		numTypes = 0;
		types = NULL;

		for (long i=0;i<numOverlays;i++)
		{
			free(overlays[i].overlayName);
			if (overlays[i].overlayData)
			{
				for (long j=0;j<overlays[i].numTextures * MC_MAX_MIP_LEVELS;j++)
					free(overlays[i].overlayData[j]);
				free(overlays[i].overlayData);
			}
		}
		free(overlays);
		numOverlays = 0;
		overlays = NULL;
		
		free(transitions);
		numTransitions = 0;
		transitions = NULL;
		nextTransition = 0;

		for (long i=0;i<numDetails;i++)
		{
			free(details[i].detailName);
			free(details[i].detailData);
			details[i].detailName = NULL;
			details[i].detailData = NULL;
		}
			
		if (listTransitionFile)
		{
			listTransitionFile->close();
			delete listTransitionFile;
			listTransitionFile = NULL;
		}

		free(localBaseName);
		localBaseName = NULL;

		tilesLoaded = false;
	}
}

//---------------------------------------------------------------------------
void TerrainTextures::destroy (void)
{
	update();

	// What update() keeps for drawing: the texture handles and the detail list.
	free(textures);
	textures = nullptr;

	free(details);
	details = nullptr;
	numDetails = 0;
}

//---------------------------------------------------------------------------
//		
//	Edit Log
//
//---------------------------------------------------------------------------
