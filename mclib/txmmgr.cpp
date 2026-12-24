//---------------------------------------------------------------------
//
//
// This class will manage the texture memory provided by GOS
// GOS gives me a maximum of 256 256x256 pixel texture pages.
// I want GOS to think I only use 256x256 textures.  This class
// will insure that GOS believes that completely and provided
// smaller texture surfaces out of the main surface if necessary
// as well as returning the necessary UVs to get to the other surface.
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef TXMMGR_H
#include"txmmgr.h"
#endif

#include"mc2xart.h"

#ifndef TGAINFO_H
#include"tgainfo.h"
#endif

#ifndef FILE_H
#include"file.h"
#endif

#ifndef TIMING_H
#include"timing.h"
#endif

#ifndef CAMERA_H
#include"camera.h"
#endif

#ifndef LZ_H
#include"lz.h"
#endif

#ifndef CIDENT_H
#include"cident.h"
#endif

#ifndef PATHS_H
#include"paths.h"
#endif

#include<gameos.hpp>
#include<gos_ktx2.h>
#include"cooked_texture.h"
#include"object_texture_size.h"
#include<mlr/mlr.hpp>
#include<gosfx/gosfxheaders.hpp>
#include <utils/gl_utils.h>
#include "Gates/gate.h"
#include <utils/mc2log.h>
#include "render_heuristics.h"
#include "vr_edge_fade.h"
#include "terrain.h"
#include "groundcover.h"
#include "ground_noise.h"
#include "ground_term.h"
#include "gos_ground_term.h"
#include "valleyfog.h"
#include "render_options.h"

//---------------------------------------------------------------------------
// static globals
MC_TextureManager *mcTextureManager = NULL;
gos_VERTEXManager *MC_TextureManager::gvManager = NULL;
gos_RenderShapeManager<TG_RenderShape> *MC_TextureManager::rsManager = NULL;
MemoryPtr			MC_TextureManager::lzBuffer1 = NULL;
MemoryPtr			MC_TextureManager::lzBuffer2 = NULL;
int				MC_TextureManager::iBufferRefCount = 0;

bool MLRVertexLimitReached = false;
extern bool useFog;
extern bool useShadows;
extern DWORD BaseVertexColor;

DWORD actualTextureSize = 0;
DWORD compressedTextureSize = 0;

#define MAX_SENDDOWN		10002

// width of a node whose file was missing at load: the from-memory flag, size 0
#define MISSING_TEXTURE_WIDTH	0xf0000000

extern int ObjectTextureSize;

// Compressed texture data held in RAM (the texture cache, plain malloc with
// no cap). Logged at each new
// 4 MB high-water step, for the Pi 400 and for mods with 512 textures.
static long s_cacheBytes = 0;
static long s_cacheLogged = 0;
static void noteCacheBytes (long delta)
{
	const long step = 4 * 1024 * 1024;
	s_cacheBytes += delta;
	if (s_cacheBytes >= s_cacheLogged + step)
	{
		s_cacheLogged = s_cacheBytes - (s_cacheBytes % step);
		fprintf(stderr, "[TXMCACHE] compressed textures in RAM: %ld MB (new high)\n", s_cacheLogged / (1024 * 1024));
	}
}

// Texture handles in use (on the GPU), logged at each new high-water step of
// 50 up to the MAX_MC2_GOS_TEXTURES limit, so a log shows how close a
// mission and its settings come to running out. Starts again with each
// mission (turn back to 0).
static long s_handlesLogged = 0;
static long s_handlesTurn = 0;
static void noteHandles (long used, int64_t bytes)
{
	if (turn < s_handlesTurn)
		s_handlesLogged = 0;
	s_handlesTurn = turn;
	const long step = 50;
	if (used >= s_handlesLogged + step)
	{
		s_handlesLogged = used - (used % step);
		fprintf(stderr, "[TXM] texture handles in use: %ld of %d, about %ld MB (new high)\n",
			used, MAX_MC2_GOS_TEXTURES, long(bytes / (1024 * 1024)));
	}
}

// Whether a texture of n bytes, and its LZ (zlib) compressed copy in the
// worst case (zlib's compressBound), fit the LZ buffers.
static bool fitsLzBuffers (long n)
{
	return (n > 0) && ((size_t)n + (n >> 12) + (n >> 14) + 13 <= MAX_LZ_BUFFER_SIZE);
}

// where each object texture was found (objectTextureName)
static ObjectTextureSizes objectTextureSizes;

//------------------------------------------------------
// Object textures live in tglPath<ObjectTextureRes>/. Stock data has them
// at every supported size, but MechCommander Omnitech ships its at 512 only
// (its prefs.cfg sets ObjectTextureRes 512), so at the stock 128 its units
// drew untextured. Use the configured size when the texture is there, as
// for all stock data, else the largest size that has it, else the
// configured folder (and say it is missing).
bool objectTextureName (FullPathFileName& textureName, const char* txmName)
{
	const auto nameAt = [&](int size)
	{
		char texturePath[1024];
		snprintf(texturePath,sizeof(texturePath),"%s%d" PATH_SEPARATOR,tglPath,size);
		textureName.init(texturePath,txmName,"");
	};
	const auto exists = [&](int size)
	{
		nameAt(size);
		return textureFileExists(std::string_view(textureName));
	};
	const int size = mc2::gate::get<"MC2_FAST_LOOKUP">() ? objectTextureSizes.find(txmName,ObjectTextureSize,exists)
		: ObjectTextureSizes::search(ObjectTextureSize,exists);
	nameAt(size ? size : ObjectTextureSize);
	return size != 0;
}

//------------------------------------------------------
// Frees up gos_VERTEX manager memory
void MC_TextureManager::freeVertices(void)
{
	if (gvManager)
	{
		gvManager->destroy();
		delete gvManager;
		gvManager = NULL;
	}
}

void MC_TextureManager::freeShapes(void)
{
	if (rsManager)
	{
		rsManager->destroy();
		delete rsManager;
		rsManager = NULL;
	}
}
		
//------------------------------------------------------
// Creates gos_VERTEX Manager and allocates RAM.  Will not allocate if already done!
void MC_TextureManager::startVertices (long maxVertices)
{
	if (gvManager == NULL)
	{
		gvManager = new gos_VERTEXManager;
		gvManager->init(maxVertices);
		gvManager->reset();
	}
}

void MC_TextureManager::startShapes(uint32_t maxShapes)
{
	if (rsManager == NULL)
	{
		rsManager = new gos_RenderShapeManager<TG_RenderShape>;
		rsManager->init(maxShapes);
		rsManager->reset();
	}
}
	 
//----------------------------------------------------------------------
// Class MC_TextureManager
void MC_TextureManager::start (void)
{
	init();

	//------------------------------------------
	// Create nodes.
	long nodeRAM = MC_MAXTEXTURES * sizeof(MC_TextureNode);
	masterTextureNodes = (MC_TextureNode *)malloc(nodeRAM);
	gosASSERT(masterTextureNodes != NULL);

	for (long i=0;i<MC_MAXTEXTURES;i++)
		masterTextureNodes[i].init();
		
	//-------------------------------------------
	// Create VertexNodes
	nodeRAM = MC_MAXTEXTURES * sizeof(MC_VertexArrayNode);
	masterVertexNodes = (MC_VertexArrayNode *)malloc(nodeRAM);
	gosASSERT(masterVertexNodes != NULL);
	
	memset(masterVertexNodes,0,nodeRAM);

	nodeRAM = MC_MAXTEXTURES * sizeof(MC_HardwareVertexArrayNode);
	masterHardwareVertexNodes = (MC_HardwareVertexArrayNode *)malloc(nodeRAM);
	gosASSERT(masterHardwareVertexNodes != NULL);
	
	memset(masterHardwareVertexNodes,0,nodeRAM);

	if (!textureManagerInstrumented)
	{
		StatisticFormat( "" );
		StatisticFormat( "MechCommander 2 Texture Manager" );
		StatisticFormat( "===============================" );
		StatisticFormat( "" );

		AddStatistic("Handles Used","Handles",gos_DWORD, &(currentUsedTextures), Stat_Total);

		AddStatistic("Cache Misses","",gos_DWORD, &(totalCacheMisses), Stat_Total);

		StatisticFormat( "" );
		StatisticFormat( "" );

		textureManagerInstrumented = true;
	}
	
	indexArray = (WORD *)malloc(sizeof(WORD) * MC_MAXFACES);
	for (int i=0;i<MC_MAXFACES;i++)
		indexArray[i] = i;
		
	//Add an Empty Texture node for all untextured triangles to go down into.
	masterTextureNodes[0].gosTextureHandle = 0;
	masterTextureNodes[0].nodeName = NULL;
	masterTextureNodes[0].uniqueInstance = false;
	masterTextureNodes[0].neverFLUSH = 0x1;
	masterTextureNodes[0].numUsers = 0;
	masterTextureNodes[0].key = gos_Texture_Solid;
	masterTextureNodes[0].hints = 0; 
	masterTextureNodes[0].width = 0;
	masterTextureNodes[0].lastUsed = -1;
	masterTextureNodes[0].textureData = NULL;

    sceneData_ = new TG_HWSceneData;
	sceneDataBuffer_ = gos_CreateBuffer(gosBUFFER_TYPE::UNIFORM, gosBUFFER_USAGE::STATIC_DRAW, sizeof(TG_HWSceneData), 1, NULL);
	gos_BindBufferBase(sceneDataBuffer_, SCENE_DATA_ATTACHMENT_SLOT);
}

extern Stuff::MemoryStream *effectStream;
extern MidLevelRenderer::MLRClipper * theClipper;
//----------------------------------------------------------------------
void MC_TextureManager::destroy (void)
{
	if (masterTextureNodes)
	{
		//-----------------------------------------------------
		// Traverses list of texture nodes and frees each one.
		long usedCount = 0;
		for (long i=0;i<MC_MAXTEXTURES;i++)
			masterTextureNodes[i].destroy();		// Destroy for nodes whacks GOS Handle
		
		currentUsedTextures = usedCount;			//Can this have been the damned bug all along!?
	}
	
	gos_PushCurrentHeap(MidLevelRenderer::Heap);

	delete MidLevelRenderer::MLRTexturePool::Instance;
	MidLevelRenderer::MLRTexturePool::Instance = NULL; 

	delete theClipper;
	theClipper = NULL;
	
	gos_PopCurrentHeap();

	//------------------------------------------------------
	// Shutdown the GOS FX and MLR.
	gos_PushCurrentHeap(gosFX::Heap);
	
	delete gosFX::EffectLibrary::Instance;
	gosFX::EffectLibrary::Instance = NULL;

	delete effectStream;
	effectStream = NULL;
	
	delete gosFX::LightManager::Instance;
	gosFX::LightManager::Instance = NULL;

	gos_PopCurrentHeap();

	//------------------------------------------
	// free the node arrays
	free(masterTextureNodes);
	masterTextureNodes = NULL;
	
	free(masterVertexNodes);
	masterVertexNodes = NULL;
	
	if(sceneDataBuffer_)
		gos_DestroyBuffer(sceneDataBuffer_);
	sceneDataBuffer_ = nullptr;

    delete sceneData_;
    sceneData_ = nullptr;
}

//----------------------------------------------------------------------
MC_TextureManager::~MC_TextureManager (void)
{
	MC_TextureManager::iBufferRefCount--;
	if (0 == MC_TextureManager::iBufferRefCount)
	{
		if (lzBuffer1)
		{
			gosASSERT(lzBuffer2 != NULL);
			free(lzBuffer1);
			free(lzBuffer2);
			lzBuffer1 = NULL;
			lzBuffer2 = NULL;
		}
	}

	destroy();
}

//----------------------------------------------------------------------
// whether each cooked file can be used (usableCookedTexture)
static CookedTextureVerdicts cookedVerdicts;

