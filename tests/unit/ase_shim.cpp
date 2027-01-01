// tests/unit/ase_shim.cpp: what mclib/tgl_parse.cpp needs of tgl.cpp and
// msl.cpp, which pull in the renderer. Freeing a shape, and loading an
// animation, are the engine's own code (source slices); no shape here is
// drawn, saved or read from a binary.

#include "msl.h"

#include "ase_reader.h"
#include "cident.h"
#include "file.h"
#include "gos_mods.h"
#include "paths.h"
#include "utils/str_bounded.h"

#include <cstdlib>

bool silentMode = true;

// no renderer: a shape never has buffers here
void __stdcall gos_DestroyBuffer(HGOSBUFFER) {}
void __stdcall gos_DestroyVertexDeclaration(HGOSVERTEXDECLARATION) {}

#define CURRENT_ANIM_VERSION 0xBADDECAF  // msl.cpp

// 2001 code under the strict warnings of a test
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-variable"
#endif
#include "shape_destroy.inc"
#include "node_destroy.inc"
#include "multi_shape_destroy.inc"
#include "animation_load.inc"
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

TG_Shape* TG_TypeNode::CreateFrom(void) { return nullptr; }
void TG_TypeNode::LoadBinaryCopy(File&) {}
void TG_TypeNode::SaveBinaryCopy(File&) {}
TG_Shape* TG_TypeShape::CreateFrom(void) { return nullptr; }
void TG_TypeShape::LoadBinaryCopy(File&) {}
void TG_TypeShape::SaveBinaryCopy(File&) {}
long TG_TypeShape::SetTextureHandle(DWORD, DWORD) { return 0; }
long TG_TypeShape::SetTextureAlpha(DWORD, bool) { return 0; }
void TG_TypeShape::CreateGPUBuffers(void) {}
