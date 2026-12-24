//---------------------------------------------------------------------------
// movobj.h: MechCommander Omnitech object types past object2.pak.
//
// Omnitech numbers its new object types from 1200 and lists them in
// data/objects/movobj.fit (see objtype.cpp). Kept apart from objtype.cpp so
// the logistics code, which the viewer builds without the object type
// manager, can use it.
//---------------------------------------------------------------------------

#ifndef MOVOBJ_H
#define MOVOBJ_H

class FitIniFile;
class PacketFile;

// Looks objTypeNum up in movobj.fit (opened on first use): its class and its
// lowercased CSV / .fit name. A number movobj.fit does not have is looked up
// in each mod layer's data/objects/movobj_add.fit, the highest layer first:
// the same format, for a mod that adds types beside another's table rather
// than replacing it (mods/trains). False if no table has the number.
bool findMovObjType (long objTypeNum, long& typeClass, char* name, long nameSize);

// Closes movobj.fit and the add-on tables; the next lookup reopens them.
void closeMovObjFile (void);

// Opens the type FIT a vehicle, elemental or building reads its profile
// from: its packet in pak, or for an Omnitech number the loose .fit
// movobj.fit names (not a mech: those have only a CSV).
long openTypeProfile (long objTypeNum, FitIniFile& profile, PacketFile* pak);

#endif