void MC_TextureManager::flush (bool justTextures)
{
	cookedVerdicts.clear();		// the next mission may read other files
	objectTextureSizes.clear();
	if (masterTextureNodes)
	{
		//-----------------------------------------------------
		// Traverses list of texture nodes and frees each one.
		long usedCount = 0;
		for (long i=0;i<MC_MAXTEXTURES;i++)
		{
			if (!masterTextureNodes[i].neverFLUSH)
				masterTextureNodes[i].destroy();		// Destroy for nodes whacks GOS Handle
		}
		
		currentUsedTextures = usedCount;				//Can this have been the damned bug all along!?
	}
	
	//If we just wanted to free up RAM, just return and let the MUNGA stuff go later.
	if (justTextures)
		return;

	gos_PushCurrentHeap(MidLevelRenderer::Heap);

	delete MidLevelRenderer::MLRTexturePool::Instance;
	MidLevelRenderer::MLRTexturePool::Instance = NULL; 

	delete theClipper;
	theClipper = NULL;
	
	gos_PopCurrentHeap();

	//------------------------------------------------------
	// Shutdown the GOS FX and MLR.
	gos_PushCurrentHeap(gosFX::Heap);
	
	delete gosFX::EffectLibrary::Instance;
	gosFX::EffectLibrary::Instance = NULL;

	delete effectStream;
	effectStream = NULL;
	
	delete gosFX::LightManager::Instance;
	gosFX::LightManager::Instance = NULL;

	gos_PopCurrentHeap();

	//------------------------------------------------------
	//Restart MLR and the GOSFx
	gos_PushCurrentHeap(MidLevelRenderer::Heap);

	MidLevelRenderer::TGAFilePool *pool = new MidLevelRenderer::TGAFilePool("data" PATH_SEPARATOR "tgl" PATH_SEPARATOR "128" PATH_SEPARATOR);
	MidLevelRenderer::MLRTexturePool::Instance = new MidLevelRenderer::MLRTexturePool(pool);

	MidLevelRenderer::MLRSortByOrder *cameraSorter = new MidLevelRenderer::MLRSortByOrder(MidLevelRenderer::MLRTexturePool::Instance);
	theClipper = new MidLevelRenderer::MLRClipper(0, cameraSorter);
	
	gos_PopCurrentHeap();

	//------------------------------------------------------
	// ReStart the GOS FX.
	gos_PushCurrentHeap(gosFX::Heap);
	
	gosFX::EffectLibrary::Instance = new gosFX::EffectLibrary();
	Check_Object(gosFX::EffectLibrary::Instance);

	FullPathFileName effectsName;
	char effectsFile[128];	// or wolfman-MC2X's mc2x.fx
	stockOrMC2XFileName(effectsPath, "mc2.fx", effectsFile, sizeof(effectsFile));
	effectsName.init(effectsPath,effectsFile,"");

	File effectFile;
	long result = effectFile.open(effectsName);
	if (result != NO_ERR)
		STOP(("Could not find MC2.fx"));
		
	long effectsSize = effectFile.fileSize();
	MemoryPtr effectsData = (MemoryPtr)malloc(effectsSize);
	effectFile.read(effectsData,effectsSize);
	effectFile.close();
	
	effectStream = new Stuff::MemoryStream(effectsData,effectsSize);
	gosFX::EffectLibrary::Instance->Load(effectStream);
	
	gosFX::LightManager::Instance = new gosFX::LightManager();

	gos_PopCurrentHeap();

	free(effectsData);
}

//----------------------------------------------------------------------
void MC_TextureManager::removeTextureNode (DWORD textureNode)
{
	if (textureNode != 0xffffffff)
	{
		//-----------------------------------------------------------
		masterTextureNodes[textureNode].destroy();
		if (masterTextureNodes[textureNode].textureData)
		{
			free(masterTextureNodes[textureNode].textureData);
			masterTextureNodes[textureNode].textureData = NULL;

			if (masterTextureNodes[textureNode].nodeName)
			{
				free(masterTextureNodes[textureNode].nodeName);
				masterTextureNodes[textureNode].nodeName = NULL;
			}
		}
	}
}

//----------------------------------------------------------------------
void MC_TextureManager::removeTexture (DWORD gosHandle)
{
	//-----------------------------------------------------------
    long i = 0;
	for (;i<MC_MAXTEXTURES;i++)
	{
		if (masterTextureNodes[i].gosTextureHandle == gosHandle)
		{
			masterTextureNodes[i].numUsers--;
			break;			
		}
	}
	
	if (i < MC_MAXTEXTURES && masterTextureNodes[i].numUsers == 0)
	{
		masterTextureNodes[i].destroy();
		if (masterTextureNodes[i].textureData)
		{
			free(masterTextureNodes[i].textureData);
			masterTextureNodes[i].textureData = NULL;

			if (masterTextureNodes[i].nodeName)
			{
				free(masterTextureNodes[i].nodeName);
				masterTextureNodes[i].nodeName = NULL;
			}
		}
	}
}

#define cache_Threshold		150

// lastUsed is a turn (frame) number, and the turn counts below and in update()
// were tuned for about 30 fps: at 180 fps they are a sixth of the time, so
// textures were freed and loaded again (decompressed and uploaded) as the
// view moved. They are now times converted to turns at the measured frame
// rate, with the old counts as the minimum.
static TurnRate s_turnRate;
//----------------------------------------------------------------------
bool MC_TextureManager::flushCache (void)
{
	bool cacheNotFull = false;
	totalCacheMisses++;
	currentUsedTextures = 0;
	
	//Count ACTUAL number of textures being used.
	// ALSO can't count on turn being right.  Logistics does not update unless simple Camera is up!!
	for (long i=0;i<MC_MAXTEXTURES;i++)
	{
		if ((masterTextureNodes[i].gosTextureHandle != CACHED_OUT_HANDLE) &&
			(masterTextureNodes[i].gosTextureHandle != 0xffffffff))
		{
			currentUsedTextures++;
		}
	}

	//If we are now below the magic number, return that the cache is NOT full.
	if (currentUsedTextures < MAX_MC2_GOS_TEXTURES)
		return true;

	for (int i=0;i<MC_MAXTEXTURES;i++)
	{
		if ((masterTextureNodes[i].gosTextureHandle != CACHED_OUT_HANDLE) &&
			(masterTextureNodes[i].gosTextureHandle != 0xffffffff) &&
			(!masterTextureNodes[i].uniqueInstance))
		{
			if (masterTextureNodes[i].lastUsed <= (turn - s_turnRate.turnsFor(5000, cache_Threshold)))
			{
				//----------------------------------------------------------------
				// Cache this badboy out.  Textures don't change.  Just Destroy!
				if (masterTextureNodes[i].gosTextureHandle)
					gos_DestroyTexture(masterTextureNodes[i].gosTextureHandle);

				masterTextureNodes[i].gosTextureHandle = CACHED_OUT_HANDLE;
				
				currentUsedTextures--;
				cacheNotFull = true;
				return cacheNotFull;
			}
		}
	}
	
	for (int i=0;i<MC_MAXTEXTURES;i++)
	{
		if ((masterTextureNodes[i].gosTextureHandle != CACHED_OUT_HANDLE) &&
			(masterTextureNodes[i].gosTextureHandle != 0xffffffff) &&
			(masterTextureNodes[i].gosTextureHandle) &&
			(!masterTextureNodes[i].uniqueInstance))
		{
			if (masterTextureNodes[i].lastUsed <= (turn - s_turnRate.turnsFor(1000, 30)))
			{
				//----------------------------------------------------------------
				// Cache this badboy out.  Textures don't change.  Just Destroy!
				if (masterTextureNodes[i].gosTextureHandle)
					gos_DestroyTexture(masterTextureNodes[i].gosTextureHandle);

				masterTextureNodes[i].gosTextureHandle = CACHED_OUT_HANDLE;
				
				currentUsedTextures--;
				cacheNotFull = true;
				return cacheNotFull;
			}
		}
	}
	
	for (int i=0;i<MC_MAXTEXTURES;i++)
	{
		if ((masterTextureNodes[i].gosTextureHandle != CACHED_OUT_HANDLE) &&
			(masterTextureNodes[i].gosTextureHandle != 0xffffffff) &&
			(!masterTextureNodes[i].uniqueInstance))
		{
			if (masterTextureNodes[i].lastUsed <= (turn-1))
			{
				//----------------------------------------------------------------
				// Cache this badboy out.  Textures don't change.  Just Destroy!
				if (masterTextureNodes[i].gosTextureHandle)
					gos_DestroyTexture(masterTextureNodes[i].gosTextureHandle);

				masterTextureNodes[i].gosTextureHandle = CACHED_OUT_HANDLE;
				
				currentUsedTextures--;
				cacheNotFull = true;
				return cacheNotFull;
			}
		}
	}
	
  	//gosASSERT(cacheNotFull);
	if (!cacheNotFull)
		logFullCache();
	return cacheNotFull;
}

// Why nothing could be evicted: every handle in use counted by how recently
// it was used, and whether it may be evicted at all. Logged for the first
// few turns that run out in a mission, then every 300th, since the PAUSE
// that follows repeats for every texture asked for.
void MC_TextureManager::logFullCache (void)
{
	static long lastTurnLogged = -1;
	static long turnsLogged = 0;
	if (turn == lastTurnLogged)
		return;
	if (turn < lastTurnLogged)
		turnsLogged = 0;		// a new mission
	lastTurnLogged = turn;
	if ((turnsLogged++ >= 10) && ((turnsLogged % 300) != 0))
		return;

	long inUse = 0, thisTurn = 0, lastSecond = 0, unique = 0, neverFlush = 0;
	for (long i=0;i<MC_MAXTEXTURES;i++)
	{
		const MC_TextureNode& node = masterTextureNodes[i];
		if ((node.gosTextureHandle == CACHED_OUT_HANDLE) || (node.gosTextureHandle == 0xffffffff))
			continue;
		inUse++;
		if (node.uniqueInstance)
			unique++;
		if (node.neverFLUSH & 1)
			neverFlush++;
		if (node.lastUsed >= turn)
			thisTurn++;
		else if (node.lastUsed > turn - s_turnRate.turnsFor(1000, 30))
			lastSecond++;
	}
	fprintf(stderr, "[TXM] out of texture handles at turn %ld (%.1f turns/s): %ld in use, "
		"%ld used this turn, %ld more in the last second, %ld unique, %ld never flushed\n",
		turn, s_turnRate.turnsPerSecond, inUse, thisTurn, lastSecond, unique, neverFlush);
}

//---------------------------------------------------------------------------
// A mesh draw with no room counted for it this frame is not drawn: its shape
// was counted under another texture or not at all (a frame with no tick
// that replays a transform wrongly, draw_replay.h). Said once per texture.
static void noteDroppedRenderShape (DWORD nodeId)
{
	static bool said[MC_MAXTEXTURES + 1] = {};
	const size_t i = std::min<size_t>(nodeId, MC_MAXTEXTURES);
	if (said[i])
		return;
	said[i] = true;
	MC2_LOG(Render, Warn, "[TXM] a mesh draw on texture node {} had no room counted for it: not drawn (said once)", nodeId);
}

void MC_TextureManager::addRenderShape(DWORD nodeId, TG_RenderShape* render_shape, DWORD flags)
{
	//This function adds the actual vertex data to the texture Node.
	if (nodeId < MC_MAXTEXTURES)
	{
		if (masterTextureNodes[nodeId].hardwareVertexData &&
			masterTextureNodes[nodeId].hardwareVertexData->flags == flags)
		{
			TG_RenderShape* shapes = masterTextureNodes[nodeId].hardwareVertexData->currentShape;
			if (!shapes && !masterTextureNodes[nodeId].hardwareVertexData->shapes)
			{
				masterTextureNodes[nodeId].hardwareVertexData->currentShape =
					shapes =
					masterTextureNodes[nodeId].hardwareVertexData->shapes =
					rsManager->getBlock(masterTextureNodes[nodeId].hardwareVertexData->numShapes);
			}

			if (shapes && (shapes < (masterTextureNodes[nodeId].hardwareVertexData->shapes + masterTextureNodes[nodeId].hardwareVertexData->numShapes)))
			{
				*shapes = *render_shape;
				shapes++;
			}
			else
				noteDroppedRenderShape(nodeId);

			masterTextureNodes[nodeId].hardwareVertexData->currentShape = shapes;
		}
		else if (masterTextureNodes[nodeId].hardwareVertexData2 &&
			masterTextureNodes[nodeId].hardwareVertexData2->flags == flags)
		{
			TG_RenderShape* shapes = masterTextureNodes[nodeId].hardwareVertexData2->currentShape;

			//sebi: looks like assert may happen if more vertices added than was calculated on stage when addTriange was called. As one can see in (*) first time we go here, we allocate enough memory for all potential vertices, but if it is not enough this assert will trigger
#if defined( _DEBUG) || defined(_ARMOR)
			TG_RenderShape* oldShapes = shapes;
			TG_RenderShape* oldStart = (masterTextureNodes[nodeId].hardwareVertexData2->shapes + masterTextureNodes[nodeId].hardwareVertexData2->numShapes);
#endif
			gosASSERT(oldShapes < oldStart);

			// (*)
			if (!shapes && !masterTextureNodes[nodeId].hardwareVertexData2->shapes)
			{
				masterTextureNodes[nodeId].hardwareVertexData2->currentShape =
					shapes =
					masterTextureNodes[nodeId].hardwareVertexData2->shapes =
					rsManager->getBlock(masterTextureNodes[nodeId].hardwareVertexData2->numShapes);
			}

			if (shapes && (shapes < (masterTextureNodes[nodeId].hardwareVertexData2->shapes + masterTextureNodes[nodeId].hardwareVertexData2->numShapes)))
			{
				*shapes = *render_shape;
				shapes++;
			}
			else
				noteDroppedRenderShape(nodeId);

			masterTextureNodes[nodeId].hardwareVertexData2->currentShape = shapes;
		}
		else if (masterTextureNodes[nodeId].hardwareVertexData3 &&
			masterTextureNodes[nodeId].hardwareVertexData3->flags == flags)
		{
			TG_RenderShape * shapes = masterTextureNodes[nodeId].hardwareVertexData3->currentShape;

#if defined(_DEBUG) || defined(_ARMOR)
			TG_RenderShape * oldShapes = shapes;
			TG_RenderShape * oldStart = (masterTextureNodes[nodeId].hardwareVertexData3->shapes + masterTextureNodes[nodeId].hardwareVertexData3->numShapes);
#endif
			gosASSERT(oldShapes < oldStart);

			if (!shapes && !masterTextureNodes[nodeId].hardwareVertexData3->shapes)
			{
				masterTextureNodes[nodeId].hardwareVertexData3->currentShape =
					shapes =
					masterTextureNodes[nodeId].hardwareVertexData3->shapes =
					rsManager->getBlock(masterTextureNodes[nodeId].hardwareVertexData3->numShapes);
			}

			if (shapes && (shapes < (masterTextureNodes[nodeId].hardwareVertexData3->shapes + masterTextureNodes[nodeId].hardwareVertexData3->numShapes)))
			{
				*shapes = *render_shape;
				shapes++;
			}
			else
				noteDroppedRenderShape(nodeId);

			masterTextureNodes[nodeId].hardwareVertexData3->currentShape = shapes;
		}
		else if (masterTextureNodes[nodeId].hardwareVertexData4 &&
			masterTextureNodes[nodeId].hardwareVertexData4->flags == flags)
		{
			TG_RenderShape * shapes = masterTextureNodes[nodeId].hardwareVertexData4->currentShape;

#if defined(_DEBUG) || defined(_ARMOR)
			TG_RenderShape * oldShapes = shapes;
			TG_RenderShape * oldStart = (masterTextureNodes[nodeId].hardwareVertexData4->shapes + masterTextureNodes[nodeId].hardwareVertexData4->numShapes);
#endif
			gosASSERT(oldShapes < oldStart);

			if (!shapes && !masterTextureNodes[nodeId].hardwareVertexData4->shapes)
			{
				masterTextureNodes[nodeId].hardwareVertexData4->currentShape =
					shapes =
					masterTextureNodes[nodeId].hardwareVertexData4->shapes =
					rsManager->getBlock(masterTextureNodes[nodeId].hardwareVertexData4->numShapes);
			}

			if (shapes && (shapes < (masterTextureNodes[nodeId].hardwareVertexData4->shapes + masterTextureNodes[nodeId].hardwareVertexData4->numShapes)))
			{
				*shapes = *render_shape;
				shapes++;
			}
			else
				noteDroppedRenderShape(nodeId);

			masterTextureNodes[nodeId].hardwareVertexData4->currentShape = shapes;
		}
		else	//If we got here, something is really wrong
		{
#ifdef _DEBUG
			SPEW(("GRAPHICS", "Flags do not match either set of render shapes Data\n"));
#endif
			noteDroppedRenderShape(nodeId);
		}
	}
	else
	{
		if (hardwareVertexData && hardwareVertexData->flags == flags)
		{
			TG_RenderShape * shapes = hardwareVertexData->currentShape;
			if (!shapes && !hardwareVertexData->shapes)
			{
				hardwareVertexData->currentShape =
					shapes =
					hardwareVertexData->shapes =
					rsManager->getBlock(hardwareVertexData->numShapes);
			}

			if (shapes && (shapes < (hardwareVertexData->shapes + hardwareVertexData->numShapes)))
			{
				*shapes = *render_shape;
				shapes ++;
			}

			hardwareVertexData->currentShape = shapes;
		}
		else if (hardwareVertexData2 && hardwareVertexData2->flags == flags)
		{
			TG_RenderShape * shapes = hardwareVertexData2->currentShape;
			if (!shapes && !hardwareVertexData2->shapes)
			{
				hardwareVertexData2->currentShape =
					shapes =
					hardwareVertexData2->shapes =
					rsManager->getBlock(hardwareVertexData2->numShapes);
			}

			if (shapes && (shapes < (hardwareVertexData2->shapes + hardwareVertexData2->numShapes)))
			{
				*shapes = *render_shape;
				shapes ++;
			}

			hardwareVertexData2->currentShape = shapes;
		}
		else if (hardwareVertexData3 && hardwareVertexData3->flags == flags)
		{
			TG_RenderShape * shapes = hardwareVertexData3->currentShape;
			if (!shapes && !hardwareVertexData3->shapes)
			{
				hardwareVertexData3->currentShape =
					shapes =
					hardwareVertexData3->shapes =
					rsManager->getBlock(hardwareVertexData3->numShapes);
			}

			if (shapes && (shapes < (hardwareVertexData3->shapes + hardwareVertexData3->numShapes)))
			{
				*shapes = *render_shape;
				shapes ++;
			}

			hardwareVertexData3->currentShape = shapes;
		}
		else if (hardwareVertexData4 && hardwareVertexData4->flags == flags)
		{
			TG_RenderShape * shapes = hardwareVertexData4->currentShape;
			if (!shapes && !hardwareVertexData4->shapes)
			{
				hardwareVertexData4->currentShape =
					shapes =
					hardwareVertexData4->shapes =
					rsManager->getBlock(hardwareVertexData4->numShapes);
			}

			if (shapes && (shapes < (hardwareVertexData4->shapes + hardwareVertexData4->numShapes)))
			{
				*shapes = *render_shape;
				shapes ++;
			}

			hardwareVertexData4->currentShape = shapes;
		}
		else if (hardwareVertexData5 && hardwareVertexData5->flags == flags)
		{
			TG_RenderShape * shapes = hardwareVertexData5->currentShape;
			if (!shapes && !hardwareVertexData5->shapes)
			{
				hardwareVertexData5->currentShape =
					shapes =
					hardwareVertexData5->shapes =
					rsManager->getBlock(hardwareVertexData5->numShapes);
			}

			if (shapes && (shapes < (hardwareVertexData5->shapes + hardwareVertexData5->numShapes)))
			{
				*shapes = *render_shape;
				shapes ++;
			}

			hardwareVertexData5->currentShape = shapes;
		}
		else	//If we got here, something is really wrong
		{
#ifdef _DEBUG
			SPEW(("GRAPHICS", "Flags do not match any set of untextured shapes\n"));
#endif
		}
	}
}

// the same layout as Stuff's entries
mat4 gos2my(const glm::mat4& m)
{
	const float* e = &m[0][0];
	return mat4(
		e[0], e[1], e[2], e[3],
		e[4], e[5], e[6], e[7],
		e[8], e[9], e[10], e[11],
		e[12], e[13], e[14], e[15]);
}


////////////////////////////////////////////////////////////////////////////////
class ShapeRenderer {

	HGOSRENDERMATERIAL mat_;
	// looked up once per node: about 1500 draws per eye in VR
	HGOSMATERIALPARAM world_, wvp_, projection_, vp_, mesh_params_, sun_color_, sun_dir_, ambient_;

public:

	// for one node, whose draws then change no state. The alpha test state must
	// be set: it picks the material's variant
	void setMaterial(DWORD texture_id)
	{
		gos_SetRenderState(gos_State_Texture, texture_id);
		gos_ApplyRenderStates();

		mat_ = texture_id == 0 ? gos_getRenderMaterial("gos_vertex_lighted") : gos_getRenderMaterial("gos_tex_vertex_lighted");

		world_ = gos_GetRenderMaterialParameter(mat_, "world_");
		wvp_ = gos_GetRenderMaterialParameter(mat_, "wvp_");
		projection_ = gos_GetRenderMaterialParameter(mat_, "projection_");
		vp_ = gos_GetRenderMaterialParameter(mat_, "vp");
		// the untextured shader has no such uniforms: the setter skips them
		mesh_params_ = gos_GetRenderMaterialParameter(mat_, "mesh_params_");
		sun_color_ = gos_GetRenderMaterialParameter(mat_, "light_sun_color_");
		sun_dir_ = gos_GetRenderMaterialParameter(mat_, "light_sun_dir_");
		ambient_ = gos_GetRenderMaterialParameter(mat_, "light_ambient_");

		gos_SetRenderMaterialUniformBlockBindingPoint(mat_, "SceneData", SCENE_DATA_ATTACHMENT_SLOT);

		// the sign of stale shaders, now the by-name setters no longer run
		static bool warned = false;
		if (texture_id != 0 && !warned && !(world_ && wvp_ && projection_ && vp_ && mesh_params_ && sun_color_ && sun_dir_ && ambient_))
		{
			warned = true;
			printf("[MESH] gos_tex_vertex_lighted lacks a uniform this build sets: shaders/ out of date?\n");
		}

		// the sampler units; each draw then needs only its parameters
		gos_ApplyRenderMaterial(mat_);
	}

	void render(const TG_RenderShape& rs, const mat4& world, const mat4& wvp, float hud_element, float vr_sky)
	{
		gos_SetRenderViewport(rs.viewport_[2], rs.viewport_[3], rs.viewport_[0], rs.viewport_[1]);

		gos_SetRenderMaterialParameterMat4(world_, (const float*)world);
		gos_SetRenderMaterialParameterMat4(wvp_, (const float*)wvp);

		// w: the valley fog at the object (not on the HUD or the sky)
		float valley = 0.0f;
		if (hud_element == 0.0f && vr_sky == 0.0f && valleyfog::active())
		{
			const glm::vec3 t = mc2::math::getTranslation(rs.mw_);	// the camera's axes
			valley = valleyfog::at(-t.x, t.z, t.y);
		}
		const float mesh_params[4] = { rs.alpha_, hud_element, vr_sky, valley };
		gos_SetRenderMaterialParameterFloat4(mesh_params_, mesh_params);

		gos_SetRenderMaterialParameterFloat4(sun_color_, rs.lights_.lightColor[HW_LIGHT_SUN]);
		gos_SetRenderMaterialParameterFloat4(sun_dir_, rs.lights_.sunDir);
		gos_SetRenderMaterialParameterFloat4(ambient_, rs.lights_.lightColor[HW_LIGHT_AMBIENT]);

		gos_SetRenderMaterialParameterMat4(projection_, (const float*)gos_GetProjection());
		gos_SetRenderMaterialParameterFloat4(vp_, (const float*)gos_GetRenderViewport());

		gos_ApplyRenderMaterialParameters(mat_);

		// TODO: either use this or setMat4("wvp_", ...);
		//mat->setTransform(*wvp_);

		gos_RenderIndexedArrayBatched(rs.ib_, rs.vb_, rs.vdecl_);
	}

};

void GatherLightsParameters(TG_HWLightsData* lights)
{
	GatherLightsParameters(lights, std::span<TG_Light* const>(TG_Shape::s_listOfLights, TG_Shape::s_numLights));
}

void GatherLightsParameters(TG_HWLightsData* lights, std::span<TG_Light* const> listOfLights)
{
	gosASSERT(lights);

	// from nothing: what was gathered last must not stay in a slot now off, and
	// entries are compared whole
	*lights = TG_HWLightsData();

	uint32_t num_lights = 0;

	for (size_t iLight = 0; iLight < listOfLights.size(); iLight++)
	{
		if ((listOfLights[iLight] != NULL) && (listOfLights[iLight]->active))
		{
			const DWORD type = listOfLights[iLight]->lightType;

			// counts every active light: none at all draws a shape at full white
			// (calc_light), a list the shader cannot read does not
			num_lights++;

			// each in its own slot, not the next free one: a tree turns the sun
			// off while it transforms, and its ambient then lit it as a sun
			// (black when facing away). The shader reads no other kind of light.
			int slot = -1;
			switch (type)
			{
			case TG_LIGHT_AMBIENT:
				slot = HW_LIGHT_AMBIENT;
				break;
			case TG_LIGHT_INFINITE:
			case TG_LIGHT_INFINITEWITHFALLOFF:
				slot = HW_LIGHT_SUN;
				break;
			case TG_LIGHT_POINT:
			case TG_LIGHT_TERRAIN:
			case TG_LIGHT_SPOT:
				break;
			default:
				STOP(("Unknown light type id: %d", type));
			}
			// the first of a kind, as before
			if ((slot < 0) || (lights->lightColor[slot][3] != 0.0f))
				continue;

			if (slot == HW_LIGHT_SUN)
			{
				const glm::vec3 uVec = mc2::math::localForwardInWorld(listOfLights[iLight]->lightToWorld);
				lights->sunDir[0] = uVec.x;
				lights->sunDir[1] = uVec.y;
				lights->sunDir[2] = uVec.z;
			}

			DWORD startLight = listOfLights[iLight]->GetaRGB();

			lights->lightColor[slot][0] = ((startLight >> 16) & 0x000000ff) / 255.0f;
			lights->lightColor[slot][1] = ((startLight >> 8) & 0x000000ff) / 255.0f;
			lights->lightColor[slot][2] = ((startLight) & 0x000000ff) / 255.0f;
			lights->lightColor[slot][3] = 1.0f;
		}
	}

	lights->sunDir[3] = (float)num_lights;
}



//----------------------------------------------------------------------
// The GPU mesh nodes (ShapeRenderer), whose vertices the shader transforms.
// Leaves the viewport and the states it sets as the CPU lists expect them.
void MC_TextureManager::renderHardwareNodes (DWORD mustHave, DWORD mustNotHave)
{
	static bool bSkip = true;
	ShapeRenderer shape_renderer;
	const bool gpuMeshes = drawnView().gpuMeshes;
	// -bench: the part of world_lists that is GPU meshes
	static const int benchListsMesh = gos_BenchStageId("lists_mesh");
	gos_BenchStageStart(benchListsMesh);

	gos_SetRenderState(gos_State_Culling, gos_Cull_CW);

	for (size_t i = 0; i<nextAvailableHardwareVertexNode; i++)
	{
		if (((masterHardwareVertexNodes[i].flags & mustHave) == mustHave) &&
			!(masterHardwareVertexNodes[i].flags & mustNotHave) &&
			(masterHardwareVertexNodes[i].shapes))
		{
			if (masterHardwareVertexNodes[i].flags & MC2_ISTERRAIN)
				gos_SetRenderState(gos_State_TextureAddress, gos_TextureClamp);
			else
				gos_SetRenderState(gos_State_TextureAddress, gos_TextureWrap);
			// the alpha test picks the shader variant that discards (gosRenderer
			// getFlagsFromStates); without this the GPU path drew alpha textures'
			// transparent texels as their underlying black (trees as black boards)
			gos_SetRenderState(gos_State_AlphaTest, (masterHardwareVertexNodes[i].flags & MC2_ALPHATEST) ? 1 : 0);
			// VR: the eyes are multisampled, so a cut-out's soft alpha edge covers
			// part of a pixel, with no sorting. Blended nodes have their blend.
			gos_SetRenderState(gos_State_AlphaToCoverage, (gpuMeshes && (masterHardwareVertexNodes[i].flags & MC2_DRAWSOLID) && (masterHardwareVertexNodes[i].flags & MC2_ALPHATEST)) ? 1 : 0);
			// the compass: at full light, out of the fog (not the sky, also a
			// HUD element but solid)
			const float hudElement = ((masterHardwareVertexNodes[i].flags & MC2_ISCOMPASS) && (masterHardwareVertexNodes[i].flags & MC2_DRAWALPHA)) ? 1.0f : 0.0f;

			// VR: the sky is the solid HUD element; see the shader for why it fades
			const float vrSky = (gpuMeshes && (masterHardwareVertexNodes[i].flags & MC2_ISCOMPASS) && (masterHardwareVertexNodes[i].flags & MC2_DRAWSOLID)) ? 1.0f : 0.0f;

			uint32_t totalShapes = masterHardwareVertexNodes[i].numShapes;
			// in case less shapes were addded in Render() that it was "promised" in Update(), generally etter to investigate and remove all such cases
			if (masterHardwareVertexNodes[i].currentShape != (masterHardwareVertexNodes[i].shapes + masterHardwareVertexNodes[i].numShapes))
			{
				totalShapes = masterHardwareVertexNodes[i].currentShape - masterHardwareVertexNodes[i].shapes;
			}
			for (uint32_t sh = 0; sh < totalShapes; ++sh)
			{
				DWORD textureIndex = masterHardwareVertexNodes[i].textureIndex;
				if (textureIndex == 1227 && bSkip)
					continue;

				static bool b_old_way = false;
				if (b_old_way)
				{
					gos_EndIndexedArrayBatch();	// it unbinds what the batch left bound
					gos_SetRenderState(gos_State_Texture, masterTextureNodes[textureIndex].get_gosTextureHandle());
					TG_RenderShape* rs = masterHardwareVertexNodes[i].shapes + sh;
					gos_SetRenderViewport(rs->viewport_[2], rs->viewport_[3], rs->viewport_[0], rs->viewport_[1]);


					//gos_SetRenderViewport(0, 0, Environment.drawableWidth, Environment.drawableHeight);
					// TODO: set mvp_ in a separate function, like gos_set_render_camera(mvp_)...
					gos_RenderIndexedArray(rs->ib_, rs->vb_, rs->vdecl_, &rs->mvp_[0][0]);
				}
				else
				{
					if (sh == 0)	// one texture and one alpha test per node
						shape_renderer.setMaterial(masterTextureNodes[textureIndex].get_gosTextureHandle());

					TG_RenderShape* rs = masterHardwareVertexNodes[i].shapes + sh;
					if (rs->retained_)
						TG_Shape::forThisEye(*rs);
					shape_renderer.render(*rs, gos2my(rs->mw_), gos2my(rs->mvp_), hudElement, vrSky);
				}

			}

			//Reset the list to zero length to avoid drawing more then once!
			//Also comes in handy if gameLogic is not called.
			// (what is on the mesh list stays)
			TG_RenderShape* keep = masterHardwareVertexNodes[i].shapes;
			for (uint32_t sh = 0; sh < totalShapes; ++sh)
			{
				if (masterHardwareVertexNodes[i].shapes[sh].retained_)
				{
					if (keep != masterHardwareVertexNodes[i].shapes + sh)
						*keep = masterHardwareVertexNodes[i].shapes[sh];
					keep++;
				}
			}
			masterHardwareVertexNodes[i].currentShape = keep;
			//masterHardwareVertexNodes[i].numShapes = 0;
		}
	}

	gos_EndIndexedArrayBatch();

	// restore state as all old-style geometry is culled on CPU and all vertices are already pretransformed
	gos_SetRenderState(gos_State_Culling, gos_Cull_None);
	gos_SetRenderState(gos_State_AlphaTest, 0);		// set per node above
	gos_SetRenderState(gos_State_AlphaToCoverage, 0);

	// restore viewport
	gos_SetRenderViewport(0, 0, Environment.drawableWidth, Environment.drawableHeight);
	gos_BenchStageStop(benchListsMesh);
}

//----------------------------------------------------------------------
// The ground term (ground_term.h) for this frame's terrain, or this eye's:
// the matrix that takes a projected vertex, (x, y, z, 1) / rhw, back to the
// world, from the camera that projected it (Camera::projectZWith: the world
// turned to the camera's axes, worldToClip as MultiplyPoint applies it, then
// the viewport). False when there is none to draw with.
static bool setGroundTerm (void)
{
	const mc2::ground_term::State &g = mc2::ground_term::state();
	if (!g.on() || !eye || !eye->usePerspective)
		return false;

	// Camera::projectZWith is linear in homogeneous coordinates: a world point p
	// goes to (x, y, z, 1) / w. Four points in front of the camera give that
	// matrix's columns, whose inverse the vertex shader uses.
	glm::dvec3 origin = glm::dvec3(eye->getCameraOrigin()) + glm::dvec3(eye->getLookVector()) * 1000.0;
	glm::dvec4 image[4];
	for (int i = 0; i < 4; i++)
	{
		glm::vec3 point = glm::vec3(origin);
		if (i > 0)
			point[i - 1] += 256.0f;
		Stuff::Vector4D screen;
		eye->projectZSigned(point, screen);
		if (screen.w == 0.0f)
			return false;
		image[i] = glm::dvec4(screen.x, screen.y, screen.z, 1.0) / static_cast<double>(screen.w);
	}
	glm::dmat4 project(0.0);
	for (int i = 0; i < 3; i++)
		project[i] = (image[i + 1] - image[0]) / 256.0;
	project[3] = image[0] - project * glm::dvec4(origin, 0.0);
	if (fabs(glm::determinant(project)) < 1e-30)
		return false;
	// GameOS takes matrices row by row (it uploads them transposed)
	const glm::mat4 unproject(glm::transpose(glm::inverse(project)));

	// w: seconds for the shoreline's drift, wrapped so a float keeps its fraction
	const float seconds = static_cast<float>(fmod(gos_GetElapsedTime(), 3600.0));
	const float map[4] = { g.west, g.north, 1.0f / g.side, seconds };
	// z: the baked object shadows, weighed out live when the Shadows option is off;
	// w: the shoreline look (ShorelineLook, shaders/include/shoreline.hglsl)
	const float shore = static_cast<float>(mc2::render_options::current().shorelineLook);
	const float params[4] = { g.strength, g.relief, useShadows ? 1.0f : 0.0f, shore };
	gos_SetGroundTerm(&unproject[0][0], map, params);
	return true;
}

// Whether a node of the terrain lists draws with the ground term: all of the
// terrain but the splat, which multiplies what is under it.
static void groundTermFor (bool groundTerm, DWORD flags)
{
	const bool use = groundTerm && (flags & MC2_ISTERRAIN) && !(flags & MC2_ISSPLAT);
	gos_SetRenderState( gos_State_Multitexture, use ? gos_Multitexture_GroundTerm : gos_Multitexture_None);
	gos_SetRenderState( gos_State_Texture2, use ? mc2::ground_term::state().texture : 0);
}

//----------------------------------------------------------------------
// A pass over the colour map (quad.cpp queues it in place of the detail
// texture, on a node flagged MC2_ISSPLAT): the node's triangles with two
// textures, Modulate 2x, so 0.5 keeps the colour map's colour and light. The
// node is emptied whether it was drawn or not: quad.cpp queues it again for
// the next eye or frame.
void MC_TextureManager::renderOverPass (DWORD nodeId, DWORD multitexture, DWORD tex1, DWORD tex2, DWORD address)
{
	MC_VertexArrayNode *node = masterTextureNodes[nodeId].vertexData;
	if (!node || !node->vertices)
		return;
	const DWORD totalVertices = node->currentVertex - node->vertices;
	if (totalVertices)
	{
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_Modulate2X);
		gos_SetRenderState( gos_State_TextureAddress, address );
		gos_SetRenderState( gos_State_Multitexture, multitexture);
		gos_SetRenderState( gos_State_Texture, tex1);
		gos_SetRenderState( gos_State_Texture2, tex2);

		//In batches, as the other lists are sent down.
		for (DWORD done = 0; done < totalVertices; done += MAX_SENDDOWN)
		{
			const DWORD n = (totalVertices - done < MAX_SENDDOWN) ? totalVertices - done : MAX_SENDDOWN;
			gos_RenderIndexedArray( node->vertices + done, n, indexArray, n );
		}

		gos_SetRenderState( gos_State_Multitexture, gos_Multitexture_None);
		gos_SetRenderState( gos_State_Texture2, 0);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
	}

	//Reset the list to zero length to avoid drawing more then once!
	node->currentVertex = node->vertices;
}

//----------------------------------------------------------------------
// The ground materials (TerrainSplat): one node, the weights, with the
// materials on the second unit.
void MC_TextureManager::renderTerrainSplat (void)
{
	if (!Terrain::terrainTextures2)
		return;
	const TerrainSplat &splat = Terrain::terrainTextures2->getSplat();
	if (!splat.on())
		return;

	HGOSRENDERMATERIAL mat = gos_getRenderMaterial("gos_terrain_splat");
	if (mat)
	{
		//z: each quarter's inset against bleeding (a few texels of a 1024 to
		// 4096 square), w: the span left inside it
		const float inset = 1.0f / 512.0f;
		const float params[4] = { splat.tiling, splat.strength, inset, 0.5f - 2.0f * inset };
		gos_SetRenderMaterialParameterFloat4(mat, "splat_params", params);
	}

	renderOverPass(splat.weights, gos_Multitexture_TerrainSplat, masterTextureNodes[splat.weights].get_gosTextureHandle(),
				   masterTextureNodes[splat.layers].get_gosTextureHandle(), gos_TextureClamp);
}

//----------------------------------------------------------------------
// The ground detail pass (GROUND-DETAIL.md, layer b), on maps with no splat:
// the colour map's detail texture on the first unit, a tiling noise texture
// (ground_noise.h) on the second, u and v the place on the map.
static DWORD groundNoiseTexture = 0;
extern float worldUnitsPerMeter;	// mission.cpp

void releaseGroundDetail()
{
	if (groundNoiseTexture)
		gos_DestroyTexture(groundNoiseTexture);
	groundNoiseTexture = 0;
}

void MC_TextureManager::renderGroundDetail (void)
{
	const int level = mc2::render_options::current().groundDetail;
	if (level <= 0 || !Terrain::terrainTextures2 || Terrain::terrainTextures2->getSplat().on() || !eye)
		return;
	const DWORD nodeId = Terrain::terrainTextures2->getDetailHandle();
	if (nodeId == 0xffffffff)
		return;

	HGOSRENDERMATERIAL mat = gos_getRenderMaterial("gos_ground_detail");
	if (mat)
	{
		// x: world units across the map, y: metres per world unit, z: the level,
		// w: how far the relief reaches, as a scale on the ground a pixel covers
		const float reach[3] = { 1.0f, 2.5f, 5.0f };
		const int r = mc2::render_options::current().groundDetailReach;
		const float params[4] = { Terrain::worldUnitsMapSide, 1.0f / worldUnitsPerMeter, static_cast<float>(level),
			reach[r < 0 ? 0 : (r > 2 ? 2 : r)] };
		// towards the sun in the shader's map frame (v runs south)
		const glm::vec3 sun = eye->lightDirection;
		const float sunParam[4] = { sun.x, -sun.y, sun.z, 0.0f };
		gos_SetRenderMaterialParameterFloat4(mat, "gd_params", params);
		gos_SetRenderMaterialParameterFloat4(mat, "gd_sun", sunParam);
	}
	if (!groundNoiseTexture)
	{
		std::vector<uint8_t> file = ground_noise::tga();
		groundNoiseTexture = gos_NewTextureFromMemory(gos_Texture_Alpha, "ground_noise.tga", file.data(),
													  static_cast<DWORD>(file.size()));
	}

	renderOverPass(nodeId, gos_Multitexture_GroundDetail, masterTextureNodes[nodeId].get_gosTextureHandle(),
				   groundNoiseTexture, gos_TextureWrap);
}

//----------------------------------------------------------------------
// Draws all textures with isTerrain set that are solid first,
// then draws all alpha with isTerrain set.
void MC_TextureManager::renderLists (void)
{
	if (Environment.Renderer == 3)
	{
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_OneZero);
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeFlat);
		gos_SetRenderState( gos_State_MonoEnable, 1);
		gos_SetRenderState( gos_State_Perspective, 0);
		gos_SetRenderState( gos_State_Clipping, 1);
		gos_SetRenderState( gos_State_AlphaTest, 0);
		gos_SetRenderState( gos_State_Specular, 0);
		gos_SetRenderState( gos_State_Dither, 0);
		gos_SetRenderState( gos_State_TextureMapBlend, gos_BlendDecal);
		gos_SetRenderState( gos_State_Filter, gos_FilterNone);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureClamp );
		gos_SetRenderState( gos_State_ZCompare, 1);
		gos_SetRenderState(	gos_State_ZWrite, 1);
	}
	else
	{
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_OneZero);
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeGouraud);
		gos_SetRenderState( gos_State_MonoEnable, 0);
		gos_SetRenderState( gos_State_Perspective, 1);
		gos_SetRenderState( gos_State_Clipping, 1);
		gos_SetRenderState( gos_State_AlphaTest, 0);
		gos_SetRenderState( gos_State_Specular, 1);
		gos_SetRenderState( gos_State_Dither, 1);
		gos_SetRenderState( gos_State_TextureMapBlend, gos_BlendModulate);
		gos_SetRenderState( gos_State_Filter, gos_FilterBiLinear);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureClamp );
		gos_SetRenderState( gos_State_ZCompare, 1);
		gos_SetRenderState(	gos_State_ZWrite, 1);
	}
		
	DWORD fogColor = eye->fogColor;
	//-----------------------------------------------------
	// FOG time.  Set Render state to FOG on!
	if (useFog)
	{
		//gos_SetRenderState( gos_State_Fog, (int)&fogColor);
		gos_SetRenderState( gos_State_Fog, fogColor); // sebi
	}
	else
	{
		gos_SetRenderState( gos_State_Fog, 0);
	}

    // update scene data uniform buffer
    sceneData_->fog_start = eye->fogStart;
    sceneData_->fog_end = eye->fogFull;
    sceneData_->min_haze_dist = Camera::MinHazeDistance;
    sceneData_->dist_factor = Camera::DistanceFactor;
    glm::vec3 cp = eye->getCameraOrigin();
    sceneData_->cam_pos[0] = cp.x;
    sceneData_->cam_pos[1] = cp.y;
    sceneData_->cam_pos[2] = cp.z;
    sceneData_->cam_pos[3] = 1.0f;
	vec4 fc = uint32_to_vec4(eye->fogColor);
    sceneData_->fog_color[0] = fc.z;
    sceneData_->fog_color[1] = fc.y;
    sceneData_->fog_color[2] = fc.x;
    sceneData_->fog_color[3] = fc.w;
    sceneData_->baseVertexColor = uint32_to_vec4(BaseVertexColor).zyxw();
    if (drawnView().edgeFade && land)
    {
        const vr_edge_fade::Range edgeRange = vr_edge_fade::rangeFor(Terrain::visibleVerticesPerSide, Terrain::worldUnitsPerVertex);
        const glm::vec3 edgeCentre = eye->getPosition();
        // the shaders' world is the camera origin's: x is -x, z is y
        sceneData_->vr_edge[0] = -edgeCentre.x;
        sceneData_->vr_edge[1] = edgeCentre.y;
        sceneData_->vr_edge[2] = edgeRange.start;
        sceneData_->vr_edge[3] = edgeRange.invWidth;
    }
    else
    {
        sceneData_->vr_edge[0] = sceneData_->vr_edge[1] = sceneData_->vr_edge[2] = sceneData_->vr_edge[3] = 0.0f;
    }
    gos_UpdateBuffer(sceneDataBuffer_, sceneData_, 0, sizeof(TG_HWSceneData));

    // the terrain lists below draw with the ground term while it is on
    const bool groundTerm = setGroundTerm();

	renderHardwareNodes(MC2_DRAWSOLID, 0);

	bool bSkip_DRAWSOLID = false;
	for (long i=0;i<nextAvailableVertexNode && !bSkip_DRAWSOLID;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_DRAWSOLID) &&
			(masterVertexNodes[i].vertices))
		{
			if (masterVertexNodes[i].flags & MC2_ISTERRAIN)
				gos_SetRenderState( gos_State_TextureAddress, gos_TextureClamp );
			else
				gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
			groundTermFor(groundTerm, masterVertexNodes[i].flags);

			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}

			if (totalVertices && (totalVertices < MAX_SENDDOWN))
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
			}
			else if (totalVertices > MAX_SENDDOWN)
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				
				//Must divide up vertices into batches of 10,000 each to send down.
				// Somewhere around 20000 to 30000 it really gets screwy!!!
				long currentVertices = 0;
				while (currentVertices < totalVertices)
				{
					gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
					long tVertices = totalVertices - currentVertices;
					if (tVertices > MAX_SENDDOWN)
						tVertices = MAX_SENDDOWN;
					
					gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
					
					currentVertices += tVertices;
				}
			}

			//Reset the list to zero length to avoid drawing more then once!
			//Also comes in handy if gameLogic is not called.
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}
	
	groundTermFor(false, 0);

	if (Environment.Renderer == 3)
	{
		//Do NOT draw the water as transparent in software
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
	}
	else
	{
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
	}
	
    // sebi: split in 2 parts, first draw objects which have alpha test off, then with alpha test on
    for(int states = 0; states < 2; ++states) 
    {   
        gos_SetRenderState( gos_State_AlphaTest, states);

        for (int i=0;i<nextAvailableVertexNode;i++)
        {
            if ((masterVertexNodes[i].flags & MC2_ISTERRAIN) &&
                    (masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
                    !(masterVertexNodes[i].flags & (MC2_ISCRATERS | MC2_ISSPLAT)) &&
                    (masterVertexNodes[i].flags & MC2_ALPHATEST)==states*MC2_ALPHATEST &&
                    (masterVertexNodes[i].vertices))
            {
                groundTermFor(groundTerm, masterVertexNodes[i].flags);
                DWORD totalVertices = masterVertexNodes[i].numVertices;
                if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
                {
                    totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
                }

                if (totalVertices && (totalVertices < MAX_SENDDOWN))
                {
                    gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
                    gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
                }
                else if (totalVertices > MAX_SENDDOWN)
                {
                    gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());

                    //Must divide up vertices into batches of 10,000 each to send down.
                    // Somewhere around 20000 to 30000 it really gets screwy!!!
                    long currentVertices = 0;
                    while (currentVertices < totalVertices)
                    {
                        gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
                        long tVertices = totalVertices - currentVertices;
                        if (tVertices > MAX_SENDDOWN)
                            tVertices = MAX_SENDDOWN;

                        gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );

                        currentVertices += tVertices;
                    }
                }

                //Reset the list to zero length to avoid drawing more then once!			
                //Also comes in handy if gameLogic is not called.
                masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
            }
        }
    }
    //reset alpha test at the end
    gos_SetRenderState( gos_State_AlphaTest, 0);
    groundTermFor(false, 0);

	renderTerrainSplat();
	renderGroundDetail();

	// stones, tufts and bushes on the ground just drawn (GROUND-DETAIL.md)
	ground_cover::render();


	//<< sebi: added this section to draw objects which do not have terrain underlayer (those are added in quad.cpp, see (*) there )
	if (Environment.Renderer != 3)
	{
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeGouraud);
		gos_SetRenderState(	gos_State_ZWrite, 1);
	}

	for (int i=0;i<nextAvailableVertexNode;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_ISTERRAIN) &&
			!(masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
			(masterVertexNodes[i].flags & MC2_ISCRATERS) && 
			(masterVertexNodes[i].vertices))
		{
			groundTermFor(groundTerm, masterVertexNodes[i].flags);
			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}
	
			if (totalVertices && (totalVertices < MAX_SENDDOWN))
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
			}
			else if (totalVertices > MAX_SENDDOWN)
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				
				//Must divide up vertices into batches of 10,000 each to send down.
				// Somewhere around 20000 to 30000 it really gets screwy!!!
				long currentVertices = 0;
				while (currentVertices < totalVertices)
				{
					gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
					long tVertices = totalVertices - currentVertices;
					if (tVertices > MAX_SENDDOWN)
						tVertices = MAX_SENDDOWN;
					
					gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
					
					currentVertices += tVertices;
				}
			}
			
			//Reset the list to zero length to avoid drawing more then once!			
			//Also comes in handy if gameLogic is not called.
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}
	groundTermFor(false, 0);
	//<< sebi: end of added block

	if (Environment.Renderer == 3)
	{
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeFlat);
	}

	// now begins block which draws quads that have underlayers, so we do not draw in Z-buffer
	if (Environment.Renderer != 3)
	{
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeGouraud);
		// sebi: do not draw in depth for terrain overlays, otherwise other overlay data, like craters, start to flicker
		gos_SetRenderState(	gos_State_ZWrite, 0);
	}

    // sebi: split in 2 parts, first draw objects which have alpha test off, then with alpha test on
    for(int states = 0; states < 2; ++states) 
    {   
        gos_SetRenderState( gos_State_AlphaTest, states);
        //Draw the Overlays after the detail textures on the terrain.  There should never be anything here in the OLD universe.
        for (int i=0;i<nextAvailableVertexNode;i++)
        {
            if ((masterVertexNodes[i].flags & MC2_ISTERRAIN) &&
                    (masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
                    (masterVertexNodes[i].flags & MC2_ISCRATERS) && 
                    (masterVertexNodes[i].flags & MC2_ALPHATEST)==states*MC2_ALPHATEST &&
                    (masterVertexNodes[i].vertices))
            {
                groundTermFor(groundTerm, masterVertexNodes[i].flags);
                DWORD totalVertices = masterVertexNodes[i].numVertices;
                if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
                {
                    totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
                }

                if (totalVertices && (totalVertices < MAX_SENDDOWN))
                {
                    gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
                    gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
                }
                else if (totalVertices > MAX_SENDDOWN)
                {
                    gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());

                    //Must divide up vertices into batches of 10,000 each to send down.
                    // Somewhere around 20000 to 30000 it really gets screwy!!!
                    long currentVertices = 0;
                    while (currentVertices < totalVertices)
                    {
                        gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
                        long tVertices = totalVertices - currentVertices;
                        if (tVertices > MAX_SENDDOWN)
                            tVertices = MAX_SENDDOWN;

                        gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );

                        currentVertices += tVertices;
                    }
                }

                //Reset the list to zero length to avoid drawing more then once!			
                //Also comes in handy if gameLogic is not called.
                masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
            }
        }
    }
    // reset alpha test at the end
    gos_SetRenderState( gos_State_AlphaTest, 0);
    groundTermFor(false, 0);



	gos_SetRenderState( gos_State_TextureAddress, gos_TextureClamp );
	gos_SetRenderState(	gos_State_ZWrite, 0);
	gos_SetRenderState( gos_State_ShadeMode, gos_ShadeFlat);
	
 	//Draw the Craters after the detail textures on the terrain.  There should never be anything here in the OLD universe.
	// DO NOT draw craters or footprints in software
	if (Environment.Renderer != 3)
	{
		for (int i=0;i<nextAvailableVertexNode;i++)
		{
			if (!(masterVertexNodes[i].flags & MC2_ISTERRAIN) &&
				(masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
				(masterVertexNodes[i].flags & MC2_ISCRATERS) && 
				(masterVertexNodes[i].vertices))
			{
				DWORD totalVertices = masterVertexNodes[i].numVertices;
				if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
				{
					totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
				}
		
				if (totalVertices && (totalVertices < MAX_SENDDOWN))
				{
					gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
					gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
				}
				else if (totalVertices > MAX_SENDDOWN)
				{
					gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
					
					//Must divide up vertices into batches of 10,000 each to send down.
					// Somewhere around 20000 to 30000 it really gets screwy!!!
					long currentVertices = 0;
					while (currentVertices < totalVertices)
					{
						gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
						long tVertices = totalVertices - currentVertices;
						if (tVertices > MAX_SENDDOWN)
							tVertices = MAX_SENDDOWN;
						
						gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
						
						currentVertices += tVertices;
					}
				}
				
				//Reset the list to zero length to avoid drawing more then once!			
				//Also comes in handy if gameLogic is not called.
				masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
			}
		}
	}

	if (Environment.Renderer == 3)
	{
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeFlat);
		gos_SetRenderState(	gos_State_ZWrite, 1);
		gos_SetRenderState( gos_State_ZCompare, 2);
	}
	else
	{
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeFlat);
		gos_SetRenderState( gos_State_MonoEnable, 1);
		gos_SetRenderState( gos_State_Perspective, 0);
		gos_SetRenderState( gos_State_Specular, 1);
		// sebi: shadows do not draw in depth, we do not want z-fighting
		gos_SetRenderState(	gos_State_ZWrite, 0);
		gos_SetRenderState( gos_State_ZCompare, 2);
	}

	//NEVER draw shadows in Software.
	if (Environment.Renderer != 3)
	{
		for (int i=0;i<nextAvailableVertexNode;i++)
		{
			 if	((masterVertexNodes[i].flags & MC2_ISSHADOWS) &&
				(masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
				(masterVertexNodes[i].vertices))
			{
				DWORD totalVertices = masterVertexNodes[i].numVertices;
				if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
				{
					totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
				}
			
				if (totalVertices && (totalVertices < MAX_SENDDOWN))
				{
					gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
					gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
				}
				else if (totalVertices > MAX_SENDDOWN)
				{
					gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
					
					//Must divide up vertices into batches of 10,000 each to send down.
					// Somewhere around 20000 to 30000 it really gets screwy!!!
					long currentVertices = 0;
					while (currentVertices < totalVertices)
					{
						gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
						long tVertices = totalVertices - currentVertices;
						if (tVertices > MAX_SENDDOWN)
							tVertices = MAX_SENDDOWN;
						
						gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
						
						currentVertices += tVertices;
					}
				}
				
				//Reset the list to zero length to avoid drawing more then once!
				//Also comes in handy if gameLogic is not called.
				masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
			}
		}
	}


	gos_SetRenderState( gos_State_ZCompare, 1);
	if (Environment.Renderer != 3)
	{
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeGouraud);
		gos_SetRenderState(	gos_State_ZWrite, 1);
	}
	
    // sebi: split in 2 parts, first draw objects which have alpha test off, then with alpha test on
    // FIXME: becase some objects are drawn with alphs blend + depth write rather then alpha test, if order is wrong
    // then objects which are behind may not be visible: e.g. hangar in first mission - under some angles "window" mesh is 
    // drawn after hangar shell and it is failing depth test
    for(int states = 0; states < 2; ++states) 
    {   
        gos_SetRenderState( gos_State_AlphaTest, states);
        for (int i=nextAvailableVertexNode-1;i>=0;i--)
        {
            if (!(masterVertexNodes[i].flags & MC2_ISTERRAIN) &&
                    !(masterVertexNodes[i].flags & MC2_ISSHADOWS) &&
                    !(masterVertexNodes[i].flags & MC2_ISCOMPASS) &&
                    !(masterVertexNodes[i].flags & MC2_ISCRATERS) &&
                    !(masterVertexNodes[i].flags & MC2_ISMARKER) &&
                    (masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
                    (masterVertexNodes[i].flags & MC2_ALPHATEST)==states*MC2_ALPHATEST &&
                    (masterVertexNodes[i].vertices))
            {
                DWORD totalVertices = masterVertexNodes[i].numVertices;
                if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
                {
                    totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
                }

                if (totalVertices && (totalVertices < MAX_SENDDOWN))
                {
                    gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
                    gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
                }
                else if (totalVertices > MAX_SENDDOWN)
                {
                    gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());

                    //Must divide up vertices into batches of 10,000 each to send down.
                    // Somewhere around 20000 to 30000 it really gets screwy!!!
                    long currentVertices = 0;
                    while (currentVertices < totalVertices)
                    {
                        gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
                        long tVertices = totalVertices - currentVertices;
                        if (tVertices > MAX_SENDDOWN)
                            tVertices = MAX_SENDDOWN;

                        gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );

                        currentVertices += tVertices;
                    }
                }

                //Reset the list to zero length to avoid drawing more then once!
                //Also comes in handy if gameLogic is not called.
                masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
            }
        }
    }
    //reset alpha test at the end
    gos_SetRenderState( gos_State_AlphaTest, 0);

	
	// The spinning markers. Their z is forced in front of the world, so a depth
	// write here, transparent texels included, would hide from every later draw
	// (the effects above all) the whole of the marker's quad
	gos_SetRenderState( gos_State_ZWrite, 0);
	for (int i=0;i<nextAvailableVertexNode;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_ISMARKER) &&
			(masterVertexNodes[i].flags & MC2_DRAWALPHA) &&
			(masterVertexNodes[i].vertices))
		{
			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}

			gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());

			long currentVertices = 0;
			while (currentVertices < (long)totalVertices)
			{
				long tVertices = totalVertices - currentVertices;
				if (tVertices > MAX_SENDDOWN)
					tVertices = MAX_SENDDOWN;

				gos_RenderIndexedArray( masterVertexNodes[i].vertices + currentVertices, tVertices, indexArray, tVertices );
				currentVertices += tVertices;
			}

			//Reset the list to zero length to avoid drawing more then once!
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}

	// VR: fading shapes on the GPU path, blended over everything solid. No depth
	// write: unsorted, what they do not hide must still draw
	if (drawnView().gpuMeshes)
	{
		gos_SetRenderState( gos_State_ZWrite, 0);
		renderHardwareNodes(MC2_DRAWALPHA, MC2_ISCOMPASS | MC2_ISMARKER);
		renderHardwareNodes(MC2_DRAWALPHA | MC2_ISMARKER, 0);	// over the fading shapes
		gos_SetRenderState( gos_State_ZWrite, 1);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
	}

	if (Environment.Renderer == 3)
	{
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeGouraud);
		gos_SetRenderState( gos_State_ZCompare, 1);
		gos_SetRenderState( gos_State_Fog, 0);
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_OneOne);
		gos_SetRenderState( gos_State_TextureMapBlend, gos_BlendModulateAlpha);
		gos_SetRenderState(	gos_State_ZWrite, 0);
		gos_SetRenderState( gos_State_MonoEnable, 1);
	}
	else
	{
		gos_SetRenderState( gos_State_ShadeMode, gos_ShadeGouraud);
		gos_SetRenderState( gos_State_Perspective, 1);
		gos_SetRenderState( gos_State_ZCompare, 1);
		gos_SetRenderState( gos_State_Fog, 0);
		gos_SetRenderState( gos_State_Specular, 0);
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_OneOne);
		gos_SetRenderState( gos_State_TextureMapBlend, gos_BlendModulateAlpha);
		gos_SetRenderState(	gos_State_ZWrite, 0);
		gos_SetRenderState( gos_State_MonoEnable, 0);
	}
				
	for (int i=0;i<nextAvailableVertexNode;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_ISEFFECTS) &&
			(masterVertexNodes[i].vertices))
		{
			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}
			
			const bool beam = (masterVertexNodes[i].flags & MC2_ISBEAM) != 0;
			if (beam)
				gos_SetRenderState( gos_State_Multitexture, gos_Multitexture_ProceduralBeam );

			if (totalVertices && (totalVertices < MAX_SENDDOWN))
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
			}
			else if (totalVertices > MAX_SENDDOWN)
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				
				//Must divide up vertices into batches of 10,000 each to send down.
				// Somewhere around 20000 to 30000 it really gets screwy!!!
				long currentVertices = 0;
				while (currentVertices < totalVertices)
				{
					gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
					long tVertices = totalVertices - currentVertices;
					if (tVertices > MAX_SENDDOWN)
						tVertices = MAX_SENDDOWN;
					
					gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
					
					currentVertices += tVertices;
				}
			}

			if (beam)
				gos_SetRenderState( gos_State_Multitexture, gos_Multitexture_None );
	
			//Reset the list to zero length to avoid drawing more then once!
			//Also comes in handy if gameLogic is not called.
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}
	
	gos_SetRenderState(	gos_State_ZWrite, 1);
	
	for (int i=0;i<nextAvailableVertexNode;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_ISSPOTLGT) &&
			(masterVertexNodes[i].vertices))
		{
			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}
			
			if (totalVertices && (totalVertices < MAX_SENDDOWN))
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
			}
			else if (totalVertices > MAX_SENDDOWN)
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				
				//Must divide up vertices into batches of 10,000 each to send down.
				// Somewhere around 20000 to 30000 it really gets screwy!!!
				long currentVertices = 0;
				while (currentVertices < totalVertices)
				{
					gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
					long tVertices = totalVertices - currentVertices;
					if (tVertices > MAX_SENDDOWN)
						tVertices = MAX_SENDDOWN;
					
					gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
					
					currentVertices += tVertices;
				}
			}
	
			//Reset the list to zero length to avoid drawing more then once!
			//Also comes in handy if gameLogic is not called.
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}
	
	gos_SetRenderState( gos_State_ZWrite, 0);
	gos_SetRenderState( gos_State_ZCompare, 0);
	gos_SetRenderState( gos_State_Perspective, 1);
 	gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
	gos_SetRenderState( gos_State_AlphaTest, 1);
	
 	for (int i=0;i<nextAvailableVertexNode;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_ISCOMPASS) &&
			(masterVertexNodes[i].vertices))
		{
			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}
			
			if (totalVertices && (totalVertices < MAX_SENDDOWN))
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
			}
			else if (totalVertices > MAX_SENDDOWN)
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				
				//Must divide up vertices into batches of 10,000 each to send down.
				// Somewhere around 20000 to 30000 it really gets screwy!!!
				long currentVertices = 0;
				while (currentVertices < totalVertices)
				{
					gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
					long tVertices = totalVertices - currentVertices;
					if (tVertices > MAX_SENDDOWN)
						tVertices = MAX_SENDDOWN;
					
					gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
					
					currentVertices += tVertices;
				}
			}
	
			//Reset the list to zero length to avoid drawing more then once!
			//Also comes in handy if gameLogic is not called.
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}
	
	// VR: the compass on the GPU path, in the states above: over everything, blended
	if (drawnView().gpuMeshes)
	{
		renderHardwareNodes(MC2_DRAWALPHA | MC2_ISCOMPASS, 0);
		gos_SetRenderState( gos_State_AlphaTest, 1);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureWrap );
	}

	gos_SetRenderState( gos_State_Filter, gos_FilterNone);
	
 	for (int i=0;i<nextAvailableVertexNode;i++)
	{
		if ((masterVertexNodes[i].flags & MC2_ISHUDLMNT) &&
			(masterVertexNodes[i].vertices))
		{
			DWORD totalVertices = masterVertexNodes[i].numVertices;
			if (masterVertexNodes[i].currentVertex != (masterVertexNodes[i].vertices + masterVertexNodes[i].numVertices))
			{
				totalVertices = masterVertexNodes[i].currentVertex - masterVertexNodes[i].vertices;
			}
			
			if (totalVertices && (totalVertices < MAX_SENDDOWN))
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				gos_RenderIndexedArray( masterVertexNodes[i].vertices, totalVertices, indexArray, totalVertices );
			}
			else if (totalVertices > MAX_SENDDOWN)
			{
				gos_SetRenderState( gos_State_Texture, masterTextureNodes[masterVertexNodes[i].textureIndex].get_gosTextureHandle());
				
				//Must divide up vertices into batches of 10,000 each to send down.
				// Somewhere around 20000 to 30000 it really gets screwy!!!
				long currentVertices = 0;
				while (currentVertices < totalVertices)
				{
					gos_VERTEX *v = masterVertexNodes[i].vertices + currentVertices;
					long tVertices = totalVertices - currentVertices;
					if (tVertices > MAX_SENDDOWN)
						tVertices = MAX_SENDDOWN;
					
					gos_RenderIndexedArray(v, tVertices, indexArray, tVertices );
					
					currentVertices += tVertices;
				}
			}
	
			//Reset the list to zero length to avoid drawing more then once!
			//Also comes in handy if gameLogic is not called.
			masterVertexNodes[i].currentVertex = masterVertexNodes[i].vertices;
		}
	}

	//Must turn zCompare back on for FXs
	gos_SetRenderState( gos_State_ZCompare, 1 );

	meshesRecorded_ = true;
}

DWORD MC_TextureManager::update (void)
{
	DWORD numTexturesFreed = 0;
	currentUsedTextures = 0;
	int64_t usedBytes = 0;

	// free textures unused for 2 seconds (60 turns at the old ~30 fps).
	// -bench: a turn is a fixed 1/30 s of game time, so keep the 30 turns
	// per second the rate starts at; measuring the wall clock would make
	// which textures are evicted depend on how fast the machine runs.
	if (gos_GetFixedFrameLength() == 0.0f)
		s_turnRate.update((uint32_t)timeGetTime(), turn);
	const long idleTurn = turn - s_turnRate.turnsFor(2000, 60);

	for (long i=0;i<MC_MAXTEXTURES;i++)
	{
		if ((masterTextureNodes[i].gosTextureHandle != CACHED_OUT_HANDLE) &&
			(masterTextureNodes[i].gosTextureHandle != 0xffffffff))
		{
			if (!masterTextureNodes[i].uniqueInstance &&
				!(masterTextureNodes[i].neverFLUSH & 1))		//Only uncachable if BIT 1 is set, otherwise, cache 'em out!
			{
				if (masterTextureNodes[i].lastUsed <= idleTurn)
				{
					//----------------------------------------------------------------
					// Cache this badboy out.  Textures don't change.  Just Destroy!
					if (masterTextureNodes[i].gosTextureHandle)
						gos_DestroyTexture(masterTextureNodes[i].gosTextureHandle);

					masterTextureNodes[i].gosTextureHandle = CACHED_OUT_HANDLE;
					numTexturesFreed++;
				}
			}

			//Count ACTUAL number of textures being used.
			// ALSO can't count on turn being right.  Logistics does not update unless simple Camera is up!!
			if (masterTextureNodes[i].gosTextureHandle != CACHED_OUT_HANDLE)
			{
				currentUsedTextures++;
				usedBytes += masterTextureNodes[i].approxBytes();
			}
		}
	}

	noteHandles(currentUsedTextures, usedBytes);
	return numTexturesFreed;
}

//----------------------------------------------------------------------
DWORD MC_TextureManager::textureFromMemory (DWORD *data, gos_TextureFormat key, DWORD hints, DWORD width, DWORD bitDepth)
{
	long i=0;

	//--------------------------------------------------------
	// If we called this, we KNOW the texture is NOT loaded!
	//
	// Find first empty NODE
	for (i=0;i<MC_MAXTEXTURES;i++)
	{
		if (masterTextureNodes[i].gosTextureHandle == 0xffffffff)
		{
			break;
		}
	}

	if (i == MC_MAXTEXTURES)
		STOP(("TOO Many textures in game.  We have exceeded 4096 game handles"));
		
	//--------------------------------------------------------
	// New Method.  Just store memory footprint of texture.
	// DO NOT create GOS handle until we need it.
 	masterTextureNodes[i].gosTextureHandle = CACHED_OUT_HANDLE;
	masterTextureNodes[i].nodeName = NULL;

	masterTextureNodes[i].numUsers = 1;
	masterTextureNodes[i].key = key;
	masterTextureNodes[i].hints = hints;

	//------------------------------------------
	// Find and store the width.
	masterTextureNodes[i].width = width;
	long txmSize = width * width * bitDepth;

	// e.g. a mission briefing map larger than 512: draw nothing rather than
	// overrun the LZ buffers
	if (!fitsLzBuffers(txmSize))
	{
		fprintf(stderr, "txmmgr: texture from memory too large (%lux%lu)\n", (unsigned long)width, (unsigned long)width);
		masterTextureNodes[i].gosTextureHandle = 0;
		return(i);
	}

	if (!lzBuffer1)
	{
		lzBuffer1 = (MemoryPtr)malloc(MAX_LZ_BUFFER_SIZE);
		gosASSERT(lzBuffer1 != NULL);
		
		lzBuffer2 = (MemoryPtr)malloc(MAX_LZ_BUFFER_SIZE);
		gosASSERT(lzBuffer2 != NULL);
	}
	
	actualTextureSize += txmSize;
	DWORD txmCompressSize = LZCompress(lzBuffer2,(MemoryPtr)data,txmSize,LZ_COMPRESS_FAST);
	compressedTextureSize += txmCompressSize;
	
 	//-------------------------------------------------------
	// Create a block of cache memory to hold this texture.
	if (!masterTextureNodes[i].textureData )
		masterTextureNodes[i].textureData = (DWORD *)malloc(txmCompressSize);
	
	//No More RAM.  Do not display this texture anymore.
	if (masterTextureNodes[i].textureData == NULL)
		masterTextureNodes[i].gosTextureHandle = 0;
	else
	{
		memcpy(masterTextureNodes[i].textureData,lzBuffer2,txmCompressSize);
		masterTextureNodes[i].lzCompSize = txmCompressSize;
		noteCacheBytes(txmCompressSize);
	}
	
	//------------------	
	return(i);
}

//----------------------------------------------------------------------
DWORD MC_TextureManager::textureInstanceExists (const char *textureFullPathName, gos_TextureFormat key, DWORD hints, DWORD uniqueInstance, DWORD nFlush)
{
	long i=0;

	//--------------------------------------
	// Is this texture already Loaded?
	for (i=0;i<MC_MAXTEXTURES;i++)
	{
		if (masterTextureNodes[i].nodeName)
		{
			if (S_stricmp(masterTextureNodes[i].nodeName,textureFullPathName) == 0)
			{
				if (uniqueInstance == masterTextureNodes[i].uniqueInstance)
				{
					masterTextureNodes[i].numUsers++;
					return(i);							//Return the texture Node Id Now.
				}
				else
				{
					//------------------------------------------------
					// Copy the texture from old Handle to a new one.
					// Return the NEW handle.
					//
					// There should be no code here!!!
				}
			}
		}
	}
	return 0;
}

//----------------------------------------------------------------------
// Why a cooked KTX2 (cooked_texture.h) cannot stand in for a texture, "" when it can
static std::string cookedTextureProblem (const std::string& cooked, std::string_view textureFullPathName, bool painted)
{
	File file;
	if (file.open(cooked.c_str()) != NO_ERR)
		return "cannot be opened";
	const long size = file.fileSize();
	if (!fitsLzBuffers(size))
		return "too large or empty (" + std::to_string(size) + " bytes)";
	std::vector<BYTE> bytes(size);
	if (file.read(bytes.data(),size) != size)
		return "cut short";

	const std::string why = gos_Ktx2Problem(bytes,painted);
	if (why.empty() || !painted || (fileRank(textureFullPathName) != 0) || !gos_Ktx2Problem(bytes,false).empty())
		return why;
	// wrong paint is better than no texture
	MC2_LOG(Assets, Warn, "[KTX2] {} used all the same, as there is no TGA: {}", cooked, why);
	return "";
}

//----------------------------------------------------------------------
std::string usableCookedTexture (std::string_view textureFullPathName, bool painted)
{
	const std::string cooked = cookedTextureFor(textureFullPathName);
	if (cooked.empty())
		return cooked;

	const std::string& why = cookedVerdicts.find(textureFullPathName,painted,[&]
	{
		std::string problem = cookedTextureProblem(cooked,textureFullPathName,painted);
		if (!problem.empty())
			MC2_LOG(Assets, Warn, "[KTX2] {} not used: {}", cooked, problem);
		return problem;
	});
	return why.empty() ? cooked : std::string();
}

//----------------------------------------------------------------------
DWORD MC_TextureManager::loadClass = 0;

DWORD MC_TextureManager::loadTexture (const char *textureFullPathName, gos_TextureFormat key, DWORD hints, DWORD uniqueInstance, DWORD nFlush)
{
	long i=0;
	if ((hints & gosHint_ClassMask) == 0)
		hints |= loadClass;

	//--------------------------------------
	// Is this texture already Loaded?
	for (i=0;i<MC_MAXTEXTURES;i++)
	{
		if (masterTextureNodes[i].nodeName && (S_stricmp(masterTextureNodes[i].nodeName,textureFullPathName) == 0))
		{
			if (uniqueInstance == masterTextureNodes[i].uniqueInstance)
			{
				masterTextureNodes[i].numUsers++;
				return(i);							//Return the texture Node Id Now.
			}
			else
			{
				//------------------------------------------------
				// Copy the texture from old Handle to a new one.
				// Return the NEW handle.
				//
				// There should be no code here!!!
			}
		}
	}

	//--------------------------------------------------
	// If we get here, texture has not been loaded yet.
	// Load it now!
	//
	// Find first empty NODE
	for (i=0;i<MC_MAXTEXTURES;i++)
	{
		if (masterTextureNodes[i].gosTextureHandle == 0xffffffff)
		{
			break;
		}
	}

	if (i == MC_MAXTEXTURES)
		STOP(("TOO Many textures in game.  We have exceeded 4096 game handles"));
		
	if (key == gos_Texture_Alpha && Environment.Renderer == 3)
	{
		key = gos_Texture_Keyed;
	}

 	//--------------------------------------------------------
	// New Method.  Just store memory footprint of texture.
	// DO NOT create GOS handle until we need it.
 	masterTextureNodes[i].gosTextureHandle = CACHED_OUT_HANDLE;
	masterTextureNodes[i].nodeName = (char *)malloc(strlen(textureFullPathName) + 1);
	gosASSERT(masterTextureNodes[i].nodeName != NULL);

	strcpy(masterTextureNodes[i].nodeName,textureFullPathName);
	masterTextureNodes[i].numUsers = 1;
	masterTextureNodes[i].key = key;
	masterTextureNodes[i].hints = hints;
	masterTextureNodes[i].uniqueInstance = uniqueInstance;
	masterTextureNodes[i].neverFLUSH = nFlush;

	//----------------------------------------------------------------------------------------------
	// Store 0xf0000000 & fileSize in width so that cache knows to create new texture from memory.
	// This way, we never need to know anything about the texture AND we can store PMGs
	// in memory instead of TGAs which use WAY less RAM!
	File textureFile;
	const std::string cooked = usableCookedTexture(textureFullPathName,uniqueInstance != 0);
	long textureFileOpenResult = textureFile.open(cooked.empty() ? textureFullPathName : cooked.c_str());
	if (textureFileOpenResult != NO_ERR)
	{
		// Named by the data but not on disk (e.g. a mod's terrain set read at
		// a TerrainTextureRes it does not ship). Release builds used to make a
		// zero-size node that crashed when cached in; now the node draws
		// nothing (get_gosTextureHandle returns 0).
		fprintf(stderr, "txmmgr: missing texture %s\n", textureFullPathName);
		masterTextureNodes[i].textureData = NULL;
		masterTextureNodes[i].lzCompSize = 0;
		masterTextureNodes[i].width = MISSING_TEXTURE_WIDTH;
		return(i);
	}
	
	long txmSize = textureFile.fileSize();

	// The old check was a gosASSERT, so release builds overran the buffers
	if (!fitsLzBuffers(txmSize))
	{
		fprintf(stderr, "txmmgr: texture too large or empty (%ld bytes): %s\n", txmSize, textureFullPathName);
		textureFile.close();
		masterTextureNodes[i].textureData = NULL;
		masterTextureNodes[i].lzCompSize = 0;
		masterTextureNodes[i].width = MISSING_TEXTURE_WIDTH;
		return(i);
	}

	if (!lzBuffer1)
	{
		lzBuffer1 = (MemoryPtr)malloc(MAX_LZ_BUFFER_SIZE);
		gosASSERT(lzBuffer1 != NULL);

		lzBuffer2 = (MemoryPtr)malloc(MAX_LZ_BUFFER_SIZE);
		gosASSERT(lzBuffer2 != NULL);
	}

	//Try reading the RAW data out of the fastFile.
	// If it succeeds, we just saved a complete compress, decompress and two memcpys!!
	//
	long result = textureFile.readRAW(masterTextureNodes[i].textureData);
	if (!result)
	{
		textureFile.read(lzBuffer1,txmSize);

		textureFile.close();

		actualTextureSize += txmSize;
		DWORD txmCompressSize = LZCompress(lzBuffer2,lzBuffer1,txmSize,LZ_COMPRESS_FAST);
		compressedTextureSize += txmCompressSize;

		masterTextureNodes[i].textureData = (DWORD *)malloc(txmCompressSize);
		if (masterTextureNodes[i].textureData == NULL)
			masterTextureNodes[i].gosTextureHandle = 0;
		else
			memcpy(masterTextureNodes[i].textureData,lzBuffer2,txmCompressSize);

		masterTextureNodes[i].lzCompSize = txmCompressSize;
	}
	else
	{
		masterTextureNodes[i].lzCompSize = result;
	}
	if (masterTextureNodes[i].textureData)
		noteCacheBytes(masterTextureNodes[i].lzCompSize);

	masterTextureNodes[i].width = 0xf0000000 + txmSize;

 	//-------------------
	return(i);
}

//----------------------------------------------------------------------
long MC_TextureManager::saveTexture (DWORD textureIndex, const char *textureFullPathName)
{
	if ((MC_MAXTEXTURES <= textureIndex) || (NULL == masterTextureNodes[textureIndex].textureData))
	{
		return (~NO_ERR);
	}
	if (masterTextureNodes[textureIndex].width == 0)
		return (~NO_ERR);		//These faces have no texture!!

	//------------------------------------------
	// Badboys are now LZ Compressed in texture cache. Decompress before
	// creating the file, so a bad entry does not truncate the one on disk.
	long origSize = LZDecomp(MC_TextureManager::lzBuffer2,(MemoryPtr)masterTextureNodes[textureIndex].textureData,masterTextureNodes[textureIndex].lzCompSize,MAX_LZ_BUFFER_SIZE);
	if (origSize != (masterTextureNodes[textureIndex].width & 0x0fffffff))
	{
		STOP(("Decompressed to different size from original!  Txm:%s  Width:%d  DecompSize:%d",masterTextureNodes[textureIndex].nodeName,(masterTextureNodes[textureIndex].width & 0x0fffffff),origSize));
		return (~NO_ERR);
	}

	File textureFile;
	long textureFileOpenResult = textureFile.create(textureFullPathName);
	if (NO_ERR != textureFileOpenResult)
	{
		textureFile.close();
		return textureFileOpenResult;
	}
	textureFile.write(MC_TextureManager::lzBuffer2, origSize);
	textureFile.close();

	return NO_ERR;
}

DWORD MC_TextureManager::copyTexture( DWORD texNodeID )
{
	gosASSERT( texNodeID < MC_MAXTEXTURES );
	if ( masterTextureNodes[texNodeID].gosTextureHandle != -1 )
	{
		masterTextureNodes[texNodeID].numUsers++;
		return texNodeID;
	}
	else
	{
		STOP(( "tried to copy an invalid texture" ));
	}

	return -1;

}
//----------------------------------------------------------------------
// MC_TextureNode
DWORD MC_TextureNode::get_gosTextureHandle (void)	//If texture is not in VidRAM, cache a texture out and cache this one in.
{
	if (gosTextureHandle == 0xffffffff)
	{
		//Somehow this texture is bad.  Probably we are using a handle which got purged between missions.
		// Just send back, NO TEXTURE and we should be able to debug from there because the tri will have no texture!!
		PAUSE(("txmmgr: Bad texture handle!"));
		return 0x0;
	}
	
	if (gosTextureHandle != CACHED_OUT_HANDLE)
	{
		lastUsed = turn;
		return gosTextureHandle;
	}
	else
	{
		if ((mcTextureManager->currentUsedTextures >= MAX_MC2_GOS_TEXTURES) && !mcTextureManager->flushCache())
		{
			PAUSE(("txmmgr: Out of texture handles!"));
			return 0x0;		//No texture!
		}
	   
		if (width == 0)
		{
			PAUSE(("txmmgr: Textur has zero width!"));
			return 0;		//These faces have no texture!!
		}

		if (width == MISSING_TEXTURE_WIDTH)
			return 0;		//File was missing at load (logged there)

		if (!textureData)
		{
			PAUSE(("txmmgr: Cache is out of RAM!"));
			return 0x0;		//No Texture.  Cache is out of RAM!!
		}

		if (width > 0xf0000000)
		{
			//------------------------------------------
			// Cache this badboy IN.
			// Badboys are now LZ Compressed in texture cache.
			// Uncompress, then memcpy.
			// Bounded by the buffer: a bad or oversized cache entry draws
			// nothing (STOP only logs, and the buffer used to be overrun)
			long origSize = LZDecomp(MC_TextureManager::lzBuffer2,(MemoryPtr)textureData,lzCompSize,MAX_LZ_BUFFER_SIZE);
			if (origSize != (width & 0x0fffffff))
			{
				STOP(("Decompressed to different size from original!  Txm:%s  Width:%d  DecompSize:%d",nodeName,(width & 0x0fffffff),origSize));
				width = MISSING_TEXTURE_WIDTH;		// once, not every frame
				return 0;
			}

			gosTextureHandle = gos_NewTextureFromMemory(key,nodeName,MC_TextureManager::lzBuffer2,(width & 0x0fffffff),hints);
			mcTextureManager->currentUsedTextures++;
			lastUsed = turn;
			
			return gosTextureHandle;
		}
		else
		{
			gosTextureHandle = gos_NewEmptyTexture(key,nodeName,width,hints);
			mcTextureManager->currentUsedTextures++;
			
			//------------------------------------------
			// Cache this badboy IN.
			TEXTUREPTR pTextureData;
			gos_LockTexture(gosTextureHandle, 0, 0, &pTextureData);
		 
			//-------------------------------------------------------
			// Create a block of cache memory to hold this texture.
			DWORD txmSize = pTextureData.Height * pTextureData.Height * sizeof(DWORD);
			gosASSERT(textureData);
			
			if (LZDecomp(MC_TextureManager::lzBuffer2,(MemoryPtr)textureData,lzCompSize,MAX_LZ_BUFFER_SIZE) >= txmSize)
				memcpy(pTextureData.pTexture,MC_TextureManager::lzBuffer2,txmSize);
			 
			//------------------------
			// Unlock the texture
			gos_UnLockTexture(gosTextureHandle);
			 
			lastUsed = turn;
			return gosTextureHandle;
		}
	}
}

//----------------------------------------------------------------------
void MC_TextureNode::destroy (void)
{
	if ((gosTextureHandle != CACHED_OUT_HANDLE) && (gosTextureHandle != 0xffffffff) && (gosTextureHandle != 0x0))
	{
		gos_DestroyTexture(gosTextureHandle);
	}
	
	free(nodeName);
	if (textureData)
		noteCacheBytes(-(long)lzCompSize);
	free(textureData);
	init();
}

//----------------------------------------------------------------------
